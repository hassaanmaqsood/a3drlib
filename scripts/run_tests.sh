#!/usr/bin/env bash
# Builds and runs every host-side test in this repo. No AVR/RISC-V
# toolchain required for this script -- see scripts/build_avr.sh and
# scripts/build_esp32c3.sh for the cross-compiled, hardware-footprint
# checks (Phases 2 and 3).
set -euo pipefail
cd "$(dirname "$0")/.."   # repo root
ROOT="$(pwd)"
BIN=/tmp/a3drlib_test_bin
mkdir -p "$BIN"

pass=0
run() {
  local name="$1"; shift
  echo "== $name =="
  "$BIN/$name"
  echo "-- $name: OK --"
  echo
  pass=$((pass+1))
}

echo "###### Phase 1: core math + topology ######"
gcc -std=c99 -O2 -Wall -Iinclude -DENG_TIER_3 src/eng_core.c tests/test_topology.c -lm -o "$BIN/test_topology"
run test_topology

gcc -std=c99 -O2 -Iinclude -DENG_TIER_1 tests/test_math_parity.c -lm -o "$BIN/test_math_parity_t1"
gcc -std=c99 -O2 -Iinclude -DENG_TIER_3 tests/test_math_parity.c -lm -o "$BIN/test_math_parity_t3"
echo "== test_math_parity (Q16.16 vs float32) =="
"$BIN/test_math_parity_t1" > /tmp/parity_q16.txt
"$BIN/test_math_parity_t3" > /tmp/parity_f32.txt
python3 - <<'EOF'
f=[l.split()[2:] for l in open('/tmp/parity_f32.txt')]
q=[l.split()[2:] for l in open('/tmp/parity_q16.txt')]
maxrel=0
for a,b in zip(f,q):
    for x,y in zip(a,b):
        x,y=float(x),float(y)
        absd=abs(x-y)
        if absd < 1e-3: continue
        rel=absd/abs(x)*100
        maxrel=max(maxrel,rel)
assert maxrel < 0.5, f"parity gate failed: {maxrel}% relative error"
print(f"max relative error (ignoring sub-1e-3 absolute diffs): {maxrel:.4f}%  -- PASS")
EOF
echo "-- test_math_parity: OK --"
echo
pass=$((pass+1))

echo "###### Phase 2: Tier 0 band rasterizer (host sanity render) ######"
gcc -std=c99 -O2 -Wall -Iinclude -Itests -DENG_TIER_0 src/eng_sw_tier0.c tests/t0_demo_host.c -o "$BIN/t0_demo_host"
run t0_demo_host

echo "###### Phase 3: Tier 1 tiled rasterizer ######"
gcc -std=c99 -O2 -Wall -Iinclude -DENG_TIER_1 src/eng_core.c src/eng_sw_tier1.c tests/test_tier1.c -lm -o "$BIN/test_tier1"
run test_tier1

echo "###### Phase 5: analytical HLR ######"
gcc -std=c99 -O2 -Wall -Iinclude -DENG_TIER_3 src/eng_core.c src/eng_hlr.c tests/test_hlr.c -lm -o "$BIN/test_hlr"
run test_hlr

echo "###### Phase 5: SVG/DXF export (+ DWG bridge if ENG_DXF2DWG is set) ######"
gcc -std=c99 -O2 -Wall -Iinclude -DENG_TIER_3 src/eng_core.c src/eng_hlr.c src/eng_export_svg.c src/eng_export_dxf.c src/eng_export_dwg_bridge.c tests/test_export.c -lm -o "$BIN/test_export"
run test_export

echo "###### Phase 6: cross-tier conformance (Tier 0 bake vs. real topology, Tier 1 raster vs. HLR) ######"
gcc -std=c99 -O2 -Wall -Iinclude -Itests -DENG_TIER_1 src/eng_core.c src/eng_sw_tier1.c src/eng_hlr.c tests/test_conformance.c -lm -o "$BIN/test_conformance"
run test_conformance

echo "###################################"
echo "ALL $pass TEST SUITES PASSED"
echo "###################################"
