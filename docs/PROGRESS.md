# Progress log

Status against the six-phase plan in `docs/ARCHITECTURE.md`. Everything
marked done has a runnable test backing it — run `scripts/run_tests.sh`
(host-only) and `scripts/build_avr.sh` / `scripts/build_esp32c3.sh`
(cross-compiled, need extra toolchains) to reproduce all of it yourself.

## Phase 1 — core math, scene graph, edge topology — DONE
`include/eng_config.h`, `eng_math.h`, `eng_core.h` + `src/eng_core.c`.
One source tree, four tiers via `-DENG_TIER_{0,1,2,3}`, zero heap.
- `tests/test_topology.c`: cube -> 18 edges (12 real + 6 face-diagonal),
  0 boundary, 12 crease. Same test passes unmodified under every tier.
- `tests/test_math_parity.c`: Q16.16 vs float32 projection, <0.001 absolute
  error once you exclude a near-zero NDC value where relative error is a
  meaningless metric (one genuine footgun in how you evaluate "parity").
- **Bug found & fixed:** `eng_mat4_perspective` approximated `tan(fovy/2)`
  with `fovy/2` on fixed-point tiers instead of calling `tanf`. Camera
  setup is a one-time cost, not per-vertex, so it now always uses libm
  regardless of tier.

## Phase 2 — Tier 0 Arduino Uno band rasterizer — DONE
`include/eng_tier0.h`, `eng_lut.h` + `src/eng_sw_tier0.c`,
`src/board/ssd1306_i2c_avr.c`, `examples/avr_uno_demo/`.
Real `avr-gcc -Os -mmcu=atmega328p` build, measured with `avr-size`:
**2944 B Flash (9%), 418 B SRAM (20%)** against a 12000B/1200B gate.
- **Bug found & fixed:** dashing was keyed on raw pixel `x`. A near-vertical
  edge has constant `x` per row, so the dash phase never toggled and the
  whole hidden edge just vanished instead of dashing. Fixed by keying on
  `(x+y)`, which varies along any edge orientation — the same fix had to
  be reapplied in Tier 1's 2D case later.
- **Bug found & fixed:** the SSD1306 init command table was `const` but not
  `PROGMEM`; AVR copies plain `const` to SRAM at boot regardless of the
  keyword. Moved it to real flash with `pgm_read_byte`.

## Phase 3 — Tier 1 ESP32-C3 tiled rasterizer — DONE
`include/eng_tier1.h` + `src/eng_sw_tier1.c`, `examples/esp32c3_demo/`.
No real ESP-IDF toolchain was reachable (dl.espressif.com not resolvable
from this network); cross-compiled instead with generic
`riscv64-linux-gnu-gcc -march=rv32imc -mabi=ilp32` (ESP32-C3's actual core
ISA) — real codegen, real dead-code-stripped link, but **not** an
ESP-IDF-certified number. Default pool sizes: **61452 B SRAM**; tuned to
the demo's actual mesh size (`-DENG_MAX_VERTS=256` etc.): **18444 B**.
- **Bug found & fixed:** `face_normal[]` is object-space, baked once at
  topology-build time. Flat shading dotted it against the light with no
  rotation applied, so every face's brightness stayed frozen as the mesh
  turned. Fixed by passing a rotation matrix into the shading function.
- **Bug found & fixed:** an unlit face clamped to pure `0x0000`, identical
  to the ink color used for edges, so a test counting "ink vs shaded"
  pixels couldn't tell a dark face from a drawn edge. Fixed with a small
  ambient floor so unlit is dim gray, never pure black.

## Phase 4 — Tier 2/3 `sokol_gfx`-equivalent GPU backend — DONE (browser)
`examples/gpu_demo/cube_hlr.html` — real WebGL2, not sokol_gfx itself (no
native GPU in this environment), but the same 3-pass contract: depth-biased
fill, `GREATER`-tested dashed hidden quads, `LEQUAL`-tested solid visible
quads, screen-space quad expansion for resolution-independent dashing.
**Not independently screenshot-verified** — the artifact-emulator's
required tool wasn't available and this container has no GPU for a
headless browser check. Shader/pipeline logic was checked line-by-line
against the architecture doc instead. Open it yourself and drag/zoom; if
something's visibly wrong, that's the next bug to find.

## Phase 5 — analytical HLR + SVG/DXF export — DONE
`include/eng_hlr.h`/`eng_export.h` + `src/eng_hlr.c`,
`src/eng_export_svg.c`, `src/eng_export_dxf.c`.
- `tests/test_hlr.c`: isometric view of a convex cube has a closed-form
  answer (9 visible / 3 hidden edges, each a *whole* edge never a
  fragment) — exact match.
- `tests/test_export.c`: output DXF parsed by `ezdxf` (an independent real
  DXF library, not our own code): correct entity count, layer split,
  `$INSUNITS`, linetype table. SVG checked for well-formed XML with
  `xml.dom.minidom`.
