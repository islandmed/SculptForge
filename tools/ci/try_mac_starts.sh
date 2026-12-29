#!/usr/bin/env bash
# A try on GitHub's Mac, never to be joined. try_mac_starts.sh PART. Always red, so that the log is kept.
# (1) Is it the driver's copy that loses a stroke? The fault comes with an app's start and stays for all its strokes, so: as many starts as fit into
#     45 minutes, two strokes each, the driver's copy alone, nothing read back.
# (2) Part 4 first: a frame's time with waiting strokes and with them left out (SF_TRY_HIDE=1: the rule as it was), the same play twice each.
export SF_PICTURE_COPY=0 SF_PICTURE_COPY_CHECK=0
began=$SECONDS k=0 bad=0
if [ "$1" = 4 ]; then
  for hide in 1 0 0 1; do
    echo "FRAMES hide $hide"
    SF_TRY_HIDE=$hide ctest --test-dir build -C Release -R '^ui_after_lift_coarse$' --output-on-failure > build/frames.txt 2>&1 || true
    grep -aE 'TRY (gpu )?frame|after_lift_frames|handed to the card|on the mesh and with|landing: swapped' build/frames.txt | tail -n 220
  done
fi
while [ $((SECONDS - began)) -lt 2700 ]; do
  k=$((k + 1))
  ctest --test-dir build -C Release -R '^ui_picture_stroke_materials$' --output-on-failure > "build/start-$k.txt" 2>&1 || true
  grep '^MATERIAL' "build/start-$k.txt" | sed "s/^/START $k: /" || true
  grep -q '^MATERIAL' "build/start-$k.txt" || { echo "START $k: no line"; tail -n 15 "build/start-$k.txt"; }
  if grep -Eq '^MATERIAL .* wrong +([2-9][0-9]|1[0-9][0-9])\.' "build/start-$k.txt"; then
    bad=$((bad + 1))
    mkdir -p "build/red-shots/start-$k"
    find build -path '*materials*' \( -name '*.png' -o -name '*.log' \) -exec cp {} "build/red-shots/start-$k/" \;
    echo "START $k: the fault"
    find "build/red-shots/start-$k" -name '*.log' -exec tail -n 150 {} \;
  fi
done
echo "STARTS $k, with the fault $bad"
exit 1
