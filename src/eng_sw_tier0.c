#include "eng_tier0.h"
#include "eng_lut.h"

/* ---- rotate (Y axis) + orthographic project, integer-only ---- */

void eng_t0_rotate_y_project(const eng_t0_mesh_t *mesh, uint8_t angle_q8,
                              eng_t0_screen_vert_t *out) {
  int16_t c = eng_cos_q88(angle_q8); /* Q8.8 */
  int16_t s = eng_sin_q88(angle_q8);

  for (uint8_t i = 0; i < mesh->vert_count; i++) {
    eng_vec3_t ov = eng_t0_read_vert(mesh->verts, i);
    int16_t x = ov.x; /* Q8.8, object units roughly [-256,256] */
    int16_t y = ov.y;
    int16_t z = ov.z;

    /* rotate around Y: x' = x*c + z*s ; z' = -x*s + z*c  (all Q8.8) */
    int16_t rx = (int16_t)(((int32_t)x * c - (int32_t)z * s) >> 8);
    int16_t rz = (int16_t)(((int32_t)x * s + (int32_t)z * c) >> 8);
    int16_t ry = y;

    /* orthographic: drop depth, scale object units to pixels.
     * object range ~ [-256,256] (Q8.8 for [-1,1]) -> ~48 px half-extent */
    int16_t px = (int16_t)(ENG_T0_WIDTH  / 2 + ((int32_t)rx * 48 >> 8));
    int16_t py = (int16_t)(ENG_T0_HEIGHT / 2 - ((int32_t)ry * 48 >> 8));

    /* quantize depth [-256,256] -> [0,255] */
    int16_t qz = (int16_t)((rz + 256) >> 1);
    if (qz < 0) qz = 0;
    if (qz > 255) qz = 255;

    if (px < 0) px = 0;
    if (px > ENG_T0_WIDTH - 1)  px = ENG_T0_WIDTH - 1;
    if (py < 0) py = 0;
    if (py > ENG_T0_HEIGHT - 1) py = ENG_T0_HEIGHT - 1;

    out[i].sx = (uint8_t)px;
    out[i].sy = (uint8_t)py;
    out[i].sz = (uint8_t)qz;
  }
}

/* ---- scanline helpers (all integer) ---- */

/* At absolute row y, test edge (ay,by) for a half-open-interval crossing
 * and return x,z at that y via linear interpolation. Returns 0 if y is
 * not in [min,max) of this edge (including the degenerate ay==by case,
 * which is intentionally excluded -- the other two triangle edges carry
 * that row instead; see eng_t0.c scanline note). */
static int edge_cross(int ax, int ay, int az, int bx, int by, int bz,
                       int y, int *out_x, int *out_z) {
  int ylo = ay < by ? ay : by;
  int yhi = ay < by ? by : ay;
  if (ylo == yhi || y < ylo || y >= yhi) return 0;
  int dy = by - ay;
  int t_num = y - ay; /* 0..dy-1 or dy..1 depending on sign, fine either way */
  *out_x = ax + (int)(((int32_t)(bx - ax) * t_num) / dy);
  *out_z = az + (int)(((int32_t)(bz - az) * t_num) / dy);
  return 1;
}

static void tri_fill_zrow(const eng_t0_screen_vert_t *sv, eng_t0_tri_t t,
                           int y, uint8_t zrow[ENG_T0_WIDTH]) {
  int ax = sv[t.i0].sx, ay = sv[t.i0].sy, az = sv[t.i0].sz;
  int bx = sv[t.i1].sx, by = sv[t.i1].sy, bz = sv[t.i1].sz;
  int cx = sv[t.i2].sx, cy = sv[t.i2].sy, cz = sv[t.i2].sz;

  int xs[2], zs[2], n = 0;
  int x, z;
  if (n < 2 && edge_cross(ax, ay, az, bx, by, bz, y, &x, &z)) { xs[n] = x; zs[n] = z; n++; }
  if (n < 2 && edge_cross(bx, by, bz, cx, cy, cz, y, &x, &z)) { xs[n] = x; zs[n] = z; n++; }
  if (n < 2 && edge_cross(cx, cy, cz, ax, ay, az, y, &x, &z)) { xs[n] = x; zs[n] = z; n++; }
  if (n < 2) return;

  int x0 = xs[0], z0 = zs[0], x1 = xs[1], z1 = zs[1];
  if (x0 > x1) { int tmp = x0; x0 = x1; x1 = tmp; tmp = z0; z0 = z1; z1 = tmp; }
  if (x0 < 0) x0 = 0;
  if (x1 > ENG_T0_WIDTH - 1) x1 = ENG_T0_WIDTH - 1;
  int dx = x1 - x0;
  for (int px = x0; px <= x1; px++) {
    int zi = dx > 0 ? z0 + ((z1 - z0) * (px - x0)) / dx : z0;
    if (zi < 0) zi = 0;
    if (zi > 255) zi = 255;
    if ((uint8_t)zi < zrow[px]) zrow[px] = (uint8_t)zi;
  }
}

