# a3drlib — original architecture document

> This is the design document the project was built from (lightly
> reformatted from the original planning conversation). It predates the
> actual code, so where implementation diverged from the plan, trust
> `docs/PROGRESS.md` and the code itself over this file — this is kept
> as a record of intent, not as current documentation.

Unifying a Three.js-style 3D engine from an **Arduino Uno (ATmega328P, 2 KB SRAM)**
to **WebGPU/Mobile/Raspberry Pi 5**—while supporting **hidden-edge dotted rendering**
and **engineering-grade SVG/DXF/DWG drafting**—requires separating the system into
a shared **C99 Topology & Scene Core** feeding three fundamentally different output
pipelines: a **scan-band/tiled software rasterizer** (Tier 0–1), a **multi-pass GPU
rasterizer** via `sokol_gfx` (Tier 2–3), and an **analytical object-space Hidden Line
Removal (HLR) vector adapter** (Tier 1+ drafting).

Attempting to share one rasterizer or generate CAD drafts from pixel buffers will
break either the 2 KB RAM ceiling or engineering precision.

---

## 1. Architectural Study: `small3dlib` & `sokol_gfx`

### `small3dlib` — what to borrow vs. redesign

Dependency-free, single-header C99, pure integer fixed-point math, no `stdio`/heap,
compile-time configurable resolution and Z-buffer modes, inverted pixel-shader
callback. Gaps that prevented dropping it in as-is: 2 KB SRAM overflow at default
32-bit precision, no edge/adjacency table (triangle-soup only), no depth-tested
line pipeline for hidden-edge stippling, perspective-only (no orthographic).

### `sokol_gfx` — what to borrow vs. design around

Minimalist single-header C99 GPU abstraction (GLES3/Metal/WebGL2/WebGPU/D3D11),
immutable pipeline objects, external swapchain ownership, shader cross-compile via
`sokol-shdc`. Two realities that shape the edge pipeline: hardware line width is
clamped to 1px with no stippling (`glLineStipple` removed from core profiles) —
crisp dashed ISO line weights need instanced screen-space quad expansion with
fragment-shader SDF stroking; and coplanar edges z-fight with their own faces,
needing `depth_bias` + `depth_bias_slope_scale` so visible edges pass
`LESS_EQUAL` and occluded edges reliably trigger `GREATER`.

---

## 2. Unified System Architecture & Data Model

```
Three.js-Inspired Facade (C99 API / WASM JS / Py)
        |
Core Engine (Zero-Dep C99, Static Arenas)
  Math (Q8.8 / Q16.16 / f32 / f64) . Transform Graph . Frustum Culling
  Topology & Edge Extractor (Static Creases + Dynamic Silhouettes + BRep)
        |
  +-----------+-------------------+-------------------+
  |                               |                    |
Tier 0/1                     Tier 2/3            Tier 1+ Draft Adapter
Software Rasterizer          sokol_gfx GPU Core   Analytical HLR Engine
  Uno: 128x8 band + 8-bit Z    Pass1 shaded/Z       2D BVH occluders
  ESP32: 32x32 tiles + 16-bit  Pass2 hidden dashed  Exact edge splitting
  I2C/SPI/DMA HAL              Pass3 visible solid  SVG/DXF, DWG via bridge
```

Core data structures: flat, caller-allocated static pools indexed by handles
(`eng_idx_t`), no heap anywhere. `eng_real_t` is Q8.8 (Tier 0) / Q16.16 (Tier 1) /
float32 (Tier 2/3), selected entirely at compile time via the tier define.

Edge classification (shared across all tiers, baked once):
1. **Boundary** (`tri_b == ENG_NONE`) — always drawn.
2. **Crease** — `n_A . n_B < cos(crease_angle)`; parametric B-Rep edges can be
   injected directly (`ENG_EDGE_BREP_EXPLICIT`) so tessellation seams don't
   pollute drawings.
3. **Silhouette** (per frame, smooth edges only) — `frontFacing(tri_A) != frontFacing(tri_B)`.

---

## 3. Edge Toggle & Hidden Dotted Lines Across Hardware Tiers

| Tier | Hardware | Fill pass | Edge pass | RAM |
|---|---|---|---|---|
| 0 | Arduino Uno, 2KB SRAM | 128x8 band streamer, 8-bit Z-strip | per-row Z-tested solid/dashed Bresenham | ~650-900B |
| 1 | ESP32-C3, 400KB SRAM | 32x32 tiles, 16-bit Z | per-tile depth-biased Bresenham | ~16-48KB |
| 2/3 | RPi5/mobile/Web, GPU | depth pre-pass + bias | instanced SDF quads, GREATER then LEQUAL | GPU VRAM |

Key idea for Tier 0: an SSD1306-class OLED is paged (8 rows/page), so a full
frame never needs more than one page's worth of color + one scanline's worth
of Z, reused 8x per page — not a full 1KB+ framebuffer-sized Z-buffer.

Key idea for Tier 2/3: screen-space quad expansion with a dash phase that
varies continuously along the edge (not a raw pixel coordinate — see
`docs/PROGRESS.md` for why that distinction matters) gives resolution- and
zoom-invariant dashing without native line primitives.

---

## 4. Engineering-Grade Vector Draft Adapter (SVG/DXF/DWG)

Pixel Z-buffers cannot generate CAD-grade drawings. A separate analytical
object-space HLR adapter reads the same `Scene`/`Camera`/edge topology:

1. Project to 2D sheet space in real units (mm/in) + linear depth, double
   precision throughout, First/Third-angle view presets.
2. Discard back-facing triangles, build a 2D BVH over remaining occluders.
3. For each candidate edge, exact parametric (Cyrus-Beck style) clip against
   every occluder triangle's 2D footprint; depth-compare at the clipped
   interval's midpoint; union the occluded intervals; the complement is
   visible, the union is hidden.
4. Post-process: collinear coalescing, duplicate-edge dedup (keep VISIBLE
   over HIDDEN), optional arc/circle recovery, sheet/annotation layering.

Format strategy: SVG and DXF are native streaming C99 writers (zero deps).
DWG is explicitly **not** reimplemented in-core — it's a closed, versioned
Autodesk binary format — so the DWG path is an out-of-process adapter that
shells out to a real converter (GNU LibreDWG's `dxf2dwg`, or the ODA File
Converter), keeping any GPLv3 dependency a separate process from the
permissively-licensed core.

---

## 5. Phased Implementation Plan (as originally proposed)

1. Core math, scene graph, edge topology (crease/silhouette classifier,
   `bake_mesh.py` offline tool).
2. Tier 0 Arduino Uno band rasterizer + hidden dotted edges, gated on a real
   `avr-gcc -Os` build under 1200B SRAM / 12KB Flash.
3. Tier 1 ESP32-C3 tiled rasterizer, gated on real-device framerate at
   ~500 triangles.
4. Tier 2/3 `sokol_gfx` GPU backend + web/mobile bindings, gated on zero
   z-fighting across a 1:100-100:1 zoom sweep.
5. Analytical HLR engine + native SVG/DXF exporters, gated on exact
   dimensional accuracy and clean import into FreeCAD/LibreCAD/AutoCAD Web.
6. Pluggable DWG bridge + a cross-tier conformance suite proving one scene
   definition produces consistent classification across every tier.

See `docs/PROGRESS.md` for what was actually built against this plan, what
diverged, and what bugs turned up along the way.
