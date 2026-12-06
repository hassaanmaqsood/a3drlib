# Results

## Setup

Mesh: the project's standard test cube, 8 verts / 12 tris / 18 edges, 12 of
which bake as real (crease) edges — see a3drlib Phase 1. Views: the three
third-angle principal views, `ENG_VIEW_FRONT` / `ENG_VIEW_TOP` /
`ENG_VIEW_RIGHT` (view directions along +Z / +Y / +X).

## Numbers

| view  | segments | visible | hidden | PNG size | PNG MD5 (pixels)                  |
|-------|----------|---------|--------|----------|------------------------------------|
| FRONT | 4        | 4       | 0      | 3130 B   | `b7115b6c33a324fed4a9b79405a475a9` |
| TOP   | 4        | 4       | 0      | 3130 B   | `b7115b6c33a324fed4a9b79405a475a9` |
| RIGHT | 4        | 4       | 0      | 3130 B   | `b7115b6c33a324fed4a9b79405a475a9` |

**All three PNGs are pixel-identical.** That's expected, not a bug: the test
cube is symmetric under permutation of its axes, so its three principal
orthographic views are congruent squares. If they'd come out different
shapes, that would have been the bug.

Each view: exactly 4 visible edges (the square outline), 0 hidden. That's
the geometrically correct answer — in a true orthographic view straight down
a principal axis of an axis-aligned cube, the far face's 4 edges sit exactly
behind the near face's 4 edges with zero offset, and a4 edges running along
the view axis have no on-screen extent. Both of those facts turned into a
real bug, below.

Native SVG (`renders/svg/front.svg`) and the canvas-rendered PNG were
produced from the same `data/views_data.js`, independently (two different
rendering code paths — one goes through a3drlib's own streaming XML writer,
the other through Canvas 2D), and agree: 4 lines, same endpoints (within
floating-point output formatting), zero lines in the hidden group.

## A real bug, found by this test

Every earlier a3drlib test (Phases 1–6) used an isometric-style view
direction for its hidden-line checks, because that was the case with a
clean, exact, hand-computable answer (9 visible / 3 hidden edges, Phase 5).
Nobody had tried a **principal-axis** orthographic view before — exactly
what "third-angle projection" means, and exactly what this task asked for.

First run of `dump_three_views` against FRONT/TOP/RIGHT:

```
FRONT: n=8 visible=4 hidden=4 degenerate(len~0)=4 minlen=0.000000 maxlen=2.000000
  seg 4: (-1.000,-1.000)-(-1.000,-1.000) len=0.0000 visible=0
  seg 5: (-1.000,1.000)-(-1.000,1.000)   len=0.0000 visible=0
  ...
```

Four of the twelve candidate edges — the ones running exactly parallel to
the view direction (depth-axis edges) — projected to a single point (zero
length) instead of a line, and the HLR engine was happily emitting them as
degenerate zero-length "hidden" segments. Harmless to look at (a zero-length
line draws nothing), but semantically wrong, and the kind of thing that can
confuse a downstream DXF consumer (a zero-length `LINE` entity is something
most CAD software warns about).

**Root cause:** `eng_hlr_compute()` never checked whether a candidate edge
had any on-screen extent at all before running it through clipping. An edge
collinear with the view axis isn't "a very short occluded line" — it isn't
a drawable 2D line in the first place.

**Fix** (`../../src/eng_hlr.c`): reject a candidate edge immediately after
projecting it, if its two endpoints coincide in 2D, before any clipping or
interval logic runs.

After the fix, the same three views: 4 segments each, all visible, zero
degenerate. Reran a3drlib's full existing test suite (Phase 5's isometric
test, the DXF/DWG export test, the Tier 1/HLR cross-tier conformance test)
— all still pass; the fix only removes segments that should never have
existed, and only affects edges exactly parallel to the view axis, which the
isometric test case never has.

## Known limitation

`tools/render_pngs.js` needs `node-canvas`, which needs either a prebuilt
binary (from GitHub releases, matched to the exact Node ABI/platform) or a
source build against Node's own headers (`nodejs.org`). In a clean
environment, `npm install canvas` failed here both ways — once with a 404 on
the specific prebuilt-binary URL for this Node version, once (retried) with
a `node-gyp` header-download failure. This is a real, reproducible
environment dependency, not a flake — documented here rather than hidden.
It does not affect the shipped results: `renders/png/` already contains the
real output from a successful run, and `web/index.html` renders the same
data with nothing but a browser, no Node or native deps involved at all.
