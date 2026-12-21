---
changed: **Calmer 2027 interface**: each control has one home, so the rows no longer repeat each other. **Calm layout** in Preferences turns this off for the full set.
added: **More space** (Shift+Tab): the panels glide away and one slim bar stays, with **Show panels** to bring them back. **View > Panels** switches each panel on its own.
added: **Benches always on screen**: a row at the end of the menu bar (after Help). The active Bench is an Ember pill with its name, the
  others are icons (name on hover), **+** makes a new one, right-click opens its menu, drag your own to reorder; Ctrl+number keys unchanged. The orange mode
  tag and the tool row's Sculpt / Paint pair go (the row says it). Below 1280 px, in More space and on a phone the row folds to the one pill with its list.
fixed: with every shelf hidden (Tab, or a saved layout) the 2027 interface showed no way back. A labeled **Show panels** tab now stays at the view's edge whenever a shelf is hidden, a Tool panel folded to its edge line gets a labeled **Tool** tab, and Tab opens a folded Tool panel together with the shelves.
removed: **redundant controls in the 2027 interface** (one home each; the menus and F3 keep every command): the second Library tile, the 1 2 3 layout chips (the Benches are the workspaces), the menu-row brush chip, the lone tool-row More with R (R sits beside X Y Z under More), Solo and the Mask overlay from the rail's View list. The long Parts section folds into labeled headers (Boolean, Array, Extract, Solidify, Panel strips, Project), one open at a time, the open one remembered.
testers:
  - Turn on Preferences > Experimental > 2027 preview: Tools, the bar, the slim right rail. Pick a brush from the bar's Brush tray; fold panels away and bring each back from its labeled tab.
  - Press Shift+Tab: everything glides away, the slim bar stays; click Show panels (or press Shift+Tab) and the panels come back where they were.
  - View > Panels: switch each panel off and on; try Calm layout off and the preview off (Classic is exactly as before).
  - Click a Bench in the menu bar row; right-click it; drag one of your own sideways. Press Tab twice: the Show panels tab is there; click it.
  - iPad / pen: every tab, bar control and tray tile is a 44 px target; Size, Intensity and Falloff (in More) drag and click.
---
Stacked on feat/ui-2027-s3 (glass blur): land s3 first, this branch adds the calm layout on top of it. Member asks folded in: Falloff beside Intensity
(one curve, in the dock) and fewer look-alike Clay brushes in view (the dock lists only the active family).
