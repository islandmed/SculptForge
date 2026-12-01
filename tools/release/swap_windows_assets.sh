#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Swaps a published release's unsigned Windows files for the signed ones, and everything that hashes them, together or not at
# all (.github/workflows/windows-sign.yml job swap; docs/releasing.md "Windows code signing"):
#   the installer, the portable .zip and the .mcpb (versioned names), their version-less copies (fixed download links),
#   server.json (the MCP registry entry carries the .mcpb's SHA-256), SHA256SUMS.txt and SHA256SUMS.txt.sig.
#
#   tools/release/swap_windows_assets.sh --tag vX.Y.Z --signed DIR [--repo OWNER/REPO] [--dry-run] [--work DIR]
#
# DIR holds exactly the three signed files, named as the release has them. --dry-run prints the plan (every file's old and new
# SHA-256 and the lines of the recomputed SHA256SUMS.txt that change) and uploads nothing; it needs no signing key. Without it
# UPDATE_SIGNING_KEY (environment `release` only) signs the new SHA256SUMS.txt (tools/release/sign_sums.sh) and gh needs
# GH_TOKEN with contents: write. Run it from a checkout of the tag (sign_sums.sh reads the app's public key there).
# Exit 0: swapped (or already swapped, or planned). Anything else: the release is as it was (an upload that failed part way is
# rolled back from copies taken first; if the rollback fails too the last line says so and the exit status is 3).
set -euo pipefail

repo=${GITHUB_REPOSITORY:-islandmed/SculptForge}
tag= signed= dry=0 work=
while [ $# -gt 0 ]; do
  case $1 in
    --tag) tag=$2; shift 2 ;;
    --signed) signed=$2; shift 2 ;;
    --repo) repo=$2; shift 2 ;;
    --dry-run) dry=1; shift ;;
    --work) work=$2; shift 2 ;;
    *) echo "usage: $0 --tag vX.Y.Z --signed DIR [--repo OWNER/REPO] [--dry-run] [--work DIR]" >&2; exit 2 ;;
  esac
