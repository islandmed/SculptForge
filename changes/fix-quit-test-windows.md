---
changed: The quit-during-update-check test runs on Windows again: it now quits once its local server has the request,
  instead of at a fixed moment after the click. Test setup only; nothing changes in the app.
---
New UI-test verb `wait_file NAME [S]`: real time until NAME (beside the script) exists.
