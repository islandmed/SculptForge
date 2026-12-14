#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The store builds' screens: T0's own job (tools/ci/t0.sh --store, .github/workflows/t0.yml), run when store code, its flows or
# the option change. The desktop test build has no store, so this builds one that has (its stand-in store) with
# SCULPTFORGE_STORE_OWN off, as released, and runs the store flows; then with it on (only the store glue compiles again) and
# runs them again. The compile-time gate stays off: a flow that wants it sets SF_STORE_FAKE_GATE (the same gate), and the
# quick tour's flows are for a person it has not locked out. Never fails: the verdict is OUT/store.json (tools/ci/verdict.py), with OUT/output.txt when it is red.
#   tools/ci/store_t0.sh [OUT]        SF_STORE_T0_BUILD: the build folder (default build-store-t0)
out=${1:-t0-store}; b=${SF_STORE_T0_BUILD:-build-store-t0}
mkdir -p "$out"; : > "$out/output.txt"
start=$(date +%s); result=green; failed=""
launcher=(); command -v ccache >/dev/null && launcher=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
gen=(); [ ! -f "$b/CMakeCache.txt" ] && gen=(-G Ninja)
for own in OFF ON; do
  log="$out/own-$own.log"
  if ! { cmake -S . -B "$b" "${gen[@]}" -DCMAKE_BUILD_TYPE=Release -DSCULPTFORGE_USE_SYSTEM_SDL=OFF "${launcher[@]}" \
           -DSCULPTFORGE_STORE_BILLING=ON -DSCULPTFORGE_STORE_GATE=OFF -DSCULPTFORGE_EXTERNAL_PAYMENT_LINKS=OFF \
           -DSCULPTFORGE_STORE_OWN=$own && cmake --build "$b" --parallel 4 --target sculptforge; } > "$log" 2>&1; then
    result=red; failed+=" store_build_own_$own"
    { echo "== store build, SCULPTFORGE_STORE_OWN=$own"; grep -E -A3 'error|FAILED' "$log" | head -100; } >> "$out/output.txt"
    break
  fi
  gen=()
  if ! SDL_VIDEO_DRIVER=offscreen LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe \
       ctest --test-dir "$b" -j 4 -R '^ui_store_' --no-tests=error --output-on-failure > "$out/ctest-$own.log" 2>&1; then
    result=red; failed+=" store_flows_own_$own"
    { echo "== store flows, SCULPTFORGE_STORE_OWN=$own"; tail -80 "$out/ctest-$own.log"; } >> "$out/output.txt"
  fi
  grep -E 'tests passed|tests failed' "$out/ctest-$own.log" | sed "s/^/store flows, own $own: /"
done
python3 -I -c 'import json,sys; json.dump({"result": sys.argv[1], "failed": sys.argv[2].split(), "s": int(sys.argv[3])}, open(sys.argv[4], "w"))' \
  "$result" "$failed" "$(($(date +%s) - start))" "$out/store.json"
echo "store T0: $result$failed"
