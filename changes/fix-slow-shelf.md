---
fixed: Internal testing only, nothing changes in use: when a test waits for the brush shelf's pictures and gives up, the log names the one being made and the slowest.
---
Tests only, nothing a user sees. "thumbnails for 6.4 s (0 waiting, 1 being made, 0 to draw)" (Windows, two tests) left open whether one picture is slow or the
whole shelf is. The line now names what is being made and since when, how many were made, and the slowest with its time. No wait is longer.
