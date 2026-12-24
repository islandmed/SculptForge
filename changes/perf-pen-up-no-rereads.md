---
fixed: On a very dense model a stroke begins and ends a little sooner: the Parts panel no longer reads every triangle's face group again after a stroke that changed none, and the pen's touch no longer measures the model when there is nothing it could be hidden inside.
---
From fix/stroke-end-walk: Split groups keeps its answer over a stroke that wrote no face group and edited no triangle; Document::buriedPartNote measures the active Part only when a much denser one is shown; the visible Parts' box only when File > Export size asks.
Tests: tests/ui/stroke_end_groups.sfui, size_walks.sfui, test_micro (buriedPartNote). Behind perf/bounds-every-core. Frame times at 28M: owed.
