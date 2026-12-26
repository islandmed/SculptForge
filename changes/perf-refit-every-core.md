---
whats_new: **Undo of big strokes** is quicker on very dense models.
tour: none (nothing to switch on, no slide)
fixed: On a very dense model, undo and redo of a stroke that moved a large part of it are quicker: the picking tree was
  brought up to date on one processor core, now on all of them.
---
BVH::refitAll() in two passes: every leaf on the shared pool (alone when inside a pool job or while another thread has the pool: ThreadPool::run never waits), then the inner nodes backwards on one core as before. The same boxes to the bit.
Tests: test_bvh_refit_all.cpp.
Longest frame, 28.0M triangles, laptop, two runs each, before | after: undo of a 240 px stroke 517, 524 | 336, 345 ms (4 cores 740, 743 | 593, 593), redo 489, 501 | 302, 302 (709, 712 | 562, 563). Unchanged: undo of a 60 px stroke (it refits only what it touched), the end of a stroke. The other callers (transforms, poses, the timeline) were not measured.
