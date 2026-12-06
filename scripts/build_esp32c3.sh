#!/usr/bin/env bash
# Cross-compiles examples/esp32c3_demo for rv32imc/ilp32 (ESP32-C3's
# core ISA) and reports .text/.bss sizes. NOTE: this uses a generic
# riscv64-linux-gnu-gcc targeting -march=rv32imc, NOT the real ESP-IDF
# toolchain or linker script (dl.espressif.com is often unreachable in
# sandboxed CI). Real RV32IMC codegen and a real dead-stripped link, so
# the numbers are a solid proxy -- but not an ESP-IDF-certified figure.
# Debian/Ubuntu: apt-get install gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu
set -euo pipefail
cd "$(dirname "$0")/.."

if ! command -v riscv64-linux-gnu-gcc >/dev/null; then
  echo "riscv64-linux-gnu-gcc not found. On Debian/Ubuntu:"
  echo "  apt-get install gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu"
  exit 1
fi

CC=riscv64-linux-gnu-gcc
FLAGS="-std=c99 -Os -march=rv32imc -mabi=ilp32 -ffreestanding -nostdlib -static \
  -ffunction-sections -fdata-sections -Iinclude -DENG_TIER_1 -DENG_FREESTANDING"

cd examples/esp32c3_demo
$CC $FLAGS -I../../include -c ../../src/eng_core.c -o /tmp/eng_core.o
$CC $FLAGS -I../../include -c ../../src/eng_sw_tier1.c -o /tmp/eng_sw_tier1.o
$CC $FLAGS -I../../include -c main.c -o /tmp/main.o
$CC $FLAGS -I../../include -c crt0.c -o /tmp/crt0.o
$CC $FLAGS -Wl,--gc-sections -Wl,-e,_start \
  -o /tmp/a3drlib_esp32c3_firmware.elf /tmp/crt0.o /tmp/main.o /tmp/eng_sw_tier1.o /tmp/eng_core.o

echo
riscv64-linux-gnu-size -A /tmp/a3drlib_esp32c3_firmware.elf
echo "Default pools (ENG_MAX_VERTS/TRIS/EDGES in include/eng_config.h) give ~60KB"
echo "SRAM against ESP32-C3's ~400KB budget. Tune those down for your actual"
echo "mesh's size -- e.g. -DENG_MAX_VERTS=256 -DENG_MAX_TRIS=256 -DENG_MAX_EDGES=512"
echo "brings it to ~18KB. Add those defines to the FLAGS line above to try it."
