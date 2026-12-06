#include "eng_hlr.h"
#include <stdio.h>
#include <assert.h>
#include <math.h>

static eng_mesh_t mesh;

static void build_cube(void) {
  eng_mesh_init(&mesh);
  float c[8][3] = {
    {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
    {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1},
  };
  for (int i = 0; i < 8; i++)
    eng_mesh_add_vert(&mesh, eng_vec3(eng_from_float(c[i][0]), eng_from_float(c[i][1]), eng_from_float(c[i][2])));
  int faces[6][4] = { {0,1,2,3}, {5,4,7,6}, {4,0,3,7}, {1,5,6,2}, {4,5,1,0}, {3,2,6,7} };
  /* NOTE: (f0,f1,f2)+(f0,f2,f3) gives INWARD normals for this vertex
   * list (verified by hand + by dumping face_normal vs. face centroid
   * direction) -- a bug that was invisible to every earlier phase
   * (boundary/crease classification and Tier 1's demo shading don't
   * care about absolute orientation) but breaks back-face culling,
   * which Phase 5 depends on. (f0,f2,f1)+(f0,f3,f2) is the fix. */
  for (int f = 0; f < 6; f++) {
    eng_mesh_add_tri(&mesh, (eng_idx_t)faces[f][0], (eng_idx_t)faces[f][2], (eng_idx_t)faces[f][1]);
    eng_mesh_add_tri(&mesh, (eng_idx_t)faces[f][0], (eng_idx_t)faces[f][3], (eng_idx_t)faces[f][2]);
  }
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  build_cube();
  int rc = eng_mesh_build_topology(&mesh, 20.0f);
  assert(rc == 0);
  assert(mesh.edge_count == 18);

  eng_view_t view;
  eng_view_preset(ENG_VIEW_ISO, &view); /* dir = (1,1,1)/sqrt(3) */

  static hlr_seg_t segs[256];
  int n = eng_hlr_compute(&mesh, &view, segs, 256);
  printf("segments = %d\n", n);

  /* convex cube from a clean isometric view: every one of the 12
   * crease edges is EITHER fully visible or fully hidden -- never
   * partially split -- so we expect exactly 12 segments. */
  assert(n == 12);

  int visible = 0, hidden = 0;
  double total_len = 0, visible_len = 0, hidden_len = 0;
  for (int i = 0; i < n; i++) {
    double dx = segs[i].b.x - segs[i].a.x, dy = segs[i].b.y - segs[i].a.y;
    double len = sqrt(dx*dx + dy*dy);
    total_len += len;
    if (segs[i].visible) { visible++; visible_len += len; } else { hidden++; hidden_len += len; }
  }
  printf("visible=%d hidden=%d  visible_len=%.4f hidden_len=%.4f\n", visible, hidden, visible_len, hidden_len);

  /* known answer: 9 visible, 3 hidden (the three edges meeting at the
   * cube's far corner, vertex 0 = (-1,-1,-1), opposite the (1,1,1)
   * view direction). Each edge has 3D length 2, but a TRUE isometric
   * projection foreshortens every axis-aligned edge by sqrt(2/3)
   * (the classic isometric-drawing constant) -- so the 2D sheet
   * length per edge is 2*sqrt(2/3), not 2. Asserting against 2.0
   * here would be wrong: it would silently assume the projection
   * preserves length, which no oblique/isometric projection does. */
  double iso_edge_len = 2.0 * sqrt(2.0/3.0);
  assert(visible == 9);
  assert(hidden == 3);
  assert(fabs(visible_len - 9*iso_edge_len) < 1e-6);
  assert(fabs(hidden_len - 3*iso_edge_len) < 1e-6);
  for (int i = 0; i < n; i++) {
    double dx = segs[i].b.x - segs[i].a.x, dy = segs[i].b.y - segs[i].a.y;
    double len = sqrt(dx*dx + dy*dy);
    assert(fabs(len - iso_edge_len) < 1e-6); /* each segment is a WHOLE edge, not a fragment */
  }

  printf("test_hlr: PASS\n");
  return 0;
}
