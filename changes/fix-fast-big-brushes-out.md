---
tour: none (an experimental setting is gone; no slide)
changed: Fast Big Brushes is gone for now: it could clearly change the shape of a stroke, most where strokes overlap and along edges. Strokes made with it are kept as they are. If you had it on, big brushes on very dense models are slower now. It comes back when it matches.
testers:
  - Any OS: Preferences > Performance has no Fast Big Brushes any more; a project sculpted with it opens unchanged.
---
The setting, the command perf.fast_big_brushes and their translations are removed; a saved "on" is ignored. The core code
stays behind SF_ADAPTIVE_DABS=1 for benches and tests. Site performance pages: branch site/fast-big-brushes-out, live only with the release.
