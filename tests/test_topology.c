#include "eng_core.h"
#include <stdio.h>
#include <assert.h>

/* Build a unit cube, triangulated (2 tris/face), and verify:
 *   - 8 verts, 12 tris
 *   - 18 edges total (12 real cube edges + 6 face-diagonal edges)
 *   - 0 boundary edges (closed manifold)
 *   - 12 crease edges at 90 deg dihedral, 0 from the coplanar diagonals
 */
static void build_cube(eng_mesh_t *mesh) {
  eng_mesh_init(mesh);
  float c[8][3] = {
    {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
    {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1},
  };
  for (int i = 0; i < 8; i++)
    eng_mesh_add_vert(mesh, eng_vec3(eng_from_float(c[i][0]),
                                      eng_from_float(c[i][1]),
                                      eng_from_float(c[i][2])));

  /* outward-facing winding per face, 2 tris each */
  int faces[6][4] = {
    {0,1,2,3}, /* -Z */
    {5,4,7,6}, /* +Z */
    {4,0,3,7}, /* -X */
    {1,5,6,2}, /* +X */
    {4,5,1,0}, /* -Y */
    {3,2,6,7}, /* +Y */
  };
  for (int f = 0; f < 6; f++) {
    eng_mesh_add_tri(mesh, faces[f][0], faces[f][1], faces[f][2]);
    eng_mesh_add_tri(mesh, faces[f][0], faces[f][2], faces[f][3]);
  }
}

/* static: eng_mesh_t is a flat pool sized for the active tier's full
 * capacity (up to 131072 tris on Tier 3) -- too large for the stack. */
static eng_mesh_t mesh;

int main(void) {
  build_cube(&mesh);

  assert(mesh.vert_count == 8);
  assert(mesh.tri_count == 12);

  int rc = eng_mesh_build_topology(&mesh, 20.0f);
  assert(rc == 0);
  printf("edge_count = %u\n", mesh.edge_count);
  assert(mesh.edge_count == 18);

  int boundary = 0, crease = 0;
  for (uint16_t i = 0; i < mesh.edge_count; i++) {
    if (mesh.edges[i].flags & ENG_EDGE_BOUNDARY) boundary++;
    if (mesh.edges[i].flags & ENG_EDGE_CREASE)   crease++;
  }
  printf("boundary = %d, crease = %d\n", boundary, crease);
  assert(boundary == 0);   /* closed manifold */
  assert(crease == 12);    /* real cube edges, not the 6 face diagonals */

  /* Silhouette test: camera far along +Z looking at the cube.
   * The 4 crease edges forming the cube's +Z/-Z face boundary that sit
   * between a front-facing and back-facing pair should NOT show up here
   * since they're flagged CREASE already (crease wins, by design).
   * So we just check the call doesn't crash and touches non-crease,
   * non-boundary edges only -- on this cube that set is empty (all 18
   * edges are either boundary(0) or crease(12) or diagonal-non-crease(6),
   * and diagonals are coplanar so can't be silhouettes either). This
   * confirms the "crease wins over silhouette recompute" rule holds. */
  eng_mesh_classify_silhouettes(&mesh, eng_vec3(eng_from_float(0), eng_from_float(0), eng_from_float(5)),
                                 0, eng_vec3(0,0,0));
  int silhouette = 0;
  for (uint16_t i = 0; i < mesh.edge_count; i++)
    if (mesh.edges[i].flags & ENG_EDGE_SILHOUETTE) silhouette++;
  printf("silhouette = %d\n", silhouette);
  assert(silhouette == 0);

  printf("test_topology: PASS\n");
  return 0;
}
