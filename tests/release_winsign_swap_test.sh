#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# tools/release/swap_windows_assets.sh (ctest release_winsign_swap): the unsigned Windows files of a published release become
# the signed ones together with the version-less copies, server.json, SHA256SUMS.txt and its signature, or nothing changes. A
# stand-in gh serves a local directory as the release; the key is a throwaway Ed25519 key (the checkout's SelfUpdate.h names it).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null LC_ALL=C
command -v openssl >/dev/null || { echo "SKIP: no openssl"; exit 0; }
V=1.2.3; T=v$V
REL=$S/release; mkdir -p "$REL" "$S/bin" "$S/signed" "$S/co/src/core" "$S/state"
openssl genpkey -algorithm ed25519 -out "$S/key.pem" 2>/dev/null
pub=$(openssl pkey -in "$S/key.pem" -pubout -outform DER | tail -c 32 | od -An -tx1 -v | tr -d ' \n')
echo "constexpr const char* kUpdatePublicKeyHex = \"$pub\";" > "$S/co/src/core/SelfUpdate.h"
export UPDATE_SIGNING_KEY; UPDATE_SIGNING_KEY=$(cat "$S/key.pem")

# the release as the train publishes it: unsigned Windows files, their copies, three other bundles, server.json, sums + signature
for f in SculptForge-$V-windows-x86_64.exe SculptForge-$V-windows-x86_64.zip SculptForge-$V-windows-x86_64.mcpb; do echo "unsigned $f" > "$REL/$f"; done
cp "$REL/SculptForge-$V-windows-x86_64.exe" "$REL/SculptForge-windows-x86_64-setup.exe"
cp "$REL/SculptForge-$V-windows-x86_64.zip" "$REL/SculptForge-windows-x86_64-portable.zip"
cp "$REL/SculptForge-$V-windows-x86_64.mcpb" "$REL/SculptForge-windows-x86_64.mcpb"
for f in SculptForge-$V-darwin-universal.mcpb SculptForge-$V-linux-x86_64.mcpb SculptForge-$V-linux-arm64.mcpb sculptforge_${V}_amd64.deb SculptForge-$V-darwin-universal.dmg; do echo "other $f" > "$REL/$f"; done
python3 -I "$ROOT/tools/release/mcp_server_json.py" --version $V --dist "$REL" --out "$REL/server.json" >/dev/null
(cd "$REL" && sha256sum * > SHA256SUMS.txt)
(cd "$S/co" && "$ROOT/tools/release/sign_sums.sh" "$REL" . >/dev/null)
cp -r "$REL" "$S/release.orig"
for f in exe zip mcpb; do echo "SIGNED $f" > "$S/signed/SculptForge-$V-windows-x86_64.$f"; done

