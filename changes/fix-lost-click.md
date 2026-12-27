---
fixed: Internal testing only, nothing changes in use: the app's test server no longer crashes on a second test
  script or carries Alpha and Material search text from one script to the next.
no test: the two-script test is tools/test/warm_leftovers.py (ui_serve_leftovers), outside tests/
---
Both faults need two apps in one process, which only the warm UI test server makes.
