#include "eng_export.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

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
  for (int f = 0; f < 6; f++) {
    eng_mesh_add_tri(&mesh, (eng_idx_t)faces[f][0], (eng_idx_t)faces[f][2], (eng_idx_t)faces[f][1]);
    eng_mesh_add_tri(&mesh, (eng_idx_t)faces[f][0], (eng_idx_t)faces[f][3], (eng_idx_t)faces[f][2]);
  }
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  build_cube();
  eng_mesh_build_topology(&mesh, 20.0f);

  eng_view_t view;
  eng_view_preset(ENG_VIEW_ISO, &view);
  static hlr_seg_t segs[256];
  int n = eng_hlr_compute(&mesh, &view, segs, 256);
  assert(n == 12);

  FILE *fsvg = fopen("/tmp/cube_iso.svg", "w");
  assert(fsvg);
  assert(eng_export_svg(fsvg, segs, n, 25.4) == 0); /* object units -> mm, 1 unit = 1 inch */
  fclose(fsvg);

  FILE *fdxf = fopen("/tmp/cube_iso.dxf", "w");
  assert(fdxf);
  assert(eng_export_dxf(fdxf, segs, n, 25.4) == 0);
  fclose(fdxf);

  printf("test_export: wrote /tmp/cube_iso.svg and /tmp/cube_iso.dxf, n=%d\n", n);

  /* --- DWG bridge: only runs if a converter binary is actually
   * available (it's an optional out-of-process dependency, per the
   * architecture -- see eng_export_dwg_bridge.c) --- */
  const char *conv = getenv("ENG_DXF2DWG");
  if (conv) {
    int rc2 = eng_export_dwg_bridge(conv, "/tmp/eng_bridge_tmp.dxf", "/tmp/eng_bridge_out.dwg",
                                     segs, n, 25.4);
    printf("eng_export_dwg_bridge via '%s': %s\n", conv, rc2 == 0 ? "OK" : "FAILED");
    assert(rc2 == 0);
  } else {
    printf("eng_export_dwg_bridge: skipped (set ENG_DXF2DWG=/path/to/dxf2dwg to test)\n");
  }

  printf("test_export: PASS\n");
  return 0;
}
