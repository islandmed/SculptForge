---
whats_new: **Hide any shelf, any combination**: <kbd>Tab</kbd> over a shelf hides that shelf, and over another hides that one too. A small tab on the canvas edge brings each back on its own (click or tap it), as do the four shelf boxes in **Edit > Preferences > Saving & Layouts**.
highlight: Hide and show each shelf on its own
added: **Each shelf on its own** (#169, ebarranco on Discord): Tab over a shelf hides that shelf alone, and Tab over a second one hides that too, so any combination of the four can be closed (they are saved with the layout). A small tab sits on the canvas edge where each hidden shelf was: click or tap it, or press Tab over it, to bring just that shelf back; pen and touch need no keyboard. **Edit > Preferences > Saving & Layouts** has a Shelves checkbox for each one (also bindable to a key in Preferences > Hotkeys). Tab over the canvas is as before: it brings back what was hidden, or hides all the shelves and trays.
testers:
  - Any OS, mouse: Tab over the top, then the bottom, then the right shelf (all three gone, a small tab on each canvas edge). Click one tab: only that shelf returns. Tab over another tab: it returns too. Tab over the canvas brings back the rest.
  - Tablet or pen with no keyboard: tap a tab on the canvas edge; the shelf returns. The tab does not start a stroke.
  - Both layouts (Classic and SculptForge); quit and reopen: the hidden shelves are still hidden.
---
Reviewer notes: shell layout + one overlay window (App::drawShelfHandles); geometry in ShellGeometry::shelfHandle (tests/test_shell_layout.cpp), flow in tests/ui/tab_shelf_combo.sfui (1440 + 2880). No stroke/brush code, no bench.
