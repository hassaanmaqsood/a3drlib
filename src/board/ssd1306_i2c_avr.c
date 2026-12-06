/* Minimal SSD1306 driver, ATmega328P TWI (I2C) peripheral, register-level.
 * No Arduino core, no Wire library -- consistent with the zero-dependency
 * C99 core. Only what eng_t0_flush_fn needs: push one page (128 bytes)
 * to the display's GDDRAM at a given page address. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/twi.h>
#include <stdint.h>

#define SSD1306_ADDR 0x3C
#define F_CPU_HZ     16000000UL
#define TWI_FREQ_HZ  400000UL

static void twi_init(void) {
  TWSR = 0;
  TWBR = (uint8_t)((F_CPU_HZ / TWI_FREQ_HZ - 16) / 2);
  TWCR = (1 << TWEN);
}

static void twi_start(void) {
  TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
  while (!(TWCR & (1 << TWINT))) {}
}

static void twi_write(uint8_t b) {
  TWDR = b;
  TWCR = (1 << TWINT) | (1 << TWEN);
  while (!(TWCR & (1 << TWINT))) {}
}

static void twi_stop(void) {
  TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
}

static void ssd1306_cmd(uint8_t c) {
  twi_start();
  twi_write((SSD1306_ADDR << 1) | TW_WRITE);
  twi_write(0x00); /* control byte: Co=0, D/C=0 (command stream) */
  twi_write(c);
  twi_stop();
}

void ssd1306_init(void) {
  twi_init();
  static const uint8_t init_cmds[] PROGMEM = {
    0xAE,       /* display off */
    0x20, 0x00, /* horizontal addressing mode */
    0x40,       /* start line 0 */
    0xA1, 0xC8, /* segment remap + COM scan direction */
    0xA8, 0x3F, /* mux ratio 64 */
    0xD3, 0x00, /* no display offset */
    0xDA, 0x12, /* COM pins config */
    0x81, 0x7F, /* contrast */
    0xD5, 0x80, /* clock divide */
    0xD9, 0xF1, /* precharge */
    0xDB, 0x40, /* vcomh deselect */
    0x8D, 0x14, /* charge pump enable */
    0xA4,       /* resume to RAM content */
    0xA6,       /* normal (not inverted) */
    0xAF,       /* display on */
  };
  for (uint8_t i = 0; i < sizeof(init_cmds); i++) ssd1306_cmd(pgm_read_byte(&init_cmds[i]));
}

/* eng_t0_flush_fn: called once per page by eng_t0_render_frame(). */
void ssd1306_flush_page(uint8_t page_index, const uint8_t page[128], void *ctx) {
  (void)ctx;
  ssd1306_cmd((uint8_t)(0xB0 + page_index)); /* set page start address */
  ssd1306_cmd(0x00); /* lower column = 0 */
  ssd1306_cmd(0x10); /* higher column = 0 */

  twi_start();
  twi_write((SSD1306_ADDR << 1) | TW_WRITE);
  twi_write(0x40); /* control byte: Co=0, D/C=1 (data stream) */
  for (uint8_t i = 0; i < 128; i++) twi_write(page[i]);
  twi_stop();
}
