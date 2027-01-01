---
fixed: Internal testing only, nothing changes in use: when a test waits for background work and gives up, the log now names the work that still runs.
---
Tests only, nothing a user sees. "still busy after 5 s" in a UI test said neither what was busy nor for how long (ui_recovery_card_scroll_landscape on
Windows, twice in two full runs). The line now names every running job of App::backgroundBusy, since when by the clock, how many frames the
wait had, and for thumbnails how many are left. No wait is longer.
