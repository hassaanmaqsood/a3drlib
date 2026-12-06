#ifndef A3DR_ENG_LUT_H
#define A3DR_ENG_LUT_H

#include <stdint.h>

/* Binary Angle Measurement: angle in [0,255] maps to [0,360) degrees.
 * Quarter-wave table (64 entries, 0..90 deg) in Q8.8, mirrored/negated
 * for the other three quadrants -- 64 bytes*2 of flash total, zero
 * runtime float/trig. This is the only angular math Tier 0/1 firmware
 * is allowed to use; eng_mat4_perspective's tanf() is a host/offline
 * call only (see eng_math.h), never linked into device firmware. */

#if defined(__AVR__)
  #include <avr/pgmspace.h>
  #define ENG_LUT_ATTR PROGMEM
  #define ENG_LUT_READ(arr, i) ((int16_t)pgm_read_word(&(arr)[i]))
#else
  #define ENG_LUT_ATTR
  #define ENG_LUT_READ(arr, i) ((arr)[i])
#endif

static const int16_t eng_sin_q88_quarter[64] ENG_LUT_ATTR = {
    0,   6,  13,  19,  25,  31,  38,  44,
   50,  56,  62,  68,  74,  80,  86,  92,
   98, 104, 109, 115, 121, 126, 132, 137,
  142, 147, 152, 157, 162, 167, 171, 176,
  180, 184, 188, 192, 196, 199, 202, 206,
  209, 211, 214, 216, 219, 221, 223, 224,
  226, 227, 229, 230, 231, 231, 232, 232,
  233, 233, 233, 233, 233, 233, 233, 233,
};

static inline int16_t eng_sin_q88(uint8_t a) {
  uint8_t quad = a >> 6;         /* 0..3 */
  uint8_t idx  = a & 0x3F;       /* 0..63 within quadrant */
  int16_t v;
  switch (quad) {
    case 0: v =  ENG_LUT_READ(eng_sin_q88_quarter, idx); break;
    case 1: v =  ENG_LUT_READ(eng_sin_q88_quarter, 63 - idx); break;
    case 2: v = -ENG_LUT_READ(eng_sin_q88_quarter, idx); break;
    default: v = -ENG_LUT_READ(eng_sin_q88_quarter, 63 - idx); break;
  }
  return v;
}

static inline int16_t eng_cos_q88(uint8_t a) {
  return eng_sin_q88((uint8_t)(a + 64));
}

#endif /* A3DR_ENG_LUT_H */
