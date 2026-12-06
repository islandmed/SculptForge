---
fixed: USD import: a damaged file with an impossible face count is now rejected safely.
testers:
  - Any OS: File > Open a few of your usual `.usda` / `.usdz` files: they open as before.
---
Found by the sanitizer fuzz of feat/usd-skel-pose (sf_fuzz_parsers, usda target); split out to ride a point release.
