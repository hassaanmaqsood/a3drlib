#include "eng_export.h"
#include <float.h>

int eng_export_svg(FILE *f, const hlr_seg_t *segs, int n, double scale) {
  if (n <= 0) return -1;

  double minx=DBL_MAX, maxx=-DBL_MAX, miny=DBL_MAX, maxy=-DBL_MAX;
  for (int i = 0; i < n; i++) {
    double xs[2] = { segs[i].a.x*scale, segs[i].b.x*scale };
    double ys[2] = { segs[i].a.y*scale, segs[i].b.y*scale };
    for (int k = 0; k < 2; k++) {
      if (xs[k] < minx) minx = xs[k];
      if (xs[k] > maxx) maxx = xs[k];
      if (ys[k] < miny) miny = ys[k];
      if (ys[k] > maxy) maxy = ys[k];
    }
  }
  double margin = (maxx-minx) * 0.05 + 1.0;
  minx -= margin; maxx += margin; miny -= margin; maxy += margin;
  double w = maxx - minx, h = maxy - miny;

  /* SVG y grows downward; sheet y (from eng_hlr's `up` basis) grows
   * upward -- flip here, once, rather than baking a sign flip into
   * the analytical math that every other consumer (DXF, a future
   * raster preview) would then have to undo. */
  #define FLIPY(y) (miny + maxy - (y))

  fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
  fprintf(f, "<svg xmlns=\"http://www.w3.org/2000/svg\" "
             "width=\"%.3fmm\" height=\"%.3fmm\" "
             "viewBox=\"%.4f %.4f %.4f %.4f\">\n", w, h, minx, miny, w, h);

  fprintf(f, "  <g class=\"visible-outline\" stroke=\"#000\" stroke-width=\"0.50\" "
             "fill=\"none\" stroke-linecap=\"round\">\n");
  for (int i = 0; i < n; i++) {
    if (!segs[i].visible) continue;
    fprintf(f, "    <line x1=\"%.4f\" y1=\"%.4f\" x2=\"%.4f\" y2=\"%.4f\"/>\n",
            segs[i].a.x*scale, FLIPY(segs[i].a.y*scale),
            segs[i].b.x*scale, FLIPY(segs[i].b.y*scale));
  }
  fprintf(f, "  </g>\n");

  fprintf(f, "  <g class=\"hidden\" stroke=\"#000\" stroke-width=\"0.25\" "
             "stroke-dasharray=\"2,1.5\" fill=\"none\" stroke-linecap=\"round\">\n");
  for (int i = 0; i < n; i++) {
    if (segs[i].visible) continue;
    fprintf(f, "    <line x1=\"%.4f\" y1=\"%.4f\" x2=\"%.4f\" y2=\"%.4f\"/>\n",
            segs[i].a.x*scale, FLIPY(segs[i].a.y*scale),
            segs[i].b.x*scale, FLIPY(segs[i].b.y*scale));
  }
  fprintf(f, "  </g>\n");
  fprintf(f, "</svg>\n");

  #undef FLIPY
  return 0;
}
