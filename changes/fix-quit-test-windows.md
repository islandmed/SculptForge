---
fixed: Windows: an update channel or mirror on this computer (a loopback address) is reached directly, without waiting
  for the system's automatic proxy lookup first.
---
The quit-during-request test runs on Windows again: its script waits until the update request has started before
the 0.4 s connection wait (the CI runner's slow first frames held it back), and loopback requests skip WinHTTP's
automatic proxy lookup.
