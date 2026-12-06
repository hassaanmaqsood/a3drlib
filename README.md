# a3drlib

A single C99 3D engine core — scene graph, topology/edge classification,
fixed/float math — feeding three independent output pipelines from one
shared mesh representation:

- **Tier 0/1 software rasterizers**, down to an Arduino Uno (2 KB SRAM)
  and up through an ESP32-C3-class MCU, with real-time depth-tested
  hidden-dotted-line rendering.
- **Tier 2/3 GPU pipeline** (sokol_gfx-equivalent 3-pass hidden-line
  rendering: depth-biased fill, dashed hidden edges, solid visible edges),
  demonstrated in WebGL2.
- **An analytical, object-space hidden-line-removal engine** that exports
  real engineering drawings — SVG, DXF, and (via an out-of-process bridge
  to GNU LibreDWG) DWG.

No heap anywhere in the core. No tier-specific forks of the topology
logic — the same edge classification (`eng_mesh_build_topology()`) runs
under every tier, verified against itself by a cross-tier conformance test
(see `docs/PROGRESS.md`).

See `docs/ARCHITECTURE.md` for the original design document this was built
from, and `docs/PROGRESS.md` for an honest, bug-by-bug account of what's
actually been built, tested, and found broken along the way. This project
was built test-first and bug-first throughout — nearly every phase found
and fixed at least one real bug by actually running the code, not just
reading it. That log is worth reading before you extend anything here.

## Layout

```
include/      public headers, one per subsystem (eng_config, eng_math,
              eng_core, eng_lut, eng_tier0, eng_tier1, eng_hlr, eng_export)
src/          implementation; src/board/ has the one hardware-specific
              driver (SSD1306 over I2C, register-level, no vendor libs)
tests/        host-buildable test suite (scripts/run_tests.sh builds +
              runs all of it with plain gcc, no cross-toolchain needed)
tools/        dump_three_views.c -- the CLI tool behind the canvas test
examples/     avr_uno_demo (real ATmega328P firmware), esp32c3_demo
              (RV32IMC cross-compile), gpu_demo (WebGL2 page),
              three_view_canvas_test (HTML5 Canvas + PNG/SVG test, with
              its own README/REPORT)
scripts/      run_tests.sh (host), build_avr.sh, build_esp32c3.sh
docs/         ARCHITECTURE.md (original design doc), PROGRESS.md (what's
              actually done, what bugs were found, what's still open)
```

## Building & testing

Host-side tests need only a C99 compiler (`gcc`/`clang`) and Python 3:

```sh
bash scripts/run_tests.sh
```

Real hardware/cross-compile checks (optional, need extra toolchains):

```sh
# apt-get install gcc-avr avr-libc binutils-avr
bash scripts/build_avr.sh

# apt-get install gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu
bash scripts/build_esp32c3.sh
```

The GPU demo (`examples/gpu_demo/cube_hlr.html`) and the canvas test
(`examples/three_view_canvas_test/web/index.html`) are self-contained —
just open them in a browser.

## Tier picker

Every file in `src/` is compiled once per tier via a `-DENG_TIER_{0,1,2,3}`
define (see `include/eng_config.h`), which selects `eng_real_t` as
Q8.8 / Q16.16 / float32 and sizes the static pools accordingly. There is
no runtime tier switch — a build targets exactly one tier.

| Define | Target | `eng_real_t` | Notes |
|---|---|---|---|
| `ENG_TIER_0` | AVR / Arduino Uno class | `int16_t` Q8.8 | band rasterizer, PROGMEM-resident meshes |
| `ENG_TIER_1` | ESP32-C3 class | `int32_t` Q16.16 | tiled rasterizer, runs the float topology bake on-device |
| `ENG_TIER_2`/`ENG_TIER_3` | GPU / desktop | `float` | GPU pipeline; HLR/export always use `double` internally regardless of tier |

## License

MIT — see `LICENSE`. The optional DWG bridge (`src/eng_export_dwg_bridge.c`)
shells out to a separate `dxf2dwg`-compatible binary at runtime; it does
not link or vendor GNU LibreDWG (GPLv3) into this repo. Build LibreDWG
yourself from https://github.com/LibreDWG/libredwg if you want that path.
