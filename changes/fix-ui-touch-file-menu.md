---
whats_new: **File menu on phones and tablets**: the menu fits the screen with its sections as tabs, every row is finger-sized, Android's Back closes it, and **Save As** asks for a name and shows where the file goes. The brush row keeps readable names.
tour: none (a fix, no slide)
fixed: Phones and small tablets: the File menu (and every menu with sections) no longer starts past the left edge of the screen. Its
  sections are tabs above it, rows are 48 dp tall, and it stops above the brush row so a tap outside closes it.
fixed: Android: Back closes an open menu or list, then the cards, before it leaves the app. Before, it left the menu open and sent the
  app to the background.
fixed: Phones and iPad: **Save As** and every export ask for the file's name in a sheet at the top of the screen (the keyboard never
  covers it). It shows the folder, offers Replace when the name is taken, and Back or Cancel closes it. Before, it saved as
  "Untitled-<number>" without asking.
fixed: Phones: the bottom brush row keeps 72 dp tiles once it scrolls anyway, so names read in full instead of "Clay Bl...". The
  compact timeline drops its extra buttons on a narrow screen instead of drawing them over its step count (Hide stays).
fixed: Touch: a finger swipe on an open menu or the brush row scrolls it, even when it starts on a row or a tile, and fires nothing.
  Before, the row under the finger ran (a swipe from Save As opened an export) and a long menu scrolled only by its thin bar. A tap
  outside an open menu closes the menu and nothing else (it used to fold the brush row when it landed on the row's edge line).
changed: Phones and iPad: the File menu leaves out the desktop bridges (Blender, Maya, 3ds Max, ArtCraft, Bridge, Send to Unreal,
  Watch USD file, Render with, Capture from phone), and the iPad has no Quit row.
testers:
  - Android phone: open File. The whole menu is on screen with File | Script tabs on top. Tap a row: it hits the row you meant. Press Back: the menu closes and the app stays open.
  - Android phone or iPad: File > Save As. A name field shows at the top with the keyboard. Type a name and tap Save: the status says the name. Save As again with the same name: the button says Replace.
  - Phone held upright: the brush names in the bottom row read in full. Swipe the row to reach more brushes.
---
Reviewer notes: touch-only. Desktop changes only where a window is narrower than the menu (about 520 px), which a desktop window
cannot be at 100 %. The save name sheet is reached only through dialogs::saveFile's phone/iPad path, or in a UI test with
`save_name_sheet`.
