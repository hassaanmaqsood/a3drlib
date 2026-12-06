#include "eng_export.h"

static void pair_i(FILE *f, int code, int v) { fprintf(f, "%d\n%d\n", code, v); }
static void pair_s(FILE *f, int code, const char *v) { fprintf(f, "%d\n%s\n", code, v); }
static void pair_d(FILE *f, int code, double v) { fprintf(f, "%d\n%.6f\n", code, v); }

int eng_export_dxf(FILE *f, const hlr_seg_t *segs, int n, double scale) {
  if (n <= 0) return -1;

  /* HEADER: just the one variable a CAD importer actually checks */
  pair_s(f, 0, "SECTION"); pair_s(f, 2, "HEADER");
  pair_s(f, 9, "$INSUNITS"); pair_i(f, 70, 4); /* 4 = millimeters */
  pair_s(f, 0, "ENDSEC");

  /* TABLES: LTYPE (CONTINUOUS, DASHED) + LAYER (VISIBLE on CONTINUOUS,
   * HIDDEN on DASHED). ACI color 7 = default (black/white), 1 = red,
   * kept simple -- a real job would map ISO 128 pen weights to color
   * or lineweight here too. */
  pair_s(f, 0, "SECTION"); pair_s(f, 2, "TABLES");

  pair_s(f, 0, "TABLE"); pair_s(f, 2, "LTYPE"); pair_i(f, 70, 2);
  pair_s(f, 0, "LTYPE"); pair_s(f, 2, "CONTINUOUS"); pair_i(f, 70, 0);
  pair_s(f, 3, "Solid line"); pair_i(f, 72, 65); pair_i(f, 73, 0); pair_d(f, 40, 0.0);
  pair_s(f, 0, "LTYPE"); pair_s(f, 2, "DASHED"); pair_i(f, 70, 0);
  pair_s(f, 3, "Dashed line"); pair_i(f, 72, 65); pair_i(f, 73, 2); pair_d(f, 40, 1.5);
  pair_d(f, 49, 1.0); pair_i(f, 74, 0); pair_d(f, 49, -0.5); pair_i(f, 74, 0);
  pair_s(f, 0, "ENDTAB");

  pair_s(f, 0, "TABLE"); pair_s(f, 2, "LAYER"); pair_i(f, 70, 2);
  pair_s(f, 0, "LAYER"); pair_s(f, 2, "VISIBLE"); pair_i(f, 70, 0);
  pair_i(f, 62, 7); pair_s(f, 6, "CONTINUOUS");
  pair_s(f, 0, "LAYER"); pair_s(f, 2, "HIDDEN"); pair_i(f, 70, 0);
  pair_i(f, 62, 7); pair_s(f, 6, "DASHED");
  pair_s(f, 0, "ENDTAB");

  pair_s(f, 0, "ENDSEC");

  /* ENTITIES */
  pair_s(f, 0, "SECTION"); pair_s(f, 2, "ENTITIES");
  for (int i = 0; i < n; i++) {
    pair_s(f, 0, "LINE");
    pair_s(f, 8, segs[i].visible ? "VISIBLE" : "HIDDEN");
    pair_d(f, 10, segs[i].a.x * scale); pair_d(f, 20, segs[i].a.y * scale); pair_d(f, 30, 0.0);
    pair_d(f, 11, segs[i].b.x * scale); pair_d(f, 21, segs[i].b.y * scale); pair_d(f, 31, 0.0);
  }
  pair_s(f, 0, "ENDSEC");

  pair_s(f, 0, "EOF");
  return 0;
}
