---
whats_new: **Strokes on heavy meshes** follow the pen more closely: a quarter less lag for small brushes on dense scans, with no fewer dabs.
changed: Strokes with brushes up to 120 px keep at most 25 ms of dab work waiting (was 50 ms) before thinning the
  queue, rising to 50 ms at 240 px: a 25 px brush's lag drops from about 91 to 68 ms on a 28M-triangle scan at the base
  hardware tier (68 to 40 ms on an RTX 3060) with no fewer dabs placed; large brushes keep their dabs and feel as before. The hardware profile's "queued stroke work (ms)" setting now takes effect.
testers:
  - Any OS, a dense mesh (several million triangles): fast small-brush flicks stay close to the pen and draw a
    continuous line, no separate dabs; a large brush feels as before.
---
Floor A/B on one build: results 0a19c8de-{bl8,bl6,ms25}.md (bench-core200m). Fixed dab counts (6, 8) doubled
120/240 px lag; the time budget keeps the slow-dab floor. A flat 25 ms thinned a 240 px brush on the 3060 450M scene
(12 -> 7 dabs, p50 ~270 -> ~1000 ms, 49b1b036-old50.md), hence twice the budget from 240 px.
