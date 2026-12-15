---
changed: **Membership devices:** one membership now works on 2 devices (it was 3). On a third device, SculptForge lists the two (model and the day each was last used) so you can sign one out; nothing is signed out unless you pick it. The membership screen, the guide and the design notes say 2.
no test: wording and a one-number string change; the device list itself already follows the server's answer, and tests/test_member_token.cpp now checks a two-device list.
---
The app reads the device list from the server's answer (Net::Devices), so no count is hard-coded in logic: only the
panel text, its 12 translations (the digit only), the UI-test expectation and comments. Worker src untouched (live).
