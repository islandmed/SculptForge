---
fixed: Internal testing only, nothing changes in use: the app's test server no longer crashes on a second test
  script or carries Alpha and Material search text from one script to the next.
no test: the tests are Python drivers in tools/test/ (ui_serve_leftovers, ui_quit_save_thumbnail), outside tests/
---
Both faults need two apps in one process, which only the warm UI test server makes.
ui_quit_save_thumbnail: a save still waiting at quit keeps its thumbnail, so the callback is cleared after it.
