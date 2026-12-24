---
fixed: Baking maps with a search distance that is too short now suggests the same Front and Rear distance every time for the same model. Before, the suggestion depended on how the processor's cores shared the work, so baking again with it sometimes left a few holes.
testers:
  - Any OS: bake a detailed Part onto a low one with a very short Front / Rear: the warning suggests a distance; bake again with it and the warning is gone. Repeat the short bake: the same distance is suggested.
---
The sample of missed texels is now those with the smallest hash of their index over the whole map, not a separate sample per worker (core/Bake.cpp). Test: bake_suggested_distance_is_the_same_with_any_threads.
