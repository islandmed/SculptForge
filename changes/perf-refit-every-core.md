---
fixed: On a very dense model an undo or redo of a big stroke, the end of a big stroke, and moving or posing a whole Part finish sooner: the picking tree was brought up to date on one processor core, now its leaves are done on all of them.
---
BVH::refitAll() in two passes: every leaf on the shared pool (alone when inside a pool job or while another thread has the pool: ThreadPool::run never waits), then the inner nodes backwards on one core as before. The same boxes to the bit.
Tests: test_bvh_refit_all.cpp. Frame times at 28M before and after: owed.
