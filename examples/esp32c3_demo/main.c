#include "eng_tier1.h"
#include "cube_baked.h"

#define SCREEN_W 240
#define SCREEN_H 240

static eng_mesh_t mesh;                      /* ~42 KB: fine against 400 KB budget */
static eng_t1_screen_vert_t sv[ENG_MAX_VERTS];

/* stand-in for an SPI/DMA push to a real TFT -- counts tiles only,
 * since this is a freestanding codegen-footprint build, not a bootable
 * ESP-IDF image (no vendor SDK reachable from this network). */
static volatile uint32_t tiles_flushed;
static void flush_tile(uint16_t tx, uint16_t ty, uint16_t w, uint16_t h,
                        const eng_t1_tile_t *tile, void *ctx) {
  (void)tx; (void)ty; (void)w; (void)h; (void)tile; (void)ctx;
  tiles_flushed++;
}

void app_main(void) {
  cube_mesh_load(&mesh);

  eng_mat4_t rot = eng_mat4_identity();
  eng_mat4_t ortho = eng_mat4_ortho(-2, 2, -2, 2, -10, 10);
  eng_mat4_t mvp = eng_mat4_mul(&ortho, &rot);

  eng_t1_project(&mesh, &mvp, SCREEN_W, SCREEN_H, sv);
  eng_t1_render_frame(&mesh, sv, SCREEN_W, SCREEN_H, &rot, 1, flush_tile, 0);
}
