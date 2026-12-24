---
fixed: On a very dense model the view comes back sooner after a stroke, an undo or a mask: the size line in Tool measured the whole model twice after every change, on one processor core. Now it measures it once, on all of them.
---
Mesh::bounds() above 200,000 points on the shared pool: fixed blocks joined in order, the same box to the bit; alone when inside a pool job or while another thread has the pool (ThreadPool::run never waits). App::sizeBounds asks once for the only Part.
Tests: test_mesh_bounds.cpp, tests/ui/size_walks.sfui. Behind perf/symmetry-box. Frame times at 28M before and after: owed.
