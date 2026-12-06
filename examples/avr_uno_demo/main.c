#include <util/delay.h>
#include "eng_tier0.h"
#include "t0_cube_asset.h"

extern void ssd1306_init(void);
extern void ssd1306_flush_page(uint8_t page_index, const uint8_t page[128], void *ctx);

static eng_t0_screen_vert_t sv[8]; /* screen-space cache: 8 verts * 3B = 24B SRAM */

int main(void) {
  ssd1306_init();
  uint8_t angle = 0;
  for (;;) {
    eng_t0_rotate_y_project(&t0_cube, angle, sv);
    eng_t0_render_frame(&t0_cube, sv, ssd1306_flush_page, 0);
    angle = (uint8_t)(angle + 2);
    _delay_ms(30);
  }
}
