---
whats_new: **Back to my layout**: turning the 2027 preview off, or pressing **Back to my layout** (the chip beside History over the 3D view; on a phone in More; Preferences > Experimental, Preferences > Saving & Layouts), puts your layout back exactly as it was, and your saved layout was never touched.
tour: none (a fix, no slide)
fixed: **2027 preview**: trying it could replace your saved Classic layout (custom shelves, My Panel, panel sizes) with the preview's, so turning the preview off and **Restore my saved layout** gave a standard layout. The preview now keeps your layout, your saved layout and where every window was, exactly, and puts all of it back when it goes off, also after a restart. **Save my layout** and **Restore my saved layout** inside the preview use a slot of its own. **Undo last reset** no longer puts a Classic backup into the preview's layout or the other way round.
added: **Back to my layout**: a labeled chip beside History while the 2027 look is on (on a phone in More), also in Preferences > Experimental, Preferences > Saving & Layouts and Search (F3).
member_request: true
testers:
  - macOS (Retina) or any OS: customize Classic (move a tray, put buttons in My Panel), Preferences > Saving & Layouts > Save my layout. Preferences > Experimental > 2027 preview on, move things, off: the layout is exactly yours; Restore my saved layout returns the same one.
  - With the preview on, press Back to my layout (pill at the top of the 3D view): same result. Quit and start again with the preview on, then Back to my layout: same result.
  - Undo last reset after trying the preview: your Classic layout, never the preview's.
---
Reviewers: root cause was setShellLayout() running relayout() over the layout in use AND the saved layout (storedLayout_): relayout keeps only
trays/console/Library, so custom shelves and My Panel were dropped from the saved layout when the preview turned on, and the "off" relayout
could not bring them back. Now the preview snapshots (layout, saved layout + time, ImGui ini) to ui.preview-before.json (and memory) before
touching anything and restores that; the saved-layout slot is empty/own while the preview is on. Reset backups carry a preview2027 tag.
Layouts already damaged by 0.16.17 are not recoverable by code; ui.prev.json / ui.prev2.json in the settings folder may still hold the old saved layout.
Touches Ui2027.cpp, Config.cpp, Shell.cpp (3 lines), App.h (same hub files as other ui:shell-2027 work).
