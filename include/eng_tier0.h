#ifndef A3DR_ENG_TIER0_H
#define A3DR_ENG_TIER0_H

#include <stdint.h>
#include "eng_config.h"
#include "eng_math.h"

/* ---------------------------------------------------------------------
 * Tier 0 runtime mesh format.
 *
 * This is NOT eng_mesh_t. eng_mesh_t (eng_core.h) is the authoring-time
 * / offline format: it carries triangle adjacency and runs
 * eng_mesh_build_topology() (floats, cosf, sqrt) to derive creases.
 * That classification is baked ONCE, offline (tools/bake_mesh.py or a
 * desktop build), never on the MCU. What ships to an ATmega328P is this
 * lean struct: raw verts, triangles (for the Z pre-pass only), and a
 * flat edge list that already carries its final ink/dash decision.
 * No adjacency, no flags beyond "draw me", no float, no heap.
 * ------------------------------------------------------------------- */

typedef struct { uint8_t i0, i1, i2; } eng_t0_tri_t;
typedef struct { uint8_t v0, v1; } eng_t0_edge_t; /* every listed edge is drawn */

typedef struct {
  const eng_vec3_t  *verts;      /* Q8.8, object space */
  uint8_t             vert_count;
  const eng_t0_tri_t *tris;      /* for Z pre-pass occlusion only */
  uint8_t             tri_count;
  const eng_t0_edge_t *edges;    /* final baked edge set (boundary+crease+silhouette) */
  uint8_t             edge_count;
} eng_t0_mesh_t;

/* The whole point of baking offline is that verts/tris/edges live in
 * FLASH, not SRAM. A plain `const` array on AVR still gets copied to
 * .data in SRAM at startup unless it's explicitly PROGMEM and read
 * back through pgm_read_*. These accessors are the only way
 * eng_sw_tier0.c touches mesh data, so every other tier (where const
 * already means flash/rodata, no copy) just falls through to a plain
 * array read with zero overhead. Declare baked tables with
 * ENG_T0_MESH_ATTR so they land in the right place on each tier. */
#if defined(__AVR__)
  #include <avr/pgmspace.h>
  #define ENG_T0_MESH_ATTR PROGMEM
  static inline eng_vec3_t eng_t0_read_vert(const eng_vec3_t *a, uint8_t i) {
    eng_vec3_t v;
    v.x = (eng_real_t)pgm_read_word(&a[i].x);
    v.y = (eng_real_t)pgm_read_word(&a[i].y);
    v.z = (eng_real_t)pgm_read_word(&a[i].z);
    return v;
  }
  static inline eng_t0_tri_t eng_t0_read_tri(const eng_t0_tri_t *a, uint8_t i) {
    eng_t0_tri_t t;
    t.i0 = pgm_read_byte(&a[i].i0);
    t.i1 = pgm_read_byte(&a[i].i1);
    t.i2 = pgm_read_byte(&a[i].i2);
    return t;
  }
  static inline eng_t0_edge_t eng_t0_read_edge(const eng_t0_edge_t *a, uint8_t i) {
    eng_t0_edge_t e;
    e.v0 = pgm_read_byte(&a[i].v0);
    e.v1 = pgm_read_byte(&a[i].v1);
    return e;
  }
#else
  #define ENG_T0_MESH_ATTR
  static inline eng_vec3_t eng_t0_read_vert(const eng_vec3_t *a, uint8_t i) { return a[i]; }
  static inline eng_t0_tri_t eng_t0_read_tri(const eng_t0_tri_t *a, uint8_t i) { return a[i]; }
  static inline eng_t0_edge_t eng_t0_read_edge(const eng_t0_edge_t *a, uint8_t i) { return a[i]; }
#endif

/* Display geometry: 128x64, 8 pages of 128x8 px (SSD1306 paging format). */
#define ENG_T0_WIDTH   128
#define ENG_T0_HEIGHT  64
#define ENG_T0_PAGES   (ENG_T0_HEIGHT / 8)

/* Z is quantized to a single byte: 0 = nearest, 255 = farthest/background. */
#define ENG_T0_Z_FAR   255

/* Screen-space vertex cache. 3 bytes/vertex -- sx,sy in pixels, sz quantized. */
typedef struct {
  uint8_t sx, sy, sz;
} eng_t0_screen_vert_t;

/* Flush one completed page (128 bytes, SSD1306 bit-per-row-in-byte format)
 * out over I2C/SPI. Implemented by the board-support file, not this lib. */
typedef void (*eng_t0_flush_fn)(uint8_t page_index, const uint8_t page[ENG_T0_WIDTH], void *ctx);

/* Project every vertex of `mesh` into `out` (caller-allocated, sized
 * ENG_MAX_VERTS) using an integer-only rotate-then-orthographic step:
 * no mat4, no tanf -- see eng_rotate_y_project() below. */
void eng_t0_rotate_y_project(const eng_t0_mesh_t *mesh, uint8_t angle_q8,
                              eng_t0_screen_vert_t *out);

/* Render one full frame: 8 pages, each built from a 128B framebuffer
 * row-byte array + a 128B single-scanline Z row (reused 8x per page,
 * never a full-page Z buffer) -- this is the entire extra SRAM cost
 * beyond the screen-vertex cache. Calls flush() once per completed page. */
void eng_t0_render_frame(const eng_t0_mesh_t *mesh,
                          const eng_t0_screen_vert_t *verts,
                          eng_t0_flush_fn flush, void *ctx);

#endif /* A3DR_ENG_TIER0_H */
