---
tour: none (a fix, no slide)
fixed: **Welcome back** in the iPad and Android store versions: after a crash, the recovery card now works while the membership
  screen is up. **Restore my work** loads the sculpt for **Save As...** and export, **Later** keeps it for next time, and the
  autosave is not deleted or written over until your membership is back.
testers:
  - iPad or Android store version without a membership, after a crash with unsaved work: the card shows in front of the
    membership screen; Later, then Your last autosave brings it back; Restore my work, then Save As.
  - iPad (only checked by reading the code so far): with that card up, switch to another app and back, then close the app
    from the app switcher and open it again: the card shows again, and the work is still there after Restore my work.
---
The gate's pop-up closed the card as soon as it opened. tests/ui/store/recover_*.sfui and
tests/store_build/check_recovery_under_gate.py (store billing builds).
