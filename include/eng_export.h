#ifndef A3DR_ENG_EXPORT_H
#define A3DR_ENG_EXPORT_H

#include "eng_hlr.h"
#include <stdio.h>

/* Streaming writers: one pass over the segment list, no intermediate
 * DOM/tree -- matches the doc's "~250/450 LOC, zero deps" budget.
 * `scale` converts a segment's native units to millimeters (pass 1.0
 * if your mesh is already authored in mm). Both return 0 on success. */

int eng_export_svg(FILE *f, const hlr_seg_t *segs, int n, double scale);
int eng_export_dxf(FILE *f, const hlr_seg_t *segs, int n, double scale);

/* Out-of-process DWG bridge (POSIX only: fork/exec). Writes a temp DXF
 * via eng_export_dxf(), then shells out to `converter_path` (e.g. a
 * built dxf2dwg) to produce dwg_out_path. See eng_export_dwg_bridge.c
 * for why this is a subprocess call and not linked-in DWG code. */
int eng_export_dwg_bridge(const char *converter_path, const char *dxf_tmp_path,
                           const char *dwg_out_path, const hlr_seg_t *segs,
                           int n, double scale);

#endif /* A3DR_ENG_EXPORT_H */
