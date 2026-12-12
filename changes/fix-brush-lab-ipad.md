---
fixed: **iPad: typing no longer makes panels open and close**: each letter typed in a text field (a Library
  search, a rename) restarted the on-screen keyboard and moved the whole screen, so the panels laid themselves out again with
  every key. The keyboard now stays up while you type, nothing moves, and a floating window whose field the keyboard would
  cover moves up just enough to stay in view.
fixed: **iPad: an Apple Pencil tap on a text field brings the keyboard** (it waited for handwriting that the field could not
  take).
changed: **iPad and Android: AI features hidden for now**: AI Brush, Generate 3D and Community brushes need a network
  connection these apps don't have yet, so they are hidden there instead of failing with "could not reach the service";
  **Preferences > AI** says so.
testers:
  - iPad: AI Brush is no longer on the shelves; Preferences > AI reads "AI features aren't available in this version of SculptForge yet."
  - iPad: rename a Part or search the Library with the on-screen keyboard: type a whole word; no panel opens or closes and
    the screen does not jump.
  - iPad with an Apple Pencil (needs a tester device check): tap a text field with the Pencil; the keyboard comes up.
  - Android tablet or phone: no AI Brush, Generate 3D or Community brushes; Preferences > AI says why.
---
