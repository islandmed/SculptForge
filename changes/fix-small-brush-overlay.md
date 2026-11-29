---
fixed: Setting Size (S), Strength (U) or Falloff (O) with a small brush: the bar with the number no longer covers the ring you are tuning. Under 48 px the bar sits just below the ring (above it near the bottom of the screen), the strength disc is a light tint, and the inner Falloff ring has a halo and a minimum width, so it still reads on a 10 px ring (_wacom).
whats_new: Setting **Size**, **Strength** or **Falloff** with a small brush: the number bar now sits just below the ring instead of on it, so you can see the ring while you tune it.
member_request: true
testers:
  - Any OS: pick a small brush (size 10-20 px), hold O and move the mouse sideways; the bar is under the ring, both rings visible. Same with U and S, in Classic and Streamlined.
  - Near the bottom of the canvas the bar goes above the ring. A big ring (over 48 px) works as before.
---
Pickers.cpp (pop-up placement), App.cpp (ring preview), Precision.cpp (panel Size slider's Falloff ring); UI test size_popup_small_ring at 1440 and 2880, Classic and Streamlined.
