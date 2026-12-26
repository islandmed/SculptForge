---
whats_new: **Very heavy models**: big brushes need less time for each dab. A model of around 28 million triangles can
  still lag behind the pen, and quick strokes one right after another can get fewer dabs than in 0.16.25.
tour: none (nothing to switch on, no slide)
changed: **Big brushes on very dense meshes** need less time for each dab. From
  about 1 million triangles up, the app prepares a list for the brush search in short steps while it is idle, for the
  active Part only and never with Dynamic topology on; until it is ready the brush searches as before. The list takes
  about 175 MB at 28 million triangles, and where memory is short the app does without. The result of each dab is the
  same either way.
changed: Still open on very heavy models (around 28 million triangles): the stroke can lag behind the pen, and quick
  strokes drawn one right after another can get fewer dabs than in 0.16.25. If you see that, draw
  a little slower: slower strokes get more dabs.
testers:
  - Any OS, a mesh of several million triangles, a large Standard brush: load, wait about five seconds without
    touching the pen, stroke. The stroke looks the same as in the last release; the fans go quiet again a few
    seconds after loading (the app must not keep drawing frames once the list is ready).
  - Same mesh: start a stroke at once after loading, without waiting. Same result, no hitch at the first dab.
  - Undo, Remesh or switching Parts right after loading: no hitch, strokes right afterwards.
---
For reviewers (not copied anywhere). Measured on Linux only (Apple M1 Pro, quiet machine), whole stroke of 49 dabs with
its lift, medians of 5 rounds, positions and normals the same bytes in every row (sf_dab_bench, ball):
  28M, big dab (0.75M vertices): 10 threads -17.9 % Standard, -16.4 % Clay; 4 threads -11.1 %, -10.8 %.
  5M: 10 threads -11.8 % Standard, -8.7 % Clay; 4 threads -11.6 %, -11.3 %.
  28M, small dab (60 px), the same 400 ms before every stroke: 10 threads -4.7 to -11.8 %, 4 threads faster too.
Real app, a 28M scan: 405 to 543 ms of work until ready, the longest step 4.21 ms in 10 of 10 runs, then no frames. In the
UI tests' loop, which never rests between frames, single steps reached 7.3 ms. A stroke at once after opening: as today,
the same positions (test ui_stroke_before_brush_list). Not measured: Windows, macOS (its unit tests are green there).
No public number.
