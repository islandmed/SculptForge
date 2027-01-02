---
changed: Tests: the scripted stroke check counts every dab made, so a single lost one fails it. The app behaves the same.
---
It wanted 98 of 100 dabs by the circle's length, so four lost ones of 204 passed. Now each dab made is placed or left out on purpose, and the
number wanted comes from the way between the pen's own samples. Two new tests: a slowed machine passes (ui_stroke_slow_machine), one dab thrown away fails (ui_stroke_lost_dab).
