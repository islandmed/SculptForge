---
fixed: **Tube point indices**: a very large index typed into a tube point command (for example `4294967297`) is now refused
  with the "indices must be from 0 to N" message instead of wrapping around into a valid point.
---
Range check before the int cast in `parseIndices` (src/core/Tube.cpp); regression test in tests/test_tube.cpp.
