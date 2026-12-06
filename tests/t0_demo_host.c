#include "eng_tier0.h"
#include "t0_cube_asset.h"
#include <stdio.h>
#include <assert.h>

static char screen[ENG_T0_HEIGHT][ENG_T0_WIDTH + 1];

static void host_flush(uint8_t page_index, const uint8_t page[ENG_T0_WIDTH], void *ctx) {
  (void)ctx;
  for (int x = 0; x < ENG_T0_WIDTH; x++)
    for (int r = 0; r < 8; r++) {
      int y = page_index * 8 + r;
      screen[y][x] = (page[x] & (1 << r)) ? '#' : '.';
    }
}

static eng_t0_screen_vert_t sv[8];

static void render_angle(uint8_t angle, int print_it) {
  eng_t0_rotate_y_project(&t0_cube, angle, sv);
  for (int y = 0; y < ENG_T0_HEIGHT; y++) screen[y][ENG_T0_WIDTH] = 0;
  eng_t0_render_frame(&t0_cube, sv, host_flush, NULL);
  if (!print_it) return;
  /* print every other row/col so a 128x64 frame fits a terminal */
  for (int y = 0; y < ENG_T0_HEIGHT; y += 2) {
    for (int x = 0; x < ENG_T0_WIDTH; x += 2) putchar(screen[y][x]);
    putchar('\n');
  }
}

int main(void) {
  printf("=== angle 32 (45deg, corner-on: hidden back edges should dash) ===\n");
  render_angle(32, 1);

  /* sanity: some ink must exist at a non-trivial rotation */
  int ink = 0;
  for (int y = 0; y < ENG_T0_HEIGHT; y++)
    for (int x = 0; x < ENG_T0_WIDTH; x++)
      if (screen[y][x] == '#') ink++;
  printf("ink pixel count = %d\n", ink);
  assert(ink > 50);

  /* sweep a full rotation to make sure nothing crashes / goes out of bounds */
  for (int a = 0; a < 256; a += 4) render_angle((uint8_t)a, 0);

  printf("t0_demo_host: PASS\n");
  return 0;
}