#define ENG_T0_DEPTH_BIAS 2 /* lets a visible edge win over its own face's z */

static void draw_edge_row(const eng_t0_screen_vert_t *sv, eng_t0_edge_t e,
                            int y, const uint8_t zrow[ENG_T0_WIDTH],
                            uint8_t page_row[ENG_T0_WIDTH]) {
  int ax = sv[e.v0].sx, ay = sv[e.v0].sy, az = sv[e.v0].sz;
  int bx = sv[e.v1].sx, by = sv[e.v1].sy, bz = sv[e.v1].sz;

  /* edges use a closed interval (unlike triangle fill) so a single-row
   * edge (near-horizontal) still gets drawn across its x span */
  int ylo = ay < by ? ay : by;
  int yhi = ay < by ? by : ay;
  if (y < ylo || y > yhi) return;

  if (ylo == yhi) {
    /* horizontal: stamp every column between endpoints */
    int x0 = ax, x1 = bx, z0 = az, z1 = bz;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; t = z0; z0 = z1; z1 = t; }
    int dx = x1 - x0;
    for (int px = x0; px <= x1 && px < ENG_T0_WIDTH; px++) {
      if (px < 0) continue;
      int zi = dx > 0 ? z0 + ((z1 - z0) * (px - x0)) / dx : z0;
      int visible = zi <= zrow[px] + ENG_T0_DEPTH_BIAS;
      if (visible || (((px + y) & 3) < 2)) page_row[px] = 1;
    }
    return;
  }

  int dy = by - ay;
  int t_num = y - ay;
  int x = ax + (int)(((int32_t)(bx - ax) * t_num) / dy);
  int z = az + (int)(((int32_t)(bz - az) * t_num) / dy);
  if (x < 0 || x >= ENG_T0_WIDTH) return;

  int visible = z <= (int)zrow[x] + ENG_T0_DEPTH_BIAS;
  if (visible) {
    page_row[x] = 1;                 /* solid ink: always drawn */
  } else if (((x + y) & 3) < 2) {
    /* dash phase keyed on (x+y), not x alone: a near-vertical edge has
     * constant x per row, so an x-only phase would never toggle and the
     * whole edge would vanish instead of dashing. (x+y) varies along
     * any edge orientation. */
    page_row[x] = 1;
  }
}

void eng_t0_render_frame(const eng_t0_mesh_t *mesh,
                          const eng_t0_screen_vert_t *verts,
                          eng_t0_flush_fn flush, void *ctx) {
  static uint8_t page[ENG_T0_WIDTH];   /* 128 B: one completed page's bits */
  static uint8_t zrow[ENG_T0_WIDTH];   /* 128 B: ONE scanline's Z, reused 8x/page */
  static uint8_t ink_row[ENG_T0_WIDTH];/* 128 B: 0/1 ink flag for the row being built */

  for (uint8_t pg = 0; pg < ENG_T0_PAGES; pg++) {
    for (uint8_t i = 0; i < ENG_T0_WIDTH; i++) page[i] = 0;

    for (uint8_t r = 0; r < 8; r++) {
      int y = pg * 8 + r;

      for (uint8_t i = 0; i < ENG_T0_WIDTH; i++) { zrow[i] = ENG_T0_Z_FAR; ink_row[i] = 0; }

      for (uint8_t t = 0; t < mesh->tri_count; t++)
        tri_fill_zrow(verts, eng_t0_read_tri(mesh->tris, t), y, zrow);

      for (uint8_t e = 0; e < mesh->edge_count; e++)
        draw_edge_row(verts, eng_t0_read_edge(mesh->edges, e), y, zrow, ink_row);

      for (uint8_t i = 0; i < ENG_T0_WIDTH; i++)
        if (ink_row[i]) page[i] |= (uint8_t)(1u << r);
    }

    flush(pg, page, ctx);
  }
}
