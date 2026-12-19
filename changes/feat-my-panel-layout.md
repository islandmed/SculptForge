---
whats_new: **My Panel** can lay its buttons out freely (**Settings > Layout > Free grid**: a button in any cell, gaps stay), is resizable however it opens, and can open as a popup at the cursor (**Settings > The key opens it as > A popup**) that closes after a click, like the Quick Menu (Space). It also takes a drag onto a window of its own again, and a right-click on a button lists **Remove from My Panel** once.
highlight: My Panel: free button placement, resizable, popup mode
tour: none (settings of an existing panel, no slide)
member_request: true
added: **My Panel > Settings** (a button under the panel): **Layout** Stacked (as before) or **Free grid** (drop a button on any cell with Alt, leave gaps, a section or control takes a row, **Button width** Narrow/Medium/Wide, **Close gaps**), and **The key opens it as** A window or **A popup** (at the cursor like the Quick Menu (Space): held, it closes when the key is let go; tapped, it closes after a click on a button, a click outside or Esc). Saved with the layout; panels saved before load as they were. Thanks tysoares on Discord.
added: **My Panel on its key** is a window you can resize by its edges, in every case (it was fixed at 300 px wide, and its own window was resizable only when undocked). The size is kept with the layout; with none kept it still fits what it holds. The key brings up My Panel's own window when it is undocked.
fixed: **My Panel** in a window of its own did not take a button dragged onto it from the main window: by the time the drag ended the main window had lost track of the pointer. It takes the drop where you let go now.
fixed: **My Panel**: a right-click on a button or a section title listed **Remove from My Panel** once for every entry in the panel (and removed the first, not the one clicked). One entry, the right one.
fixed: **My Panel** holding a script's panel: the panel's controls are now scoped by their place in it, so two scripts' panels with same-named buttons, sliders or check boxes (a preset called "0" in both) never share an ID, and the panel no longer drew the whole **Python scripts** list under itself. (A member saw SculptForge freeze when a second script added its panel to My Panel; I could not reproduce a freeze in this version, the clash is covered by a test.)
testers:
  - Edit > My Panel..., Alt+drag a few buttons in, right-click one: a single "Remove from My Panel", and it removes that button.
  - My Panel in a window of its own (its tray icon > Open in its own window): Alt+drag a button from the main window onto it, let go: it is added.
  - Settings > Free grid: Alt+drag a button to an empty cell, then to another row: it stays there, with gaps. Close gaps tidies the rows. Narrow/Wide changes the cell width.
  - Settings > The key opens it as > A popup: hold F4 and let go (it closes); tap F4 and press a button in it (it closes and runs); tap F4 and click outside, or press Esc.
  - Two scripts that each add a panel with a button, slider and check box named the same to My Panel (sf.ui.place(id, "my_panel")): both panels show their own controls and nothing hangs.
  - F4 with the default window: drag its edge, close it, open it again: same size.
---
For reviewers. UiLayout gained myPanelFree / myPanelCell / myPanelPopup / myPanelW,H / myPanelCells (all written only when not default,
so old files round-trip byte for byte); grid placement is pure logic in UiLayout.cpp (tests/test_shell_layout.cpp my_panel_free_grid).
The own-window drop is pointerOverPanelWindow (test my_panel_window_drop_pointer); the right-click duplicates were one popup id for
every entry. The flicker report: see REPORT.md.
