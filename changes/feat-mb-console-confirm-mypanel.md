---
whats_new: **Console copy, fewer pop-ups, named My Panel entries**: click or drag over console lines and use **Copy selection** (or Ctrl+C), or **Copy all**; the Delete Part and Merge pop-ups have **Don't ask again until I quit**, with **Edit > Preferences > Interface** to turn the asking off or on; My Panel's right-click entry names the item (**Remove Create cube from My Panel**).
member_request: true
tour: none (console buttons, a Preferences switch and a menu label; no slide)
added: |
  **Console copy** (thanks to a member on Discord): the log's lines can be selected (click, drag, Shift+click) and
  **Copy selection** / Ctrl+C put them on the clipboard; **Copy all** copies the whole log, errors and warnings included.
  Both are also in Search (F3).
  **Don't ask again until I quit** (thanks to a member on Discord) in the Delete Part, Merge Down, Merge Visible and Cancel Pose pop-ups
  skips that confirmation for the session; Cancel never switches it off. **Edit > Preferences > Interface** has
  **Ask before deleting a Part or discarding a pose** and **Ask before merging Parts** to turn each off for good or back on.
changed: |
  My Panel's right-click entry now names the item it removes (thanks to a member on Discord), such as **Remove Create cube from My Panel**.
testers:
  - Console (backtick): run a few commands and a wrong one; Copy all, paste elsewhere: every line and the error are there. Drag over two lines, Copy selection (or Ctrl+C): only those.
  - Tool > Parts: Delete..., tick Don't ask again until I quit, Delete; the next Delete goes straight through and Ctrl+Z brings the Part back. Restart: it asks again. Edit > Preferences > Interface: untick Ask before merging Parts, Merge down no longer asks.
  - My Panel: right-click a button, a section title and a control: each entry reads Remove <its name> from My Panel.
---
Overlaps: tys-mypanel-flicker (My Panel). The one-Remove-entry fix (0.16.17) is kept; only its label changed.
