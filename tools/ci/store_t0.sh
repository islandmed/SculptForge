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
# A crash leaves its core; the job then says where it was (all threads), in store.json's run and output.txt.
if [ -n "${GITHUB_ACTIONS:-}" ]; then
  sudo sysctl -q -w kernel.core_pattern=/tmp/store-core.%p >/dev/null 2>&1 && ulimit -c unlimited
fi
backtraces() { # backtraces NAME: the cores of the pass just run, at most two
  local c n=0
  for c in /tmp/store-core.*; do
    [ -f "$c" ] || continue
    command -v gdb >/dev/null || sudo apt-get install -y -qq gdb >/dev/null 2>&1
    n=$((n + 1))
    [ $n -le 2 ] && { echo "== crash, $1: $c"; gdb -batch -ex bt -ex 'thread apply all bt 12' "$b/sculptforge" "$c" 2>&1 | tail -150; } >> "$out/output.txt"
    rm -f "$c"
  done
}
# The last two add member sign-in (only its one file compiles again) and run its flows alone: a code that says the app is
# theirs opens the gate with the option on, never with it off. "members" is the members' APK: sign-in is its gate, no store.
for pass in OFF:OFF ON:OFF ON:ON OFF:ON members; do
  own=${pass%:*}; signin=${pass#*:}; billing=ON; name=own-$own; only='^ui_store_'
  if [ "$signin" = ON ]; then name=own-$own-signin; only='^ui_store_signin_'; fi
  # (the iPad's build: its screen is the longest, so what it shows and the keyboard are checked on it too)
  [ "$pass" = ON:ON ] && only='^ui_(store_signin_|signin_keyboard_|store_gate_fit_)'
  if [ "$pass" = members ]; then own=OFF; signin=ON; billing=OFF; name=members; only='^ui_member_signin_gate$'; fi
  log="$out/$name.log"
  if ! { cmake -S . -B "$b" "${gen[@]}" -DCMAKE_BUILD_TYPE=Release -DSCULPTFORGE_USE_SYSTEM_SDL=OFF "${launcher[@]}" \
           -DSCULPTFORGE_STORE_BILLING=$billing -DSCULPTFORGE_STORE_GATE=OFF -DSCULPTFORGE_EXTERNAL_PAYMENT_LINKS=OFF \
           -DSCULPTFORGE_STORE_OWN=$own -DSCULPTFORGE_MEMBER_SIGNIN=$signin && cmake --build "$b" --parallel 4 --target sculptforge; } > "$log" 2>&1; then
    result=red; failed+=" store_build_$name"
    { echo "== store build, $name: SCULPTFORGE_STORE_OWN=$own, MEMBER_SIGNIN=$signin"; python3 -I tools/ci/verdict.py build-errors "$log" 100; } >> "$out/output.txt"
    break
  fi
  gen=()
  if ! SDL_VIDEO_DRIVER=offscreen LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe \
       ctest --test-dir "$b" -j 4 -R "$only" --no-tests=error --output-on-failure > "$out/ctest-$name.log" 2>&1; then
    result=red; failed+=" store_flows_$name"
    { echo "== store flows, $name: SCULPTFORGE_STORE_OWN=$own, MEMBER_SIGNIN=$signin"; tail -80 "$out/ctest-$name.log"; } >> "$out/output.txt"
    backtraces "$name"
  fi
  grep -E 'tests passed|tests failed' "$out/ctest-$name.log" | sed "s/^/store flows, $name: /"
done
python3 -I -c 'import json,sys; json.dump({"result": sys.argv[1], "failed": sys.argv[2].split(), "s": int(sys.argv[3])}, open(sys.argv[4], "w"))' \
  "$result" "$failed" "$(($(date +%s) - start))" "$out/store.json"
echo "store T0: $result$failed"
