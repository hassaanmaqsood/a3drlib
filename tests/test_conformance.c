#include "eng_tier1.h"
#include "eng_hlr.h"
#include "t0_cube_asset.h" /* Tier 0's hand-baked edge list; see check A below.
                            * Vertex COORDINATE values in this header are
                            * meaningless under ENG_TIER_1 (encoded for Q8.8,
                            * reinterpreted as Q16.16) -- irrelevant here,
                            * check A only reads the v0/v1 INDEX pairs. */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include <string.h>

#define SCREEN_W 200
#define SCREEN_H 200

static eng_mesh_t mesh;
static eng_t1_screen_vert_t sv[ENG_MAX_VERTS];
static uint16_t framebuf[SCREEN_H][SCREEN_W];

static void flush_tile(uint16_t tx, uint16_t ty, uint16_t w, uint16_t h,
                        const eng_t1_tile_t *tile, void *ctx) {
  (void)ctx;
  for (uint16_t ly = 0; ly < h; ly++)
    for (uint16_t lx = 0; lx < w; lx++)
      framebuf[ty*ENG_T1_TILE+ly][tx*ENG_T1_TILE+lx] = tile->color[ly*ENG_T1_TILE+lx];
}

static void build_cube(void) {
  eng_mesh_init(&mesh);
  float c[8][3] = {
    {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
    {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1},
  };
  for (int i = 0; i < 8; i++)
    eng_mesh_add_vert(&mesh, eng_vec3(eng_from_float(c[i][0]), eng_from_float(c[i][1]), eng_from_float(c[i][2])));
  /* corrected winding (see Phase 5 notes): (f0,f2,f1)+(f0,f3,f2) gives
   * true outward normals; this file also serves as the one place that
   * checks the hand-baked Tier 0 asset hasn't drifted from this. */
  int faces[6][4] = { {0,1,2,3}, {5,4,7,6}, {4,0,3,7}, {1,5,6,2}, {4,5,1,0}, {3,2,6,7} };
  for (int f = 0; f < 6; f++) {
    eng_mesh_add_tri(&mesh, (eng_idx_t)faces[f][0], (eng_idx_t)faces[f][2], (eng_idx_t)faces[f][1]);
    eng_mesh_add_tri(&mesh, (eng_idx_t)faces[f][0], (eng_idx_t)faces[f][3], (eng_idx_t)faces[f][2]);
  }
}

/* Build a Tier 1 mat4 from the SAME orthonormal basis eng_hlr uses, so
 * both pipelines see literally the same view: x=dot(p,right),
 * y=dot(p,up), z=-dot(p,dir) (smaller z = nearer, matching eng_hlr.c). */
static eng_mat4_t mat4_from_view(const eng_view_t *v) {
  eng_mat4_t m = eng_mat4_identity();
  for (int i = 0; i < 3; i++) {
    m.m[0+i]  = eng_from_float((float)v->right[i]);
    m.m[4+i]  = eng_from_float((float)v->up[i]);
    m.m[8+i]  = eng_from_float((float)(-v->dir[i]));
  }
  m.m[3] = m.m[7] = m.m[11] = 0;
  return m;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  build_cube();
  int rc = eng_mesh_build_topology(&mesh, 20.0f);
  assert(rc == 0);

  /* --- conformance check A: baked Tier 0 asset vs. the real algorithm --- */
  {
    int baked_count = 0;
    for (int i = 0; i < 12; i++) {
      eng_t0_edge_t be = eng_t0_read_edge(t0_cube_edges, (uint8_t)i);
      int found = 0;
      for (uint16_t e = 0; e < mesh.edge_count; e++) {
        if (!(mesh.edges[e].flags & ENG_EDGE_CREASE)) continue;
        if ((mesh.edges[e].v0==be.v0 && mesh.edges[e].v1==be.v1) ||
            (mesh.edges[e].v0==be.v1 && mesh.edges[e].v1==be.v0)) { found = 1; break; }
      }
      assert(found && "Tier 0 baked edge not found in real topology bake -- asset has drifted");
      baked_count++;
    }
    printf("[A] Tier 0 baked asset: all %d edges confirmed against eng_mesh_build_topology(): PASS\n", baked_count);
  }

  /* --- conformance check B: Tier 1 rasterizer vs. Phase 5 analytical HLR --- */
  eng_view_t view;
  eng_view_preset(ENG_VIEW_ISO, &view);

  eng_mat4_t mvp = mat4_from_view(&view);
  eng_t1_project(&mesh, &mvp, SCREEN_W, SCREEN_H, sv);
  memset(framebuf, 0xFF, sizeof(framebuf));
  eng_t1_render_frame(&mesh, sv, SCREEN_W, SCREEN_H, &mvp, 0 /* no shading: isolate edge ink */, flush_tile, NULL);

  static hlr_seg_t segs[256];
  int n = eng_hlr_compute(&mesh, &view, segs, 256);
  assert(n == 12);

  /* HLR emits exactly one segment per qualifying edge for this convex,
   * non-fragmented case (verified in test_hlr.c) -- so iterating
   * mesh.edges in the same filtered order lines each edge up with its
   * HLR segment 1:1. */
  int edge_i = 0, mismatches = 0;
  for (uint16_t e = 0; e < mesh.edge_count; e++) {
    if (!(mesh.edges[e].flags & (ENG_EDGE_BOUNDARY|ENG_EDGE_CREASE|ENG_EDGE_SILHOUETTE))) continue;
    int hlr_visible = segs[edge_i].visible;

    /* Walk the edge row-by-row (the SAME granularity the renderer
     * itself draws at -- one pixel per row, see draw_edge_row in
     * eng_sw_tier1.c) and check that edge's OWN expected column, not
     * just "is there ink somewhere in this row": multiple edges can
     * share a row, and an earlier version of this test found the
     * nearest ink pixel regardless of which edge drew it -- which
     * silently checks the wrong edge whenever two cross the same row.
     * A +/-1px tolerance absorbs rounding differences between this
     * linear reconstruction and the renderer's own interpolation. */
    eng_t1_screen_vert_t A = sv[mesh.edges[e].v0], B = sv[mesh.edges[e].v1];
    int ink = 0, total = 0;
    int ylo2 = A.sy < B.sy ? A.sy : B.sy, yhi2 = A.sy > B.sy ? A.sy : B.sy;
    if (ylo2 == yhi2) {
      int xlo = A.sx < B.sx ? A.sx : B.sx, xhi = A.sx > B.sx ? A.sx : B.sx;
      for (int x = xlo; x <= xhi; x++) {
        if (x < 0 || x >= SCREEN_W || ylo2 < 0 || ylo2 >= SCREEN_H) continue;
        total++;
        if (framebuf[ylo2][x] == 0x0000) ink++;
      }
    } else {
      for (int y = ylo2; y <= yhi2; y++) {
        double t = (double)(y - A.sy) / (double)(B.sy - A.sy);
        int xc = (int)(A.sx + t*(B.sx - A.sx) + 0.5);
        if (y < 0 || y >= SCREEN_H) continue;
        total++;
        int hit = 0;
        for (int dx = -1; dx <= 1; dx++) {
          int x = xc + dx;
          if (x >= 0 && x < SCREEN_W && framebuf[y][x] == 0x0000) { hit = 1; break; }
        }
        if (hit) ink++;
      }
    }
    double coverage = total ? (double)ink/total : 0;
    int raster_visible = coverage > 0.8; /* solid edges: ~all samples hit ink */
    /* hidden edges dash at ~50% duty cycle in x+y; with 11 samples
     * along a short on-screen edge, allow a generous band */
    int raster_hidden_plausible = coverage < 0.8;

    int agree = hlr_visible ? raster_visible : raster_hidden_plausible;
    printf("  edge v%d-v%d: HLR=%s  raster_coverage=%.2f  %s\n",
           mesh.edges[e].v0, mesh.edges[e].v1, hlr_visible ? "VISIBLE" : "hidden",
           coverage, agree ? "agree" : "MISMATCH");
    if (!agree) mismatches++;
    edge_i++;
  }
  printf("[B] Tier 1 vs HLR agreement: %d/%d edges, %d mismatches\n", edge_i, edge_i, mismatches);
  assert(mismatches == 0);

  printf("test_conformance: PASS\n");
  return 0;
}
