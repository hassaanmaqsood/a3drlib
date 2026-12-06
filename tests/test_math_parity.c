#include "eng_math.h"
#include <stdio.h>

/* Same source, compiled once per tier (-DENG_TIER_1 vs -DENG_TIER_3).
 * Runs identical perspective + ortho projections on a handful of points
 * and prints the result as plain floats so a shell script can diff the
 * two tiers' output within tolerance -- this is the Phase 1 gate:
 * Q16.16 vs float32 must agree within < 0.5%. */
int main(void) {
  eng_mat4_t persp = eng_mat4_perspective(1.0471975512f /* 60 deg */, 1.333f, 0.1f, 100.0f);
  eng_mat4_t ortho = eng_mat4_ortho(-5, 5, -5, 5, 0.1f, 100.0f);

  eng_vec3_t pts[5] = {
    eng_vec3(eng_from_float(0.0f), eng_from_float(0.0f), eng_from_float(-5.0f)),
    eng_vec3(eng_from_float(1.5f), eng_from_float(-2.0f), eng_from_float(-10.0f)),
    eng_vec3(eng_from_float(-3.0f), eng_from_float(3.0f), eng_from_float(-20.0f)),
    eng_vec3(eng_from_float(0.25f), eng_from_float(0.75f), eng_from_float(-1.5f)),
    eng_vec3(eng_from_float(4.0f), eng_from_float(4.0f), eng_from_float(-50.0f)),
  };

  for (int i = 0; i < 5; i++) {
    eng_vec3_t p = eng_mat4_mul_point(&persp, pts[i]);
    printf("persp %d: %f %f %f\n", i, eng_to_float(p.x), eng_to_float(p.y), eng_to_float(p.z));
  }
  for (int i = 0; i < 5; i++) {
    eng_vec3_t o = eng_mat4_mul_point(&ortho, pts[i]);
    printf("ortho %d: %f %f %f\n", i, eng_to_float(o.x), eng_to_float(o.y), eng_to_float(o.z));
  }
  return 0;
}
