# a3drlib — three-view HLR canvas test

Tests `eng_hlr_compute()` (the analytical hidden-line-removal engine, Phase 5
of a3drlib) through an HTML5 Canvas 2D pipeline, for the three third-angle
principal views — **FRONT, TOP, RIGHT** — of the project's test cube.
Results are produced as both **PNG** (rasterized by Canvas 2D) and **SVG**
(a3drlib's own native writer), from the exact same segment data.

## What's actually being tested

One C program (`../../tools/dump_three_views.c`) calls the real library —
`eng_mesh_build_topology()` then `eng_hlr_compute()` — for all three views
and writes the result as data. Everything downstream reads that data; nothing
downstream recomputes geometry:

```
eng_hlr_compute()  (real library code)
        |
        v
data/views_data.js  <-- single source of truth
        |
        +---> web/index.html + web/js/draw.js  --> what you see in a browser
        |
        +---> tools/render_pngs.js (same draw.js, via node-canvas, headless)
        |              |
        |              v
        |         renders/png/{front,top,right}.png
        |
        +---> ../../src/eng_export_svg.c  --> renders/svg/{front,top,right}.svg
```

`web/js/draw.js` is used **unmodified** by both the browser page and the
headless Node renderer — the PNG in `renders/png/front.png` is provably the
output of the same drawing code `web/index.html` would show you, not a
separate reimplementation.

## Directory structure

```
README.md             this file
REPORT.md             results and what was found while building this
build.sh              regenerates everything from scratch (see below)
package.json           node-canvas dependency, for tools/render_pngs.js
render_report.json     machine-readable summary (segment counts, PNG sizes)

(this example builds directly against the real ../../include and ../../src/
of the main a3drlib tree -- see build.sh. The one new file this test added
to the library is ../../tools/dump_three_views.c.)

data/                   generated data (the single source of truth)
  front.json, top.json, right.json    raw segment data, human-readable
  views_data.js                       same data, loadable by a browser (no CORS/fetch needed)

web/                    the actual "HTML5 canvas" test page
  index.html             open this directly in a browser (file://, no server needed)
  js/draw.js              shared Canvas 2D drawing module (browser AND Node use this)

tools/
  render_pngs.js          headless PNG generator (Node + node-canvas), uses web/js/draw.js

renders/                the results
  png/front.png, top.png, right.png
  svg/front.svg, top.svg, right.svg
```

## How to reproduce

```
bash build.sh
```

This compiles `dump_three_views`, runs it to populate `data/`, copies the
native SVGs into `renders/svg/`, then installs `node-canvas` and runs
`tools/render_pngs.js` to populate `renders/png/`.

**Known limitation:** the last step needs network access to GitHub releases
(for node-canvas's prebuilt binary) or to nodejs.org (to source-build against
Node's headers). In the sandboxed environment this was built in, that step
failed reproducibly from a clean `node_modules/` — see REPORT.md. It is not
required to see the results: `renders/png/` already ships the real,
already-generated PNGs, and `web/index.html` needs nothing but a browser.

## Just want to look at it

- Open `web/index.html` in any browser — no server, no build step.
- Or open `renders/png/front.png` / `renders/svg/front.svg` directly.
