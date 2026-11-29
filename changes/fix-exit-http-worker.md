---
fixed: Quitting while an update check, a member sign-in or an update's download was still waiting on the network could
  crash on the way out (the request kept running into the program's exit cleanup). Those requests are now cancelled
  and waited for, two seconds at most, before SculptForge closes.
testers:
  - Windows and Linux: sign in for member builds (Preferences > Updates), choose Help > Check for updates and quit at
    once (Ctrl+Q). SculptForge closes within about two seconds and the next start says nothing about a crash.
---
Tests: test_http_quit (stalled local server, cancel + join under the 2 s cap), ui_quit_during_request (the app quits
during a stalled/dripping update check), ui_network_offline + ui_network_guard (UI tests use no network; CI runs every
UI test with SF_NETWORK_GUARD=1).
