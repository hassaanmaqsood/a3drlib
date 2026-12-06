#ifndef A3DR_ENG_CORE_H
#define A3DR_ENG_CORE_H

#include "eng_config.h"
#include "eng_math.h"
#include <stdint.h>

/* ---------------------------------------------------------------------
 * Topological edge. One per unique (v0,v1) pair across the whole mesh.
 * tri_a/tri_b are the (at most two, for manifold input) triangles that
 * share it. ENG_NONE marks a boundary (open) edge.
 * ------------------------------------------------------------------- */
typedef struct {
  eng_idx_t v0, v1;
  eng_idx_t tri_a, tri_b;
  uint8_t   flags;
} eng_edge_t;

#define ENG_EDGE_BOUNDARY      0x01u
#define ENG_EDGE_CREASE        0x02u
#define ENG_EDGE_BREP_EXPLICIT 0x04u
#define ENG_EDGE_SILHOUETTE    0x08u /* set per-frame, not baked */

typedef struct {
  eng_idx_t i0, i1, i2;
} eng_tri_t;

/* A mesh is a flat static pool: vertex positions, triangle indices,
 * and the baked edge table. Baked once (bake_mesh.py offline, or
 * eng_mesh_build_topology() on load) and reused every frame. */
typedef struct {
  eng_vec3_t verts[ENG_MAX_VERTS];
  uint16_t   vert_count;

  eng_tri_t  tris[ENG_MAX_TRIS];
  uint16_t   tri_count;

  eng_vec3_t face_normal[ENG_MAX_TRIS]; /* cached, one per triangle */

  eng_edge_t edges[ENG_MAX_EDGES];
  uint16_t   edge_count;
} eng_mesh_t;

typedef enum { ENG_CAM_PERSPECTIVE, ENG_CAM_ORTHOGRAPHIC } eng_cam_kind_t;

typedef struct {
  eng_cam_kind_t kind;
  eng_vec3_t     pos;
  eng_mat4_t     view;
  eng_mat4_t     proj;
} eng_camera_t;

typedef struct {
  uint8_t  shading_mode;    /* NONE, FLAT, GOURAUD, PBR_LITE */
  uint8_t  edge_flags;      /* VISIBLE_CREASE | SILHOUETTE | HIDDEN_DASHED */
  float    crease_angle_deg;
  float    dash_len_px;
  float    gap_len_px;
  float    res_scale;
} eng_render_cfg_t;

#define ENG_SHADE_NONE     0
#define ENG_SHADE_FLAT     1
#define ENG_SHADE_GOURAUD  2
#define ENG_SHADE_PBR_LITE 3

#define ENG_EDGEFLAG_VISIBLE_CREASE 0x01u
#define ENG_EDGEFLAG_SILHOUETTE     0x02u
#define ENG_EDGEFLAG_HIDDEN_DASHED  0x04u

/* ---- API ---- */

/* Reset a mesh pool to empty. Call before loading verts/tris into it. */
void eng_mesh_init(eng_mesh_t *mesh);

/* Append geometry. Returns 0 on success, -1 if a pool is full.
 * This is the only way data enters a mesh — no direct struct pokes
 * from outside this module, so pool bounds are checked in one place. */
int eng_mesh_add_vert(eng_mesh_t *mesh, eng_vec3_t p);
int eng_mesh_add_tri(eng_mesh_t *mesh, eng_idx_t i0, eng_idx_t i1, eng_idx_t i2);

/* Build the edge table from tris[]: face adjacency + crease classification.
 * O(tri_count) with a small hash over vertex-index pairs; no heap.
 * Call once after all tris are added (offline bake or on load). */
int eng_mesh_build_topology(eng_mesh_t *mesh, float crease_angle_deg);

/* Per-frame: classify which already-baked smooth edges are silhouettes
 * for the given view vector. Crease/boundary edges are untouched —
 * they are always a visibility candidate, never re-derived.
 * view_dir is "toward the surface", i.e. p - cam_pos for perspective,
 * or the constant camera forward axis for orthographic. */
void eng_mesh_classify_silhouettes(eng_mesh_t *mesh, eng_vec3_t cam_pos,
                                    int orthographic, eng_vec3_t ortho_view_dir);

#endif /* A3DR_ENG_CORE_H */
