#ifndef T0_CUBE_ASSET_H
#define T0_CUBE_ASSET_H

#include "eng_tier0.h"

#define Q8(f) ((eng_real_t)((f) * 256))

static const eng_vec3_t t0_cube_verts[8] ENG_T0_MESH_ATTR = {
  { Q8(-1), Q8(-1), Q8(-1) }, { Q8( 1), Q8(-1), Q8(-1) },
  { Q8( 1), Q8( 1), Q8(-1) }, { Q8(-1), Q8( 1), Q8(-1) },
  { Q8(-1), Q8(-1), Q8( 1) }, { Q8( 1), Q8(-1), Q8( 1) },
  { Q8( 1), Q8( 1), Q8( 1) }, { Q8(-1), Q8( 1), Q8( 1) },
};

/* 2 tris/face x 6 faces, outward winding -- Z pre-pass occluders only */
static const eng_t0_tri_t t0_cube_tris[12] ENG_T0_MESH_ATTR = {
  {0,1,2}, {0,2,3}, /* -Z */
  {5,4,7}, {5,7,6}, /* +Z */
  {4,0,3}, {4,3,7}, /* -X */
  {1,5,6}, {1,6,2}, /* +X */
  {4,5,1}, {4,1,0}, /* -Y */
  {3,2,6}, {3,6,7}, /* +Y */
};

/* All 12 real cube edges. Baked offline by eng_mesh_build_topology():
 * boundary=0 (closed manifold), crease=12 at 90deg dihedral, and the
 * 6 face-diagonal edges are correctly excluded (0deg dihedral, same
 * plane) -- see tests/test_topology.c Phase 1 gate. */
static const eng_t0_edge_t t0_cube_edges[12] ENG_T0_MESH_ATTR = {
  {0,1}, {1,2}, {2,3}, {3,0},
  {4,5}, {5,6}, {6,7}, {7,4},
  {0,4}, {1,5}, {2,6}, {3,7},
};

static const eng_t0_mesh_t t0_cube = {
  t0_cube_verts, 8,
  t0_cube_tris, 12,
  t0_cube_edges, 12,
};

#endif