done
[ -n "$tag" ] && [ -n "$signed" ] || { echo "usage: $0 --tag vX.Y.Z --signed DIR [--repo OWNER/REPO] [--dry-run] [--work DIR]" >&2; exit 2; }
case $tag in v*-*) echo "swap: $tag is a pre-release (a beta is not signed here)" >&2; exit 1 ;; v[0-9]*) ;; *) echo "swap: $tag is not a release tag" >&2; exit 1 ;; esac
v=${tag#v}
here=$(cd "$(dirname "$0")" && pwd)
sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
die() { echo "swap: $*" >&2; exit 1; }

inst="SculptForge-$v-windows-x86_64.exe"; zip="SculptForge-$v-windows-x86_64.zip"; mcpb="SculptForge-$v-windows-x86_64.mcpb"
# the version-less copies release.yml's publish makes of them (fixed links such as releases/latest/download/...)
copies=("SculptForge-windows-x86_64-setup.exe:$inst" "SculptForge-windows-x86_64-portable.zip:$zip" "SculptForge-windows-x86_64.mcpb:$mcpb")
others=("SculptForge-$v-darwin-universal.mcpb" "SculptForge-$v-linux-x86_64.mcpb" "SculptForge-$v-linux-arm64.mcpb")

for f in "$inst" "$zip" "$mcpb"; do [ -s "$signed/$f" ] || die "$signed has no $f"; done
n=$(find "$signed" -maxdepth 1 -type f | wc -l | tr -d ' ')
[ "$n" = 3 ] || die "$signed should hold exactly the installer, the .zip and the .mcpb (found $n files)"

own_work=0
if [ -z "$work" ]; then work=$(mktemp -d); own_work=1; fi
[ $own_work = 0 ] || trap 'rm -rf "$work"' EXIT
rm -rf "$work/old" "$work/new" "$work/mcpb"; mkdir -p "$work/old" "$work/new" "$work/mcpb"

dl() { # dl NAME... : the release's files into $work/old, each must arrive
  local f
  for f in "$@"; do
    gh release download "$tag" -R "$repo" -p "$f" -D "$work/old" --clobber >/dev/null 2>&1 && [ -s "$work/old/$f" ] || return 1
  done
}
dl SHA256SUMS.txt || die "$tag has no SHA256SUMS.txt (is it published?)"
listed() { awk -v f="$1" '$2 == f || $2 == "*"f { print $1 }' "$work/old/SHA256SUMS.txt"; }
for f in "$inst" "$zip" "$mcpb"; do
  [ -n "$(listed "$f")" ] || die "SHA256SUMS.txt of $tag doesn't list $f"
  dl "$f" || die "can't download $f of $tag"
  [ "$(sha256 "$work/old/$f")" = "$(listed "$f")" ] || die "$f on $tag is not what its SHA256SUMS.txt says: the release was changed by something else; not touching it"
done
if [ "$(sha256 "$signed/$inst")" = "$(listed "$inst")" ] && [ "$(sha256 "$signed/$zip")" = "$(listed "$zip")" ] && [ "$(sha256 "$signed/$mcpb")" = "$(listed "$mcpb")" ]; then
  echo "swap: $tag already carries these files: nothing to do"; exit 0
fi
dl SHA256SUMS.txt.sig 2>/dev/null || echo "swap: note: $tag has no SHA256SUMS.txt.sig (the update key was not set then); none will be made unless the key is present"
have_sig=0; [ ! -s "$work/old/SHA256SUMS.txt.sig" ] || have_sig=1

# ---- the new files
for f in "$inst" "$zip" "$mcpb"; do cp "$signed/$f" "$work/new/$f"; done
for c in "${copies[@]}"; do
  [ -n "$(listed "${c%%:*}")" ] || die "SHA256SUMS.txt of $tag doesn't list ${c%%:*}"
  dl "${c%%:*}" || die "can't download ${c%%:*} of $tag"
  cp "$signed/${c##*:}" "$work/new/${c%%:*}"
done
# server.json carries the .mcpb's SHA-256: made again from the four bundles, the other three as published
server=0
if [ -n "$(listed server.json)" ]; then
  server=1
  dl server.json || die "can't download server.json of $tag"
  for f in "${others[@]}"; do dl "$f" || die "can't download $f of $tag"; cp "$work/old/$f" "$work/mcpb/$f"; done
  cp "$signed/$mcpb" "$work/mcpb/$mcpb"
  python3 -I "$here/mcp_server_json.py" --version "$v" --dist "$work/mcpb" --out "$work/new/server.json" >/dev/null
  python3 -I - "$work/old/server.json" "$work/new/server.json" "$mcpb" <<'PY' || die "server.json would change more than the Windows bundle's checksum"
import json, sys
old, new, win = json.load(open(sys.argv[1])), json.load(open(sys.argv[2])), sys.argv[3]
def strip(d):
    d = json.loads(json.dumps(d))
    for p in d["packages"]:
        if p["identifier"].endswith("/" + win):
            p["fileSha256"] = "-"
    return d
sys.exit(0 if strip(old) == strip(new) else 1)
PY
fi

# ---- SHA256SUMS.txt: the old file, only the lines of the swapped names replaced (same order, nothing added or lost)
changed=("$inst" "$zip" "$mcpb" "${copies[@]%%:*}"); [ $server = 0 ] || changed+=(server.json)
: > "$work/new/SHA256SUMS.txt"
while IFS= read -r line; do
  name=${line#* }; name=${name# }; name=${name#\*}
  hit=0
  for f in "${changed[@]}"; do
    if [ "$name" = "$f" ]; then printf '%s  %s\n' "$(sha256 "$work/new/$f")" "$f" >> "$work/new/SHA256SUMS.txt"; hit=1; break; fi
  done
  [ $hit = 1 ] || printf '%s\n' "$line" >> "$work/new/SHA256SUMS.txt"
done < "$work/old/SHA256SUMS.txt"
[ "$(wc -l < "$work/new/SHA256SUMS.txt")" = "$(wc -l < "$work/old/SHA256SUMS.txt")" ] || die "the new SHA256SUMS.txt has a different number of lines"
for f in "${changed[@]}"; do grep -qxF "$(sha256 "$work/new/$f")  $f" "$work/new/SHA256SUMS.txt" || die "$f is not in the new SHA256SUMS.txt with its new hash"; done
diff_lines=$(diff "$work/old/SHA256SUMS.txt" "$work/new/SHA256SUMS.txt" | grep -c '^>' || true)
[ "$diff_lines" = "${#changed[@]}" ] || die "the new SHA256SUMS.txt changes $diff_lines lines, expected ${#changed[@]}"

plan() {
  echo "swap plan for $tag ($repo):"
  local f
  for f in "${changed[@]}"; do
    printf '  %-48s %s -> %s  (%s bytes)\n' "$f" "$(listed "$f" | cut -c1-12)" "$(sha256 "$work/new/$f" | cut -c1-12)" "$(wc -c < "$work/new/$f" | tr -d ' ')"
  done
  echo "  SHA256SUMS.txt: $diff_lines of $(wc -l < "$work/new/SHA256SUMS.txt" | tr -d ' ') lines change (the files above, nothing else); SHA256SUMS.txt.sig made again"
}
if [ "$dry" = 1 ]; then
  plan
  echo "swap: dry run: nothing uploaded, the sums not signed (no key here)"
  [ -z "${GITHUB_STEP_SUMMARY:-}" ] || { echo '```'; plan; echo '```'; } >> "$GITHUB_STEP_SUMMARY"
  exit 0
fi

# ---- sign the sums before anything is touched (a bad key stops here, the release untouched)
if [ -n "${UPDATE_SIGNING_KEY:-}" ] || [ $have_sig = 1 ]; then
  "$here/sign_sums.sh" "$work/new" . >/dev/null || die "signing the new SHA256SUMS.txt failed; nothing uploaded"
  [ -s "$work/new/SHA256SUMS.txt.sig" ] || die "the release has a SHA256SUMS.txt.sig but no key made a new one; nothing uploaded"
fi
upload=("${changed[@]}" SHA256SUMS.txt); [ ! -s "$work/new/SHA256SUMS.txt.sig" ] || upload+=(SHA256SUMS.txt.sig)
plan

# ---- upload: files first, the sums and their signature last; any failure puts the old files back
up() { # up DIR NAME...
  local d=$1 f; shift
  for f in "$@"; do gh release upload "$tag" -R "$repo" "$d/$f" --clobber >/dev/null || return 1; done
}
rollback() {
  echo "swap: $1: putting the unsigned files back" >&2
  local f ok=1
  mkdir -p "$work/old"
  for f in "${upload[@]}"; do
    [ -s "$work/old/$f" ] || continue
    gh release upload "$tag" -R "$repo" "$work/old/$f" --clobber >/dev/null 2>&1 || ok=0
  done
  if [ $ok = 1 ]; then echo "swap: rolled back, $tag is as it was" >&2; exit 1; fi
  echo "swap: ROLLBACK FAILED: $tag may mix signed and unsigned Windows files; run this again, or upload the files of $work/old by hand" >&2
  exit 3
}
up "$work/new" "${upload[@]}" || rollback "an upload failed"
# what the release serves now is what the new SHA256SUMS.txt says
mkdir -p "$work/check"
gh release download "$tag" -R "$repo" -p SHA256SUMS.txt -D "$work/check" --clobber >/dev/null 2>&1 || rollback "can't read SHA256SUMS.txt back"
cmp -s "$work/check/SHA256SUMS.txt" "$work/new/SHA256SUMS.txt" || rollback "the release's SHA256SUMS.txt is not the one just made"
for f in "${changed[@]}"; do
  gh release download "$tag" -R "$repo" -p "$f" -D "$work/check" --clobber >/dev/null 2>&1 || rollback "can't read $f back"
  [ "$(sha256 "$work/check/$f")" = "$(awk -v f="$f" '$2 == f { print $1 }' "$work/check/SHA256SUMS.txt")" ] || rollback "$f on the release does not match SHA256SUMS.txt"
done
echo "swap: $tag now carries the signed Windows files, SHA256SUMS.txt and its signature"
[ -z "${GITHUB_STEP_SUMMARY:-}" ] || { echo '```'; plan; echo '```'; } >> "$GITHUB_STEP_SUMMARY"
