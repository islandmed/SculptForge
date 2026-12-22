#!/usr/bin/env bash
# capture.sh [SHOTS_DIR]: remakes assets/start/pick-classic.png and pick-2027.png (the first start's interface choice, PanelStartPick.cpp)
# from the live interface: the shots of tests/ui/start_pick_capture.sfui (ctest ui_start_pick_capture_1440, 1440x900), cut to 480x300
# (16:10, 256 colours so each stays small). With no argument it runs the test on the PC (pc.sh) and fetches the shots (pcshots.sh).
# Run it again whenever the 2027 layout changes (ui-declutter), then tools/check_marks_media.py and commit its cache with the pictures.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
dir=${1:-}
if [ -z "$dir" ]; then
  ~/Work/.sf/pc.sh "$root" -R '^ui_start_pick_capture_1440$'
  dir=$(mktemp -d "$root/build-start-pick.XXXXXX")
  ~/Work/.sf/pcshots.sh "$(basename "$root")" start_pick_capture_1440 "$dir"
fi
for n in classic 2027; do
  f=$(ls "$dir"/*pick_$n*.png | head -1)
  magick "$f" -resize 480x300! -colors 256 -strip "$root/assets/start/pick-$n.png"
done
ls -l "$root"/assets/start/pick-*.png