cat > "$S/bin/gh" <<'SH'
#!/usr/bin/env bash
# gh release download TAG -R REPO -p NAME -D DIR [--clobber] | gh release upload TAG -R REPO FILE --clobber
[ "$1 $2" = "release download" ] || [ "$1 $2" = "release upload" ] || { echo "stand-in gh: $*" >&2; exit 9; }
cmd=$2; shift 3 # release CMD TAG
name= dir= file=
while [ $# -gt 0 ]; do case $1 in -R) shift 2 ;; -p) name=$2; shift 2 ;; -D) dir=$2; shift 2 ;; --clobber) shift ;; *) file=$1; shift ;; esac; done
if [ "$cmd" = download ]; then [ -f "$FAKE_REL/$name" ] && cp "$FAKE_REL/$name" "$dir/$name"; exit $?; fi
n=$(( $(cat "$FAKE_STATE/uploads" 2>/dev/null || echo 0) + 1 )); echo $n > "$FAKE_STATE/uploads"
[ "$n" != "${FAKE_FAIL_AT:-0}" ] || { echo "stand-in gh: upload $n fails" >&2; exit 1; }
[ "${FAKE_FAIL_ALWAYS_AFTER:-0}" = 0 ] || [ "$n" -le "$FAKE_FAIL_ALWAYS_AFTER" ] || exit 1
cp "$file" "$FAKE_REL/$(basename "$file")"
SH
chmod +x "$S/bin/gh"
export PATH="$S/bin:$PATH" FAKE_REL=$REL FAKE_STATE=$S/state
swap() { (cd "$S/co" && "$ROOT/tools/release/swap_windows_assets.sh" --tag "$1" --signed "$S/signed" --repo o/r "${@:2}"); }
same() { diff -r "$REL" "$S/release.orig" >/dev/null; }

# 1. a dry run changes nothing and prints the plan
out=$(swap $T --dry-run 2>&1) || fail "dry run failed: $out"
same || fail "the dry run changed the release"
grep -q "SHA256SUMS.txt: 7 of" <<<"$out" || fail "plan lacks the sums line: $out"
grep -q "SculptForge-windows-x86_64-portable.zip" <<<"$out" || fail "plan lacks the portable copy"
grep -q "server.json" <<<"$out" || fail "plan lacks server.json"

# 2. a beta, a tampered release and a wrong signed set are refused
swap v1.2.3-beta.1 --dry-run >/dev/null 2>&1 && fail "a beta tag was accepted"
echo tampered > "$REL/SculptForge-$V-windows-x86_64.zip"
swap $T >/dev/null 2>&1 && fail "a release whose zip no longer matches its sums was swapped"
cp "$S/release.orig/SculptForge-$V-windows-x86_64.zip" "$REL/"; same || fail "setup"
touch "$S/signed/extra.txt"; swap $T --dry-run >/dev/null 2>&1 && fail "an extra file in the signed dir was accepted"; rm "$S/signed/extra.txt"

# 3. a failed upload part way is rolled back, whichever upload it is
for k in 1 4 7 8 9; do
  rm -f "$S/state/uploads"
  FAKE_FAIL_AT=$k swap $T >/dev/null 2>&1 && fail "upload $k failing was not an error"
  same || fail "the release is not as it was after upload $k failed"
done
# ... and a rollback that fails too is said loudly (exit 3)
rm -f "$S/state/uploads"; rc=0
FAKE_FAIL_ALWAYS_AFTER=3 swap $T >/dev/null 2>"$S/err" || rc=$?
[ "$rc" = 3 ] && grep -q "ROLLBACK FAILED" "$S/err" || fail "a failed rollback is not reported (rc $rc)"
rm -rf "$REL"; cp -r "$S/release.orig" "$REL"; rm -f "$S/state/uploads"

# 4. the swap: Windows files signed, copies equal, nothing else touched, sums recomputed and signed, server.json follows
swap $T >"$S/out" 2>&1 || fail "swap failed: $(cat "$S/out")"
for f in exe zip mcpb; do [ "$(cat "$REL/SculptForge-$V-windows-x86_64.$f")" = "SIGNED $f" ] || fail "$f not swapped"; done
cmp -s "$REL/SculptForge-windows-x86_64-setup.exe" "$REL/SculptForge-$V-windows-x86_64.exe" || fail "setup copy differs"
cmp -s "$REL/SculptForge-windows-x86_64-portable.zip" "$REL/SculptForge-$V-windows-x86_64.zip" || fail "portable copy differs"
cmp -s "$REL/SculptForge-windows-x86_64.mcpb" "$REL/SculptForge-$V-windows-x86_64.mcpb" || fail "mcpb copy differs"
for f in sculptforge_${V}_amd64.deb SculptForge-$V-darwin-universal.dmg SculptForge-$V-linux-x86_64.mcpb; do cmp -s "$REL/$f" "$S/release.orig/$f" || fail "$f was touched"; done
(cd "$REL" && sha256sum --check --strict SHA256SUMS.txt >/dev/null) || fail "SHA256SUMS.txt does not match the files"
[ "$(cut -c67- "$REL/SHA256SUMS.txt" | sort)" = "$(ls "$REL" | grep -v '^SHA256SUMS.txt' | sort)" ] || fail "SHA256SUMS.txt names other files than the release has (sig excluded)"
[ "$(diff "$S/release.orig/SHA256SUMS.txt" "$REL/SHA256SUMS.txt" | grep -c '^>')" = 7 ] || fail "not exactly the seven Windows lines changed"
openssl pkey -in "$S/key.pem" -pubout -out "$S/pub.pem"
openssl pkeyutl -verify -pubin -inkey "$S/pub.pem" -rawin -in "$REL/SHA256SUMS.txt" -sigfile "$REL/SHA256SUMS.txt.sig" >/dev/null || fail "the new SHA256SUMS.txt.sig does not verify"
want=$(sha256sum "$REL/SculptForge-$V-windows-x86_64.mcpb" | cut -d' ' -f1)
python3 -I - "$REL/server.json" "$want" <<'PY' || fail "server.json does not carry the signed .mcpb's hash"
import json, sys
d = json.load(open(sys.argv[1]))
w = [p for p in d["packages"] if p["identifier"].endswith("windows-x86_64.mcpb")]
sys.exit(0 if len(w) == 1 and w[0]["fileSha256"] == sys.argv[2] and len(d["packages"]) == 4 else 1)
PY

# 5. a second run finds nothing to do
swap $T 2>&1 | grep -q "nothing to do" || fail "a second run did not stop at 'nothing to do'"
echo "release_winsign_swap: OK"