- **Bug found & fixed (pre-existing since Phase 1!):** the test cube's
  triangle winding produced inward-pointing normals. Invisible to every
  earlier phase (boundary/crease classification is winding-blind; Tier 1's
  shading just looked inverted, not broken) but fatal for back-face
  culling, which this phase actually depends on. Found by dumping
  `dot(face_normal, view_dir)` by hand and comparing to geometric
  expectation. Fixed the winding in every file that builds this cube.
- **Test bug found & fixed:** the first version of the isometric-view
  assertion assumed 2D projected length equals 3D edge length — wrong for
  any oblique/isometric projection, which foreshortens by `sqrt(2/3)` per
  axis-aligned edge under a true isometric view. Fixed the expected value,
  not the code (the code was right, the test's assumption wasn't).
- **Bug found & fixed (see Phase 6 and `examples/three_view_canvas_test/REPORT.md`
  for the full story):** edges running exactly parallel to the view axis
  (never exercised by the isometric test, only by a principal-axis view)
  projected to zero-length points and were emitted as degenerate "hidden"
  segments instead of being recognized as having no on-screen extent at all.
- Known, stated gap: collinear-edge coalescing across separately-tessellated
  but geometrically collinear edges (irrelevant for a cube, needed for e.g.
  a tessellated cylinder) is not implemented.

## Phase 6 — DWG bridge + cross-tier conformance — DONE
`src/eng_export_dwg_bridge.c`, `tests/test_conformance.c`.
- **DWG bridge is real**, not a stub: cloned GNU LibreDWG from GitHub,
  built `dxf2dwg`/`dwg2dxf` from source (CMake, `-DDISABLE_WERROR=ON` to
  get past a strict-GCC-13 warning the upstream CI doesn't hit, plus the
  `jsmn` submodule), wired through `eng_export_dwg_bridge.c`'s fork/exec
  (not a shell one-liner) so the GPLv3 converter stays a separate process
  from this permissively-licensed core. Full round trip DXF -> DWG -> DXF
  checked with `ezdxf`: the 9-visible/3-hidden split survives intact.
  **The built `dxf2dwg`/`dwg2dxf` binaries are not included in this repo**
  (GPLv3, and binaries don't belong in a source tree) — build them
  yourself from https://github.com/LibreDWG/libredwg and pass the path via
  `ENG_DXF2DWG=/path/to/dxf2dwg` to `scripts/run_tests.sh`'s underlying
  test binary to exercise this path.
- **Conformance check A:** Tier 0's hand-baked edge table
  (`tests/t0_cube_asset.h`) checked against a fresh run of the real
  `eng_mesh_build_topology()` — guards the offline-bake workflow against
  silent drift.
- **Conformance check B:** the same orthonormal view basis fed identically
  into Tier 1's rasterizer and Phase 5's analytical HLR. Two independently
  coded pipelines agree on all 12 edges.
  - **Test bug found & fixed:** the first version of this check sampled a
    handful of coarse points along each edge and took "is there ink
    anywhere nearby" as the signal — which silently checks the *wrong*
    edge whenever two edges cross the same screen row. 5/12 edges
    "disagreed" as a result. Bisected on `DEPTH_BIAS` first (no effect,
    ruled out the depth-precision theory) before finding the real cause
    and fixing the sampling to walk each edge at the renderer's own
    per-row granularity, checking that edge's own expected column.

## Extra: three-view canvas test (`examples/three_view_canvas_test/`)
Explicitly requested follow-up testing: FRONT/TOP/RIGHT (third-angle
principal views) through an HTML5 Canvas 2D pipeline, PNG + SVG output.
This is what actually found the Phase 5 zero-length-edge bug above — every
earlier HLR test used an isometric view, and a principal-axis view is the
one case where an edge can run exactly parallel to the view direction.
Full writeup and numbers in that directory's own `REPORT.md`. Also
documents a real, reproducible environment limitation: `node-canvas`
(used for headless PNG generation) needs either a GitHub-hosted prebuilt
binary or a source build against `nodejs.org` headers, and neither
resolved reliably from a clean `node_modules/` in this sandbox.

## Open gaps (stated, not hidden)
- Collinear-edge coalescing (Phase 5) and multi-view sheet composition
  (First/Third-angle layout, Section 4 of the architecture doc) are not
  implemented.
- Gouraud shading (Tier 1) was explicitly deferred in favor of flat
  shading; no per-vertex color data exists in the pipeline yet.
- Phase 4's GPU demo has not been screenshot-verified by an automated
  tool in this environment — only by line-by-line shader/logic review.
- Tier 1's footprint numbers are from a generic RV32IMC cross-compiler,
  not the real ESP-IDF toolchain.
- No curved/concave test geometry yet (only a cube) — silhouette
  classification is implemented and unit-tested in isolation, but every
  end-to-end test so far happens to produce zero silhouette edges, because
  a cube's non-crease edges are all face-diagonals (coplanar, never a
  silhouette regardless of view angle). A cylinder or sphere would be the
  natural next mesh to add, specifically to exercise that code path
  end-to-end for the first time.
