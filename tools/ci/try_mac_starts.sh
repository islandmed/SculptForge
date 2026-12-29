#!/usr/bin/env bash
# A try on GitHub's Mac, never to be joined. try_mac_starts.sh PART. Always red, so that the log is kept.
# With the driver's copy (way 0) 5 of 43 app starts lost part of their first stroke, four of the five in a machine's first two. Does a pass of our own (way 2) lose it too?
# Both by turns on the same machine for 45 minutes, nothing read back; parts 1 and 3 begin with way 0, parts 2 and 4 with way 2.
export SF_PICTURE_COPY_CHECK=0
began=$SECONDS k=0
starts0=0 starts2=0 bad0=0 bad2=0 none0=0 none2=0 # (a Mac's own bash has no named arrays)
way=0
[ $(($1 % 2)) = 0 ] && way=2
while [ $((SECONDS - began)) -lt 2700 ]; do
  k=$((k + 1))
  log="build/start-$k.txt"
  SF_PICTURE_COPY=$way ctest --test-dir build -C Release -R '^ui_picture_stroke_materials$' --output-on-failure > "$log" 2>&1 || true
  if grep -q '^MATERIAL' "$log"; then
    grep '^MATERIAL' "$log" | sed "s/^/START $k way $way: /"
    if [ $way = 0 ]; then starts0=$((starts0 + 1)); else starts2=$((starts2 + 1)); fi
  else
    if [ $way = 0 ]; then none0=$((none0 + 1)); else none2=$((none2 + 1)); fi
    echo "START $k way $way: no line"
    tail -n 15 "$log"
  fi
  if grep -Eq '^MATERIAL .* wrong +([2-9][0-9]|1[0-9][0-9])\.' "$log"; then
    if [ $way = 0 ]; then bad0=$((bad0 + 1)); else bad2=$((bad2 + 1)); fi
    mkdir -p "build/red-shots/start-$k-way-$way"
    find build -path '*materials*' \( -name '*.png' -o -name '*.log' \) -exec cp {} "build/red-shots/start-$k-way-$way/" \;
    echo "START $k way $way: the fault"
  fi
  way=$((2 - way))
done
echo "STARTS way 0: $starts0, with the fault $bad0, without a line $none0"
echo "STARTS way 2: $starts2, with the fault $bad2, without a line $none2"
exit 1
