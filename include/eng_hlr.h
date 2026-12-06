#ifndef A3DR_ENG_HLR_H
#define A3DR_ENG_HLR_H

#include "eng_core.h"

/* ---------------------------------------------------------------------
 * Analytical HLR: reads the same eng_mesh_t + baked edge flags every
 * other tier reads (ENG_EDGE_BOUNDARY/CREASE/SILHOUETTE -- an edge with
 * none of those set is a pure interior diagonal, skipped here exactly
 * as in Tier 1). Output is EXACT 2D line segments in real-world units,
 * not pixels: this is what feeds SVG/DXF, not a rasterizer.
 *
 * Always double precision, even when the mesh itself is Tier 0/1 fixed
 * point -- converted once at the project step. This is offline/CAD-
 * export work, not a per-frame hot path; precision matters more than
 * cycles here, the opposite tradeoff from every rendering tier.
 * ------------------------------------------------------------------- */

typedef struct { double x, y; } hlr_v2_t;

typedef struct {
  hlr_v2_t a, b;   /* 2D sheet-space endpoints, real units */
  int      visible; /* 1 = drawn solid, 0 = drawn dashed (hidden) */
} hlr_seg_t;

/* An orthonormal view basis: right/up span the 2D sheet; `dir` points
 * from the scene toward the camera (used only to rank depth and to
 * discard back-facing triangles -- doc Section 4, step 2). */
typedef struct {
  double right[3], up[3], dir[3];
} eng_view_t;

/* Build a view basis looking along `dir` (need not be normalized).
 * Degenerates only if dir is parallel to (0,1,0); falls back to (0,0,1)
 * as the up-reference in that case. */
void eng_view_from_dir(const double dir[3], eng_view_t *out);

/* Standard engineering views, ISO first-angle convention. */
typedef enum { ENG_VIEW_FRONT, ENG_VIEW_TOP, ENG_VIEW_RIGHT, ENG_VIEW_ISO } eng_view_preset_t;
void eng_view_preset(eng_view_preset_t preset, eng_view_t *out);

/* Compute the visible/hidden segment list for `mesh` seen from `view`.
 * Writes up to max_out segments into out[], returns the count written
 * (never more than max_out; if the mesh needs more, the extra segments
 * are simply not emitted -- caller should size max_out generously,
 * e.g. 4x edge_count, since a convex mesh's edges split into few
 * pieces but a concave one can split into more). */
int eng_hlr_compute(const eng_mesh_t *mesh, const eng_view_t *view,
                     hlr_seg_t *out, int max_out);

#endif /* A3DR_ENG_HLR_H */
