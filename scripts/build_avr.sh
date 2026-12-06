#!/usr/bin/env bash
# Builds examples/avr_uno_demo for a real ATmega328P and reports the
# actual Flash/SRAM footprint (Phase 2's verification gate: <12KB
# Flash, <1200B SRAM static+stack). Requires gcc-avr + avr-libc
# (Ubuntu/Debian: apt-get install gcc-avr avr-libc binutils-avr).
set -euo pipefail
cd "$(dirname "$0")/.."

if ! command -v avr-gcc >/dev/null; then
  echo "avr-gcc not found. On Debian/Ubuntu: apt-get install gcc-avr avr-libc binutils-avr"
  exit 1
fi

cd examples/avr_uno_demo
avr-gcc -std=c99 -Os -mmcu=atmega328p -DF_CPU=16000000UL \
  -I../../include -I. -DENG_TIER_0 \
  -ffunction-sections -fdata-sections -Wl,--gc-sections \
  ../../src/eng_sw_tier0.c ../../src/board/ssd1306_i2c_avr.c main.c \
  -o /tmp/a3drlib_avr_firmware.elf

echo
avr-size -C --mcu=atmega328p /tmp/a3drlib_avr_firmware.elf
echo "Gate: Flash < 12000 B, SRAM (Data) < 1200 B -- check the numbers above."
