---
changed: **Quick tour** and the welcome's Quick tour button have a new look: the picture is larger with a glowing ring on the panel each stop is about and the rest softly dimmed, a bigger title, progress dots, round buttons (Show me is the one filled button) and a short fade between stops (instant with Reduce motion). On a phone the buttons are a finger tall in one full-width row.
tour: none (look only)
testers:
  - Help > Quick tour: each stop with a picture has a ring on the panel it explains; the dots follow Back and Next; the tour in Preferences > Interface > Look > Pop-up colours "Plain" still reads well.
  - A phone: Show me on a full-width row with Back and Next under it, all at least 44 px tall; the dots sit above them when there is room, else only the "n / 12" counter shows.
  - Preferences > Interface > Reduce motion: stops change with no fade.
---
Look only: slide text, ids and pictures are quick-tour-pass's. The accent is `kTourRole` in QuickTour.cpp (Role::New makes the tour orange).
