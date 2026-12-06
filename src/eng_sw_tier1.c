#include "eng_tier1.h"

#define Q16_ONE (1 << 16)

void eng_t1_project(const eng_mesh_t *mesh, const eng_mat4_t *mvp,
                     uint16_t screen_w, uint16_t screen_h,
                     eng_t1_screen_vert_t *out) {
  for (uint16_t i = 0; i < mesh->vert_count; i++) {
    eng_vec3_t p = eng_mat4_mul_point(mvp, mesh->verts[i]);
    /* p.x,p.y,p.z are Q16.16, NDC-ish range roughly [-ONE,ONE] for an
     * affine (orthographic) mvp. NOTE: this is an affine transform only
     * -- no perspective divide. A perspective mvp needs a w-divide this
     * function does not do; that belongs to the Tier 2/3 GPU pipeline,
     * where the hardware does it for free. Tier 1 ships orthographic
     * engineering views, which is exactly what this covers. */
    int64_t px = (int64_t)screen_w / 2 + ((int64_t)p.x * (screen_w / 2) >> 16);
    int64_t py = (int64_t)screen_h / 2 - ((int64_t)p.y * (screen_h / 2) >> 16);
    int64_t pz = ((int64_t)p.z + Q16_ONE) * 65535 / (2 * Q16_ONE);

    if (px < 0) px = 0;
    if (px > screen_w - 1) px = screen_w - 1;
    if (py < 0) py = 0;
    if (py > screen_h - 1) py = screen_h - 1;
    if (pz < 0) pz = 0;
    if (pz > 65535) pz = 65535;

    out[i].sx = (int16_t)px;
    out[i].sy = (int16_t)py;
    out[i].sz = (uint16_t)pz;
  }
}

/* Same half-open-interval scanline crossing as Tier 0 (src/eng_sw_tier0.c),
 * generalized to full-screen int coordinates instead of a single page. */
static int edge_cross(int ax, int ay, int az, int bx, int by, int bz,
                       int y, int *out_x, int *out_z) {
  int ylo = ay < by ? ay : by;
  int yhi = ay < by ? by : ay;
  if (ylo == yhi || y < ylo || y >= yhi) return 0;
  int dy = by - ay;
  int t_num = y - ay;
  *out_x = ax + (int)(((int32_t)(bx - ax) * t_num) / dy);
  *out_z = az + (int)(((int32_t)(bz - az) * t_num) / dy);
  return 1;
}

#define INK_COLOR 0x0000
#define PAPER_COLOR 0xFFFF
#define DEPTH_BIAS 32 /* z is 16-bit now (0..65535), scale bias accordingly */

static uint16_t shade_color(eng_vec3_t n_object, const eng_mat4_t *normal_rot) {
  /* face_normal[] in eng_mesh_t is OBJECT space (computed once at bake
   * time from object-space triangle verts) -- it does not track the
   * camera's rotation on its own. Rotate it into view space first, or
   * every face's apparent brightness would stay frozen as the mesh
   * turns. normal_rot must be rotation-only (no translation). */
  eng_vec3_t n = normal_rot ? eng_mat4_mul_point(normal_rot, n_object) : n_object;

  /* single directional light from (0,0,1) in view space, plus a small
   * ambient floor so an unlit face is dim gray, not pure 0x0000 --
   * which would be indistinguishable from the ink color. */
  eng_vec3_t light = eng_vec3(0, 0, Q16_ONE);
  int32_t d = (int32_t)(((int64_t)n.x * light.x + (int64_t)n.y * light.y +
                         (int64_t)n.z * light.z) >> 16);
  int32_t ambient = Q16_ONE / 8;
  if (d < ambient) d = ambient;
  int32_t gray5 = (d * 31) >> 16; /* 0..31 */
  if (gray5 > 31) gray5 = 31;
  int32_t gray6 = (d * 63) >> 16;
  if (gray6 > 63) gray6 = 63;
  return (uint16_t)((gray5 << 11) | (gray6 << 5) | gray5);
}

