---
changed: **2027 preview, calmer** (Preferences > Experimental > 2027 preview): one home for each control. The Stroke Dock now holds the
  family's brushes, the Library, the stroke / alpha / material looks, Add / Sub, X / Y / Z, Size, Intensity and Falloff; the top row, the left
  rail and the brush row no longer repeat them (the left rail and the brush row fold, each with its grabber and a View > Panels entry; the
  History strip waits as its labeled tab). The right rail keeps Undo, Redo, Frame and the camera buttons; the view toggles share one View button.
  **Calm layout** (same page) turns it off for the full set.
added: **More space** (Shift+Tab, View > Show all panels): every panel, rail, the View Figure, the axes gizmo and History glide away and the
  dock becomes one bottom pill (brush, Add / Sub, X, Size, Intensity, Falloff, **Show panels**). **View > Panels** switches the Tool Shelf, the
  Stroke Dock, the four shelves, View Figure, Axes gizmo and History each on its own; every folded panel keeps a labeled pill or tab.
  Folds glide in about 180 ms.
added: **Benches always on screen** in the 2027 layout: a row at the end of the menu bar (after Help). The active Bench is an Ember pill with its name, the
  others are icons (name on hover), **+** makes a new one, right-click opens its menu, drag your own to reorder; Ctrl+number keys unchanged. The orange mode
  tag and the tool row's Sculpt / Paint pair go (the row says it). Below 1280 px, in More space and on a phone the row folds to the one pill with its list.
fixed: with every shelf hidden (Tab, or a saved layout) the 2027 preview showed no way back. A labeled **Show panels** tab now stays at the view's edge whenever a shelf is hidden, a Tool panel folded to its edge line gets a labeled **Tool** tab, and Tab opens a folded Tool panel together with the shelves.
removed: **redundant controls in the 2027 layout** (one home each; the menus and F3 keep every command): the second Library tile, the 1 2 3 layout chips (the Benches are the workspaces), the menu-row brush chip, the lone tool-row More with R (R sits beside X Y Z in the dock), Solo and the Mask overlay from the rail's View list. The long Parts section folds into labeled headers (Boolean, Array, Extract, Solidify, Panel strips, Project), one open at a time, the open one remembered.
testers:
  - Turn on Preferences > Experimental > 2027 preview: the Tool Shelf, the Stroke Dock with the brush tiles, the slim right rail. Pick a brush from the dock; click the Hide buttons and the labeled pills.
  - Press Shift+Tab: everything glides away, one pill stays at the bottom; click Show panels (or press Shift+Tab) and the panels come back where they were.
  - View > Panels: switch each panel off and on; try Calm layout off and the preview off (Classic is exactly as before).
  - Click a Bench in the menu bar row; right-click it; drag one of your own sideways. Press Tab twice: the Show panels tab is there; click it.
  - iPad / pen: every pill and the dock tiles are 44 px targets; Size, Intensity and Falloff drag and click.
---
Stacked on feat/ui-2027-s3 (glass blur): land s3 first, this branch adds the calm layout on top of it. Member asks folded in: Falloff beside Intensity
(one curve, in the dock) and fewer look-alike Clay brushes in view (the dock lists only the active family).
