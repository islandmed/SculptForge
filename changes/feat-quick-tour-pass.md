---
whats_new: **Quick tour** (**Help > Quick tour**): twelve stops now. Benches and the right-click Quick Menu join the first, Voxel and Quad Remesh share one, and new stops show how to build with Parts (Booleans, Arrays, Mannequins), pose and reshape, and render and share. On a phone held sideways the slide scrolls instead of running off the screen.
changed: **Quick tour** (**Help > Quick tour** and the guide's Quick tour chapter): refreshed for what shipped since 0.12 and now twelve stops, with new pictures. The last stop says what the guide already did: members get each release about two weeks early, starting with SculptForge 2027. **Show me** on a Tool section a Bench had hidden shows the section again on that Bench.
changed: A note in `changes/` that tells users something now carries `tour: <slide id>` or `tour: none (reason)`; `tools/release/check_tour.py` (test `tour_check`, and every release's preflight) refuses one without it, so a feature cannot ship without the tour being asked.
tour: none (this note is the tour pass itself)
testers:
  - Help > Quick tour: step through all twelve slides; each Show me opens its panel (the last two switch Benches) and Back to the tour returns.
  - Phone or a small window, upright and sideways: the slide stays on the screen, Show me, Back and Next reachable; the text scrolls when the screen is short.
---
Reviewers: slide ids live in tools/release/tour_slides.txt; QuickTour.cpp, quick-tour.md and that list are checked against each other.