void eng_t1_render_frame(const eng_mesh_t *mesh, const eng_t1_screen_vert_t *sv,
                          uint16_t screen_w, uint16_t screen_h,
                          const eng_mat4_t *normal_rot,
                          int flat_shade, eng_t1_flush_fn flush, void *ctx) {
  static eng_t1_tile_t tile; /* 4 KB, the ONLY framebuffer-sized memory used */

  uint16_t cols = (uint16_t)((screen_w + ENG_T1_TILE - 1) / ENG_T1_TILE);
  uint16_t rows = (uint16_t)((screen_h + ENG_T1_TILE - 1) / ENG_T1_TILE);

  for (uint16_t ty = 0; ty < rows; ty++) {
    for (uint16_t tx = 0; tx < cols; tx++) {
      uint16_t ax0 = (uint16_t)(tx * ENG_T1_TILE);
      uint16_t ay0 = (uint16_t)(ty * ENG_T1_TILE);
      uint16_t w = (uint16_t)(ax0 + ENG_T1_TILE <= screen_w ? ENG_T1_TILE : screen_w - ax0);
      uint16_t h = (uint16_t)(ay0 + ENG_T1_TILE <= screen_h ? ENG_T1_TILE : screen_h - ay0);

      for (int i = 0; i < ENG_T1_TILE * ENG_T1_TILE; i++) { tile.color[i] = PAPER_COLOR; tile.z[i] = 65535; }

      for (uint16_t ly = 0; ly < h; ly++) {
        int y = ay0 + ly;

        /* --- Z (+ optional flat color) pre-pass from triangles --- */
        for (uint16_t t = 0; t < mesh->tri_count; t++) {
          const eng_tri_t *tri = &mesh->tris[t];
          int ax = sv[tri->i0].sx, ay = sv[tri->i0].sy, az = sv[tri->i0].sz;
          int bx = sv[tri->i1].sx, by = sv[tri->i1].sy, bz = sv[tri->i1].sz;
          int cx = sv[tri->i2].sx, cy = sv[tri->i2].sy, cz = sv[tri->i2].sz;

          int xs[2], zs[2], n = 0, x, z;
          if (n < 2 && edge_cross(ax, ay, az, bx, by, bz, y, &x, &z)) { xs[n] = x; zs[n] = z; n++; }
          if (n < 2 && edge_cross(bx, by, bz, cx, cy, cz, y, &x, &z)) { xs[n] = x; zs[n] = z; n++; }
          if (n < 2 && edge_cross(cx, cy, cz, ax, ay, az, y, &x, &z)) { xs[n] = x; zs[n] = z; n++; }
          if (n < 2) continue;

          int x0 = xs[0], z0 = zs[0], x1 = xs[1], z1 = zs[1];
          if (x0 > x1) { int tmp = x0; x0 = x1; x1 = tmp; tmp = z0; z0 = z1; z1 = tmp; }
          int clipx0 = x0 < ax0 ? ax0 : x0;
          int clipx1 = x1 > ax0 + w - 1 ? ax0 + w - 1 : x1;
          int dx = x1 - x0;
          uint16_t col = flat_shade ? shade_color(mesh->face_normal[t], normal_rot) : PAPER_COLOR;

          for (int px = clipx0; px <= clipx1; px++) {
            int zi = dx > 0 ? z0 + ((z1 - z0) * (px - x0)) / dx : z0;
            if (zi < 0) zi = 0;
            if (zi > 65535) zi = 65535;
            int lx = px - ax0;
            int idx = ly * ENG_T1_TILE + lx;
            if ((uint16_t)zi < tile.z[idx]) {
              tile.z[idx] = (uint16_t)zi;
              if (flat_shade) tile.color[idx] = col;
            }
          }
        }

        /* --- edge ink pass: boundary/crease always, silhouette if flagged --- */
        for (uint16_t e = 0; e < mesh->edge_count; e++) {
          const eng_edge_t *edg = &mesh->edges[e];
          if (!(edg->flags & (ENG_EDGE_BOUNDARY | ENG_EDGE_CREASE | ENG_EDGE_SILHOUETTE)))
            continue;

          int ax = sv[edg->v0].sx, ay = sv[edg->v0].sy, az = sv[edg->v0].sz;
          int bx = sv[edg->v1].sx, by = sv[edg->v1].sy, bz = sv[edg->v1].sz;
          int ylo = ay < by ? ay : by, yhi = ay < by ? by : ay;
          if (y < ylo || y > yhi) continue;

          int x, z;
          if (ylo == yhi) {
            int x0 = ax, x1 = bx, z0 = az, z1 = bz;
            if (x0 > x1) { int t = x0; x0 = x1; x1 = t; t = z0; z0 = z1; z1 = t; }
            int dx = x1 - x0;
            int clipx0 = x0 < ax0 ? ax0 : x0;
            int clipx1 = x1 > ax0 + w - 1 ? ax0 + w - 1 : x1;
            for (int px = clipx0; px <= clipx1; px++) {
              int zi = dx > 0 ? z0 + ((z1 - z0) * (px - x0)) / dx : z0;
              int idx = ly * ENG_T1_TILE + (px - ax0);
              int visible = zi <= (int)tile.z[idx] + DEPTH_BIAS;
              if (visible || (((px + y) & 3) < 2)) tile.color[idx] = INK_COLOR;
            }
            continue;
          }
          if (!edge_cross(ax, ay, az, bx, by, bz, y, &x, &z)) continue;
          if (x < ax0 || x >= ax0 + w) continue;
          int idx = ly * ENG_T1_TILE + (x - ax0);
          int visible = z <= (int)tile.z[idx] + DEPTH_BIAS;
          if (visible || (((x + y) & 3) < 2)) tile.color[idx] = INK_COLOR;
        }
      }

      flush(tx, ty, w, h, &tile, ctx);
    }
  }
}
