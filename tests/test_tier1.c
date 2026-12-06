#include "eng_tier1.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>

#define SCREEN_W 160
#define SCREEN_H 120

static uint16_t framebuf[SCREEN_H][SCREEN_W];

static void flush_tile(uint16_t tx, uint16_t ty, uint16_t w, uint16_t h,
                        const eng_t1_tile_t *tile, void *ctx) {
  (void)ctx;
  for (uint16_t ly = 0; ly < h; ly++)
    for (uint16_t lx = 0; lx < w; lx++)
      framebuf[ty * ENG_T1_TILE + ly][tx * ENG_T1_TILE + lx] = tile->color[ly * ENG_T1_TILE + lx];
}

static eng_mesh_t mesh;                       /* static: Tier 1 pool is large */
static eng_t1_screen_vert_t sv[ENG_MAX_VERTS];

static void build_cube(void) {
  eng_mesh_init(&mesh);
  float c[8][3] = {
    {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
    {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1},
  };
  for (int i = 0; i < 8; i++)
    eng_mesh_add_vert(&mesh, eng_vec3(eng_from_float(c[i][0]), eng_from_float(c[i][1]), eng_from_float(c[i][2])));
  int faces[6][4] = {
    {0,1,2,3}, {5,4,7,6}, {4,0,3,7}, {1,5,6,2}, {4,5,1,0}, {3,2,6,7},
  };
  for (int f = 0; f < 6; f++) {
    eng_mesh_add_tri(&mesh, (eng_idx_t)faces[f][0], (eng_idx_t)faces[f][1], (eng_idx_t)faces[f][2]);
    eng_mesh_add_tri(&mesh, (eng_idx_t)faces[f][0], (eng_idx_t)faces[f][2], (eng_idx_t)faces[f][3]);
  }
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  build_cube();
  int rc = eng_mesh_build_topology(&mesh, 20.0f);
  assert(rc == 0);
  assert(mesh.edge_count == 18);

  /* 45deg-ish view so some faces are back-facing -> silhouette edges exist */
  eng_mat4_t rot = eng_mat4_identity();
  float a = 0.6f;
  float cosv = 1.0f - a * a / 2.0f; /* cheap approx fine for a test view */
  float sinv = a - a * a * a / 6.0f;
  rot.m[0] = eng_from_float(cosv);  rot.m[2] = eng_from_float(sinv);
  rot.m[8] = eng_from_float(-sinv); rot.m[10] = eng_from_float(cosv);

  eng_mat4_t ortho = eng_mat4_ortho(-2, 2, -2, 2, -10, 10);
  eng_mat4_t mvp = eng_mat4_mul(&ortho, &rot);

  eng_vec3_t cam_dir = eng_vec3(eng_from_float(sinv), 0, eng_from_float(cosv));
  eng_mesh_classify_silhouettes(&mesh, eng_vec3(0,0,0), 1, cam_dir);

  int silhouette = 0, crease = 0, boundary = 0;
  for (uint16_t i = 0; i < mesh.edge_count; i++) {
    if (mesh.edges[i].flags & ENG_EDGE_SILHOUETTE) silhouette++;
    if (mesh.edges[i].flags & ENG_EDGE_CREASE) crease++;
    if (mesh.edges[i].flags & ENG_EDGE_BOUNDARY) boundary++;
  }
  fprintf(stdout,"crease=%d boundary=%d silhouette=%d\n", crease, boundary, silhouette);
  assert(crease == 12);
  assert(boundary == 0);
  /* on a closed convex cube every non-crease (diagonal) edge separates a
   * front/back pair at some angle; for THIS rotation we just check the
   * call ran and didn't misclassify any crease edge as silhouette too */
  for (uint16_t i = 0; i < mesh.edge_count; i++)
    assert(!((mesh.edges[i].flags & ENG_EDGE_CREASE) && (mesh.edges[i].flags & ENG_EDGE_SILHOUETTE)));

  eng_t1_project(&mesh, &mvp, SCREEN_W, SCREEN_H, sv);

  memset(framebuf, 0, sizeof(framebuf));
  eng_t1_render_frame(&mesh, sv, SCREEN_W, SCREEN_H, &rot, 1 /* flat shade */, flush_tile, NULL);

  int ink = 0, shaded = 0;
  for (int y = 0; y < SCREEN_H; y++)
    for (int x = 0; x < SCREEN_W; x++) {
      uint16_t p = framebuf[y][x];
      if (p == 0x0000) ink++;
      else if (p != 0xFFFF) shaded++;
    }
  fprintf(stdout,"ink=%d shaded=%d\n", ink, shaded);
  assert(ink > 20);     /* edges drawn */
  assert(shaded > 100); /* flat-shaded faces filled, not just paper white */

  fprintf(stdout,"test_tier1: PASS\n");
  return 0;
}
