---
changed: Nothing a user sees: the automatic near-coplanar Parts test runs in about 10 s instead of 20 s, so it fits the test time budget on busy machines.
---
Tests only (tests/ui/coplanar_parts_invariant.sfui): the sparse-garment case decimates a 500k rod instead of the 2M one (9.5 s -> 1.2 s); still 353 marked px on the pre-fix renderer (1274 before).
