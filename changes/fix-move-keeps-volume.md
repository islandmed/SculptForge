---
fixed: **Elastic Grab ignored Connected only**: with it on, the brush still pulled any other piece of the model that lay inside its radius (the other half of a sphere split in two, a few hundredths away). It now moves only the surface joined to the point you grab, as Move does, and leaves the rest bit for bit where it was (Reported by _wacom on Discord).
---
Tests: tests/test_move_keeps_volume.cpp. Two shells: with Connected only on the other one stays unmoved, for Move and Elastic Grab, also when the
pull goes through it. Move on a dense sphere: each vertex moves by the brush curve of its distance, in the view plane, nothing past the radius, the
grabbed patch's normals turn by a few degrees at most.
