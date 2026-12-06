#include "eng_hlr.h"
#include <math.h>

static void v3norm(double v[3]) {
  double len = sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
  if (len > 1e-12) { v[0]/=len; v[1]/=len; v[2]/=len; }
}
static void v3cross(const double a[3], const double b[3], double out[3]) {
  out[0] = a[1]*b[2]-a[2]*b[1];
  out[1] = a[2]*b[0]-a[0]*b[2];
  out[2] = a[0]*b[1]-a[1]*b[0];
}
static double v3dot(const double a[3], const double b[3]) {
  return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

void eng_view_from_dir(const double dir[3], eng_view_t *out) {
  double d[3] = { dir[0], dir[1], dir[2] };
  v3norm(d);
  double world_up[3] = { 0, 1, 0 };
  if (fabs(v3dot(d, world_up)) > 0.999) { world_up[0]=0; world_up[1]=0; world_up[2]=1; }
  double right[3]; v3cross(world_up, d, right); v3norm(right);
  double up[3]; v3cross(d, right, up); v3norm(up);
  for (int i = 0; i < 3; i++) { out->right[i] = right[i]; out->up[i] = up[i]; out->dir[i] = d[i]; }
}

void eng_view_preset(eng_view_preset_t preset, eng_view_t *out) {
  double d[3];
  switch (preset) {
    case ENG_VIEW_FRONT: d[0]=0; d[1]=0; d[2]=1; break;
    case ENG_VIEW_TOP:   d[0]=0; d[1]=1; d[2]=0; break;
    case ENG_VIEW_RIGHT: d[0]=1; d[1]=0; d[2]=0; break;
    default:             d[0]=1; d[1]=1; d[2]=1; break; /* ISO */
  }
  eng_view_from_dir(d, out);
}

typedef struct {
  hlr_v2_t p[3];
  double   z[3];
  double   bbminx, bbmaxx, bbminy, bbmaxy;
} proj_tri_t;

static double to_double(eng_real_t r) {
#if ENG_FIXED
  return (double)r / (double)ENG_ONE;
#else
  return (double)r;
#endif
}

static void project_point(const eng_view_t *v, eng_vec3_t p, hlr_v2_t *out2d, double *outz) {
  double pd[3] = { to_double(p.x), to_double(p.y), to_double(p.z) };
  out2d->x = v3dot(pd, v->right);
  out2d->y = v3dot(pd, v->up);
  *outz = -v3dot(pd, v->dir); /* smaller = nearer the camera */
}

/* Parametric clip of segment A->B (t in [0,1]) against one convex 2D
 * triangle via its three affine edge functions. See eng_hlr.h / the
 * architecture doc Section 4 step 3 (Cyrus-Beck style). Returns 1 and
 * [tlo,thi] if the overlap is non-empty, 0 otherwise. */
static int clip_segment_to_triangle(hlr_v2_t A, hlr_v2_t B, const proj_tri_t *t,
                                     double *tlo_out, double *thi_out) {
  hlr_v2_t v0 = t->p[0], v1 = t->p[1], v2 = t->p[2];
  /* force CCW in 2D regardless of 3D winding (we already filtered to
   * front-facing triangles, but projection parity can still flip it) */
  double area2 = (v1.x-v0.x)*(v2.y-v0.y) - (v1.y-v0.y)*(v2.x-v0.x);
  if (area2 < 0) { hlr_v2_t tmp = v1; v1 = v2; v2 = tmp; }

  hlr_v2_t edges[3][2] = { {v0,v1}, {v1,v2}, {v2,v0} };
  double tlo = 0.0, thi = 1.0;
  double dx = B.x - A.x, dy = B.y - A.y;

  for (int i = 0; i < 3; i++) {
    double ex = edges[i][1].x - edges[i][0].x, ey = edges[i][1].y - edges[i][0].y;
    /* E(P) = cross(edge_dir, P - edge_start); affine in P, >=0 means
     * P is on the interior side (CCW polygon). */
    double e_at = (ex*(A.y-edges[i][0].y) - ey*(A.x-edges[i][0].x));
    double e_bt = (ex*(A.y+dy-edges[i][0].y) - ey*(A.x+dx-edges[i][0].x));
    double slope = e_bt - e_at;
    if (fabs(slope) < 1e-12) {
      if (e_at < -1e-9) return 0; /* parallel and entirely outside this edge */
      continue;                   /* parallel and entirely inside: no constraint */
    }
    double root = -e_at / slope;
    if (slope > 0) { if (root > tlo) tlo = root; }
    else           { if (root < thi) thi = root; }
    if (tlo > thi) return 0;
  }
  *tlo_out = tlo; *thi_out = thi;
  return (thi - tlo) > 1e-9;
}

static double tri_depth_at(const proj_tri_t *t, hlr_v2_t P) {
  hlr_v2_t v0=t->p[0], v1=t->p[1], v2=t->p[2];
  double area2 = (v1.x-v0.x)*(v2.y-v0.y) - (v1.y-v0.y)*(v2.x-v0.x);
  if (fabs(area2) < 1e-12) return t->z[0];
  double w0 = ((v1.x-P.x)*(v2.y-P.y) - (v1.y-P.y)*(v2.x-P.x)) / area2;
  double w1 = ((v2.x-P.x)*(v0.y-P.y) - (v2.y-P.y)*(v0.x-P.x)) / area2;
  double w2 = 1.0 - w0 - w1;
  return w0*t->z[0] + w1*t->z[1] + w2*t->z[2];
}

#define MAX_TRIS_STATIC ENG_MAX_TRIS
#define MAX_INTERVALS 128
#define DEPTH_EPS 1e-6
#define MERGE_EPS 1e-6
#define DEDUP_EPS 1e-6

int eng_hlr_compute(const eng_mesh_t *mesh, const eng_view_t *view,
                     hlr_seg_t *out, int max_out) {
  static proj_tri_t ptri[MAX_TRIS_STATIC];
  static int front_facing[MAX_TRIS_STATIC];

  for (uint16_t t = 0; t < mesh->tri_count; t++) {
    const eng_tri_t *tri = &mesh->tris[t];
    eng_idx_t idx[3] = { tri->i0, tri->i1, tri->i2 };
    double minx=1e300, maxx=-1e300, miny=1e300, maxy=-1e300;
    for (int k = 0; k < 3; k++) {
      project_point(view, mesh->verts[idx[k]], &ptri[t].p[k], &ptri[t].z[k]);
      if (ptri[t].p[k].x < minx) minx = ptri[t].p[k].x;
      if (ptri[t].p[k].x > maxx) maxx = ptri[t].p[k].x;
      if (ptri[t].p[k].y < miny) miny = ptri[t].p[k].y;
      if (ptri[t].p[k].y > maxy) maxy = ptri[t].p[k].y;
    }
    ptri[t].bbminx = minx; ptri[t].bbmaxx = maxx;
    ptri[t].bbminy = miny; ptri[t].bbmaxy = maxy;

    double nd[3] = { to_double(mesh->face_normal[t].x),
                     to_double(mesh->face_normal[t].y),
                     to_double(mesh->face_normal[t].z) };
    front_facing[t] = v3dot(nd, view->dir) > 0.0;
  }

  int n_out = 0;

  for (uint16_t e = 0; e < mesh->edge_count && n_out < max_out; e++) {
    const eng_edge_t *edg = &mesh->edges[e];
    if (!(edg->flags & (ENG_EDGE_BOUNDARY | ENG_EDGE_CREASE | ENG_EDGE_SILHOUETTE)))
      continue;

    hlr_v2_t A, B; double zA, zB;
    project_point(view, mesh->verts[edg->v0], &A, &zA);
    project_point(view, mesh->verts[edg->v1], &B, &zB);

    /* An edge running exactly along the view axis (common for any
     * principal/orthographic view of an axis-aligned part -- e.g. the
     * FRONT view of a cube has 4 such edges) projects to a single
     * point: zero on-screen extent, not a degenerate "very short
     * line". It isn't occluded in the usual sense -- it just isn't a
     * drawable 2D line at all, so it's dropped before any clipping,
     * not emitted as a zero-length hidden segment. */
    if (fabs(B.x-A.x) < 1e-9 && fabs(B.y-A.y) < 1e-9) continue;

    double ebminx = A.x < B.x ? A.x : B.x, ebmaxx = A.x > B.x ? A.x : B.x;
    double ebminy = A.y < B.y ? A.y : B.y, ebmaxy = A.y > B.y ? A.y : B.y;

    double occ_lo[MAX_INTERVALS], occ_hi[MAX_INTERVALS];
    int n_occ = 0;

    for (uint16_t t = 0; t < mesh->tri_count; t++) {
      if (t == edg->tri_a || t == edg->tri_b) continue; /* self-occlusion guard */
      if (!front_facing[t]) continue;                    /* doc Sec.4 step 2 */
      if (ptri[t].bbmaxx < ebminx - 1e-9 || ptri[t].bbminx > ebmaxx + 1e-9) continue;
      if (ptri[t].bbmaxy < ebminy - 1e-9 || ptri[t].bbminy > ebmaxy + 1e-9) continue;

      double tlo, thi;
      if (!clip_segment_to_triangle(A, B, &ptri[t], &tlo, &thi)) continue;

      double tmid = (tlo + thi) * 0.5;
      hlr_v2_t Pmid = { A.x + tmid*(B.x-A.x), A.y + tmid*(B.y-A.y) };
      double edge_z = zA + tmid*(zB-zA);
      double tri_z  = tri_depth_at(&ptri[t], Pmid);

      if (edge_z > tri_z + DEPTH_EPS && n_occ < MAX_INTERVALS) {
        occ_lo[n_occ] = tlo; occ_hi[n_occ] = thi; n_occ++;
      }
    }

    /* sort (insertion sort: n_occ is small) + merge overlapping/touching */
    for (int i = 1; i < n_occ; i++) {
      double lo = occ_lo[i], hi = occ_hi[i]; int j = i - 1;
      while (j >= 0 && occ_lo[j] > lo) { occ_lo[j+1]=occ_lo[j]; occ_hi[j+1]=occ_hi[j]; j--; }
      occ_lo[j+1] = lo; occ_hi[j+1] = hi;
    }
    double merged_lo[MAX_INTERVALS], merged_hi[MAX_INTERVALS]; int n_merged = 0;
    for (int i = 0; i < n_occ; i++) {
      if (n_merged > 0 && occ_lo[i] <= merged_hi[n_merged-1] + MERGE_EPS) {
        if (occ_hi[i] > merged_hi[n_merged-1]) merged_hi[n_merged-1] = occ_hi[i];
      } else {
        merged_lo[n_merged] = occ_lo[i]; merged_hi[n_merged] = occ_hi[i]; n_merged++;
      }
    }

    /* walk [0,1], emitting visible gaps and hidden (merged) intervals */
    double cursor = 0.0;
    for (int i = 0; i <= n_merged && n_out < max_out; i++) {
      double seg_lo, seg_hi; int visible;
      if (i < n_merged) {
        if (merged_lo[i] > cursor + MERGE_EPS) {
          seg_lo = cursor; seg_hi = merged_lo[i]; visible = 1;
          hlr_v2_t pa = { A.x+seg_lo*(B.x-A.x), A.y+seg_lo*(B.y-A.y) };
          hlr_v2_t pb = { A.x+seg_hi*(B.x-A.x), A.y+seg_hi*(B.y-A.y) };
          out[n_out].a = pa; out[n_out].b = pb; out[n_out].visible = visible; n_out++;
          if (n_out >= max_out) break;
        }
        seg_lo = merged_lo[i]; seg_hi = merged_hi[i]; visible = 0;
        cursor = merged_hi[i];
      } else {
        if (cursor >= 1.0 - MERGE_EPS) break;
        seg_lo = cursor; seg_hi = 1.0; visible = 1;
      }
      hlr_v2_t pa = { A.x+seg_lo*(B.x-A.x), A.y+seg_lo*(B.y-A.y) };
      hlr_v2_t pb = { A.x+seg_hi*(B.x-A.x), A.y+seg_hi*(B.y-A.y) };
      out[n_out].a = pa; out[n_out].b = pb; out[n_out].visible = visible; n_out++;
    }
  }

  /* duplicate removal: coincident 2D segments (e.g. a true edge-on
   * orthographic view where a front edge projects onto a rear one) --
   * keep VISIBLE over HIDDEN, per doc Section 4 step 4 */
  int same_point = 0;
  for (int i = 0; i < n_out; i++) {
    if (out[i].visible == -1) continue;
    for (int j = i+1; j < n_out; j++) {
      if (out[j].visible == -1) continue;
      int match_fwd = (fabs(out[i].a.x-out[j].a.x) < DEDUP_EPS && fabs(out[i].a.y-out[j].a.y) < DEDUP_EPS &&
                        fabs(out[i].b.x-out[j].b.x) < DEDUP_EPS && fabs(out[i].b.y-out[j].b.y) < DEDUP_EPS);
      int match_rev = (fabs(out[i].a.x-out[j].b.x) < DEDUP_EPS && fabs(out[i].a.y-out[j].b.y) < DEDUP_EPS &&
                        fabs(out[i].b.x-out[j].a.x) < DEDUP_EPS && fabs(out[i].b.y-out[j].a.y) < DEDUP_EPS);
      if (match_fwd || match_rev) {
        same_point++;
        if (out[i].visible || out[j].visible) { out[i].visible = 1; out[j].visible = -1; }
        else out[j].visible = -1;
      }
    }
  }
  int w = 0;
  for (int i = 0; i < n_out; i++) if (out[i].visible != -1) out[w++] = out[i];
  return w;
}
