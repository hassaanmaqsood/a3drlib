#ifndef CUBE_BAKED_H
#define CUBE_BAKED_H
#include "eng_core.h"

#define Q16(f) ((eng_real_t)((f) * 65536.0))

static const eng_vec3_t cube_verts[8] = {
  { Q16(-1), Q16(-1), Q16(-1) }, { Q16( 1), Q16(-1), Q16(-1) },
  { Q16( 1), Q16( 1), Q16(-1) }, { Q16(-1), Q16( 1), Q16(-1) },
  { Q16(-1), Q16(-1), Q16( 1) }, { Q16( 1), Q16(-1), Q16( 1) },
  { Q16( 1), Q16( 1), Q16( 1) }, { Q16(-1), Q16( 1), Q16( 1) },
};

static const eng_tri_t cube_tris[12] = {
  {0,1,2}, {0,2,3}, {5,4,7}, {5,7,6}, {4,0,3}, {4,3,7},
  {1,5,6}, {1,6,2}, {4,5,1}, {4,1,0}, {3,2,6}, {3,6,7},
};

/* face normals, precomputed offline (matches eng_mesh_build_topology's
 * own face_normal() for this winding) */
static const eng_vec3_t cube_face_normal[12] = {
  { 0, 0, Q16(-1) }, { 0, 0, Q16(-1) },
  { 0, 0, Q16( 1) }, { 0, 0, Q16( 1) },
  { Q16(-1), 0, 0 }, { Q16(-1), 0, 0 },
  { Q16( 1), 0, 0 }, { Q16( 1), 0, 0 },
  { 0, Q16(-1), 0 }, { 0, Q16(-1), 0 },
  { 0, Q16( 1), 0 }, { 0, Q16( 1), 0 },
};

/* all 18 edges, final flags already resolved (boundary=0, crease=12
 * real edges, 6 diagonals unflagged) -- same result Phase 1's
 * eng_mesh_build_topology() computes, baked here instead of recomputed */
static const eng_edge_t cube_edges[18] = {
  {0,1, 0,ENG_NONE, ENG_EDGE_CREASE}, {1,2, 0,7,  ENG_EDGE_CREASE},
  {2,0, 0,1,  0},                     {2,3, 1,10, ENG_EDGE_CREASE},
  {3,0, 1,4,  ENG_EDGE_CREASE},       {5,4, 2,ENG_NONE, ENG_EDGE_CREASE},
  {4,7, 2,3,  0},                     {7,6, 3,11, ENG_EDGE_CREASE},
  {5,7, 2,5,  ENG_EDGE_CREASE},       {4,3, 4,5,  0},
  {3,7, 5,ENG_NONE, ENG_EDGE_CREASE}, {1,6, 6,7,  ENG_EDGE_CREASE},
  {6,2, 6,ENG_NONE, ENG_EDGE_CREASE}, {4,5, 8,9,  0},
  {5,1, 8,6,  ENG_EDGE_CREASE},       {1,0, 9,ENG_NONE, ENG_EDGE_CREASE},
  {2,6, 10,ENG_NONE, ENG_EDGE_CREASE},{6,7, 11,ENG_NONE, ENG_EDGE_CREASE},
};

static void cube_mesh_load(eng_mesh_t *m) {
  eng_mesh_init(m);
  for (int i = 0; i < 8; i++) { m->verts[i] = cube_verts[i]; }
  m->vert_count = 8;
  for (int i = 0; i < 12; i++) { m->tris[i] = cube_tris[i]; m->face_normal[i] = cube_face_normal[i]; }
  m->tri_count = 12;
  for (int i = 0; i < 18; i++) m->edges[i] = cube_edges[i];
  m->edge_count = 18;
}

#endif
