#!/usr/bin/env bash
# Regenerates everything in data/ and renders/ from scratch.
# Requires: a C99 compiler, Node.js + npm.
set -euo pipefail
cd "$(dirname "$0")"

echo "== 1. compile the dumper (real eng_hlr_compute, no mock data) =="
# This example lives inside the main a3drlib tree and builds straight
# against the real ../../include and ../../src -- no copy of the source
# is kept here, so there is exactly one place the library code can drift.
LIBROOT="$(cd ../.. && pwd)"
gcc -std=c99 -O2 -Wall \
  -I"$LIBROOT/include" \
  -DENG_TIER_3 \
  "$LIBROOT/src/eng_core.c" "$LIBROOT/src/eng_hlr.c" "$LIBROOT/src/eng_export_svg.c" \
  "$LIBROOT/tools/dump_three_views.c" \
  -lm -o /tmp/dump_three_views

echo "== 2. run it: writes data/{front,top,right}.json, data/views_data.js, and reference SVGs =="
mkdir -p data
/tmp/dump_three_views data

echo "== 3. copy the native SVGs into renders/svg/ (drop the _native suffix) =="
mkdir -p renders/svg renders/png
for v in front top right; do
  cp "data/${v}_native.svg" "renders/svg/${v}.svg"
  rm "data/${v}_native.svg" # the dumper writes these alongside the JSON for
                            # convenience; renders/svg/ is their documented home
done

echo "== 4. install node-canvas and render the PNGs through the SAME draw.js index.html uses =="
echo "   (this step needs network access to GitHub releases, or to nodejs.org for a"
echo "   source build -- it is NOT guaranteed to succeed in every sandboxed/offline"
echo "   environment. renders/png/ already ships pre-generated, verified PNGs, so"
echo "   this step is a convenience for regenerating them, not a requirement.)"
if npm install --no-fund --no-audit 2>&1 && node tools/render_pngs.js; then
  echo "PNGs regenerated."
else
  echo "node-canvas install/render failed in this environment -- this is a known,"
  echo "documented limitation (see README.md 'Known limitation'). The PNGs already"
  echo "in renders/png/ are untouched and were verified at build time; use those."
fi

echo "== done. open web/index.html in a browser, or inspect renders/{png,svg}/ =="
