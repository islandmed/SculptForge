---
no test: the two-script test is tools/test/warm_leftovers.py (ui_serve_leftovers), outside tests/
---
Nothing users notice: both faults need two apps in one process, which only the warm UI test server makes.
App::shutdown clears the project thumbnail callback (a second app called into the deleted first one: segfault).
The Alpha and Material search boxes are emptied between scripts (empty alpha lists in flaky UI tests).
