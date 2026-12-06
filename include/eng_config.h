#ifndef A3DR_ENG_CONFIG_H
#define A3DR_ENG_CONFIG_H

/* ---------------------------------------------------------------------
 * a3drlib tier selection
 *
 * One of these must be defined at compile time (-DENG_TIER_0 etc).
 * The tier is the single switch that decides: numeric type, index width,
 * whether a Z-buffer exists, and which backend file gets compiled.
 * Everything downstream (math, core, backends) reads this file only —
 * never hardcodes a tier assumption of its own.
 *
 *   TIER_0  Arduino Uno class    : 2 KB SRAM,  8/16-bit MCU, no FPU
 *   TIER_1  ESP32-C3 class       : 100s KB SRAM, 32-bit, no FPU
 *   TIER_2  RPi5 / mobile GPU    : sokol_gfx, float32
 *   TIER_3  Desktop / WebGPU     : sokol_gfx, float32, double in HLR
 * ------------------------------------------------------------------- */
#if !defined(ENG_TIER_0) && !defined(ENG_TIER_1) && !defined(ENG_TIER_2) && !defined(ENG_TIER_3)
  #define ENG_TIER_3   /* default: desktop/dev build */
#endif

#include <stdint.h>

#define ENG_NONE 0xFFFFu

/* Fixed-point fractional bits per tier (ignored for float tiers) */
#if defined(ENG_TIER_0)
  #define ENG_FRAC_BITS 8     /* Q8.8  */
#elif defined(ENG_TIER_1)
  #define ENG_FRAC_BITS 16    /* Q16.16 */
#endif

/* Hard memory ceilings — used only by tests/assertions, not by logic */
#if defined(ENG_TIER_0)
  #define ENG_MAX_SRAM_BYTES   1200u
  #define ENG_MAX_FLASH_BYTES  12000u
#elif defined(ENG_TIER_1)
  #define ENG_MAX_SRAM_BYTES   49152u
#endif

/* Static pool capacities — compile-time, no heap anywhere in the core */
#ifndef ENG_MAX_VERTS
  #if defined(ENG_TIER_0)
    #define ENG_MAX_VERTS 64
  #elif defined(ENG_TIER_1)
    #define ENG_MAX_VERTS 1024
  #else
    #define ENG_MAX_VERTS 65536
  #endif
#endif

#ifndef ENG_MAX_TRIS
  #if defined(ENG_TIER_0)
    #define ENG_MAX_TRIS 48
  #elif defined(ENG_TIER_1)
    #define ENG_MAX_TRIS 1024
  #else
    #define ENG_MAX_TRIS 131072
  #endif
#endif

#ifndef ENG_MAX_EDGES
  #define ENG_MAX_EDGES (ENG_MAX_TRIS * 2) /* Euler estimate, closed manifold */
#endif

#endif /* A3DR_ENG_CONFIG_H */
