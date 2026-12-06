#ifndef A3DR_ENG_TIER1_H
#define A3DR_ENG_TIER1_H

#include <stdint.h>
#include "eng_config.h"
#include "eng_math.h"
#include "eng_core.h"

/* ---------------------------------------------------------------------
 * Tier 1 (ESP32-C3 class: 400 KB SRAM, 32-bit, no FPU for hot paths)
 * consumes eng_mesh_t DIRECTLY -- the same struct and the same
 * eng_mesh_build_topology()/eng_mesh_classify_silhouettes() from Phase 1.
 * Unlike Tier 0, there is enough flash+SRAM to run the float-based
 * topology bake on-device at load time instead of requiring an offline
 * tool. This is the one real difference between the tiers: what Tier 0
 * cannot afford, Tier 1 just does. Per-vertex transform math still
 * stays in eng_real_t (Q16.16) -- no FPU on the hot per-pixel path.
 * ------------------------------------------------------------------- */

#define ENG_T1_TILE 32

typedef struct { int16_t sx, sy; uint16_t sz; } eng_t1_screen_vert_t;

/* One tile's working set: 32*32*2B color + 32*32*2B depth = 4 KB,
 * reused for every tile in the frame -- never a full-frame buffer. */
typedef struct {
  uint16_t color[ENG_T1_TILE * ENG_T1_TILE]; /* RGB565 */
  uint16_t z[ENG_T1_TILE * ENG_T1_TILE];      /* linear, 0=near 0xFFFF=far */
} eng_t1_tile_t;

typedef void (*eng_t1_flush_fn)(uint16_t tile_x, uint16_t tile_y,
                                 uint16_t w, uint16_t h,
                                 const eng_t1_tile_t *tile, void *ctx);

/* Transform every mesh vertex by `mvp` into pixel space (screen_w x
 * screen_h) + 16-bit quantized depth. out[] must hold mesh->vert_count
 * entries (caller-sized, e.g. a static ENG_MAX_VERTS array). */
void eng_t1_project(const eng_mesh_t *mesh, const eng_mat4_t *mvp,
                     uint16_t screen_w, uint16_t screen_h,
                     eng_t1_screen_vert_t *out);

/* Render the whole screen_w x screen_h frame, tile by tile. Reads
 * mesh->tris/edges and their baked flags (ENG_EDGE_BOUNDARY/CREASE/
 * SILHOUETTE); an edge with none of those set is a pure interior
 * diagonal and is skipped. flat_shade != 0 fills triangle interiors
 * from face_normal (paper/white background otherwise). */
void eng_t1_render_frame(const eng_mesh_t *mesh, const eng_t1_screen_vert_t *sv,
                          uint16_t screen_w, uint16_t screen_h,
                          const eng_mat4_t *normal_rot /* NULL if flat_shade==0 */,
                          int flat_shade, eng_t1_flush_fn flush, void *ctx);

#endif /* A3DR_ENG_TIER1_H */
