---
tour: none (a fix, no slide)
fixed: **Welcome back** after a crash: closing SculptForge without answering the card no longer drops your recovered work.
  The next start offers it again, and no later autosave writes over it until you choose **Restore my work** or **Start fresh**. What's New after an update no longer takes the card's place.
testers:
  - Any desktop OS: sculpt, wait for an autosave, end SculptForge from Task Manager or Force Quit; start it and close the
    window without answering the card; start again: the card is back, and Restore my work brings the sculpt.
  - Then choose Start fresh, quit and start again: no card.
---
tests/test_recovery_files.cpp and tests/recovery/check_recovery_card.py (the real app, Linux).
