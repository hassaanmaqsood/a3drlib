#include "eng_core.h"
#if defined(ENG_FREESTANDING)
  extern float cosf(float); /* see eng_math.h: prototype only, must not
                              * actually be called unless a real libm is
                              * linked -- true here since this file's
                              * only caller of cosf, eng_mesh_build_topology(),
                              * is unused and stripped in the Tier 1
                              * on-device build (see examples/esp32c3_demo). */
#else
  #include <math.h>
#endif

void eng_mesh_init(eng_mesh_t *mesh) {
  mesh->vert_count = 0;
  mesh->tri_count  = 0;
  mesh->edge_count = 0;
}

int eng_mesh_add_vert(eng_mesh_t *mesh, eng_vec3_t p) {
  if (mesh->vert_count >= ENG_MAX_VERTS) return -1;
  mesh->verts[mesh->vert_count++] = p;
  return 0;
}

int eng_mesh_add_tri(eng_mesh_t *mesh, eng_idx_t i0, eng_idx_t i1, eng_idx_t i2) {
  if (mesh->tri_count >= ENG_MAX_TRIS) return -1;
  eng_tri_t *t = &mesh->tris[mesh->tri_count];
  t->i0 = i0; t->i1 = i1; t->i2 = i2;
  mesh->tri_count++;
  return 0;
}

static eng_vec3_t face_normal(const eng_mesh_t *mesh, const eng_tri_t *t) {
  eng_vec3_t a = mesh->verts[t->i0];
  eng_vec3_t b = mesh->verts[t->i1];
  eng_vec3_t c = mesh->verts[t->i2];
  eng_vec3_t e1 = eng_sub(b, a);
  eng_vec3_t e2 = eng_sub(c, a);
  return eng_normalize(eng_cross(e1, e2));
}

/* Find an existing edge table entry with the reverse winding (b,a) of the
 * triangle edge (a,b) being processed. Returns its index or -1.
 * Linear scan: correct and simple (first-principles choice for Phase 1).
 * A production Tier 2/3 bake path can swap this for a hash map without
 * touching any caller — the function signature is the real interface. */
static int find_reverse_edge(const eng_mesh_t *mesh, eng_idx_t a, eng_idx_t b) {
  for (uint16_t i = 0; i < mesh->edge_count; i++) {
    const eng_edge_t *e = &mesh->edges[i];
    if (e->v0 == b && e->v1 == a) return (int)i;
  }
  return -1;
}

int eng_mesh_build_topology(eng_mesh_t *mesh, float crease_angle_deg) {
  mesh->edge_count = 0;

  /* 1. Cache face normals (needed for crease test and later shading). */
  for (uint16_t t = 0; t < mesh->tri_count; t++)
    mesh->face_normal[t] = face_normal(mesh, &mesh->tris[t]);

  /* 2. Build adjacency: each triangle contributes 3 directed edges.
   *    If the reverse of this edge already exists, they're the same
   *    topological edge seen from the other triangle -> fill tri_b.
   *    Otherwise it's a new edge (so far a boundary candidate). */
  for (uint16_t t = 0; t < mesh->tri_count; t++) {
    const eng_tri_t *tri = &mesh->tris[t];
    eng_idx_t pairs[3][2] = {
      { tri->i0, tri->i1 },
      { tri->i1, tri->i2 },
      { tri->i2, tri->i0 },
    };
    for (int k = 0; k < 3; k++) {
      eng_idx_t a = pairs[k][0], b = pairs[k][1];
      int rev = find_reverse_edge(mesh, a, b);
      if (rev >= 0) {
        mesh->edges[rev].tri_b = t;
        mesh->edges[rev].flags &= (uint8_t)~ENG_EDGE_BOUNDARY;
      } else {
        if (mesh->edge_count >= ENG_MAX_EDGES) return -1;
        eng_edge_t *e = &mesh->edges[mesh->edge_count++];
        e->v0 = a; e->v1 = b;
        e->tri_a = t; e->tri_b = (eng_idx_t)ENG_NONE;
        e->flags = ENG_EDGE_BOUNDARY;
      }
    }
  }

  /* 3. Crease classification: interior edges only (boundary edges are
   *    always drawn regardless of angle). cos(theta) compared directly
   *    to avoid an acos() per edge. */
  float cos_thresh = cosf(crease_angle_deg * (float)(3.14159265358979323846 / 180.0));
  for (uint16_t i = 0; i < mesh->edge_count; i++) {
    eng_edge_t *e = &mesh->edges[i];
    if (e->flags & ENG_EDGE_BOUNDARY) continue;
    eng_vec3_t na = mesh->face_normal[e->tri_a];
    eng_vec3_t nb = mesh->face_normal[e->tri_b];
    float d = eng_to_float(eng_dot(na, nb));
    if (d < cos_thresh) e->flags |= ENG_EDGE_CREASE;
  }
  return 0;
}

void eng_mesh_classify_silhouettes(eng_mesh_t *mesh, eng_vec3_t cam_pos,
                                    int orthographic, eng_vec3_t ortho_view_dir) {
  for (uint16_t i = 0; i < mesh->edge_count; i++) {
    eng_edge_t *e = &mesh->edges[i];
    e->flags &= (uint8_t)~ENG_EDGE_SILHOUETTE;

    /* Boundary edges have no second face; silhouette test is undefined
     * for them (open mesh), skip. Crease edges stay crease-only. */
    if (e->flags & ENG_EDGE_BOUNDARY) continue;
    if (e->flags & ENG_EDGE_CREASE) continue;

    eng_vec3_t na = mesh->face_normal[e->tri_a];
    eng_vec3_t nb = mesh->face_normal[e->tri_b];

    eng_vec3_t view;
    if (orthographic) {
      view = ortho_view_dir;
    } else {
      /* view vector from a representative point on the edge to the camera */
      view = eng_sub(cam_pos, mesh->verts[e->v0]);
    }

    int front_a = eng_to_float(eng_dot(na, view)) > 0.0f;
    int front_b = eng_to_float(eng_dot(nb, view)) > 0.0f;
    if (front_a != front_b) e->flags |= ENG_EDGE_SILHOUETTE;
  }
}
