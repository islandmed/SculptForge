---
changed: **Interface library updated** (Dear ImGui 1.91.9 to 1.93.1, #247): text is now drawn from fonts baked on demand at the size
  and screen density in use, so the font atlas stays small at any UI scale and on high-density screens, and typed text in
  any script loads its glyphs without rebuilding the interface. Nothing in the layout or the controls changes.
tour: none (library update, no control changes)
testers:
  - Light look (Preferences > Interface > 2027, light; or light Custom colours): ticked check boxes are readable, and the text cursor shows in a text field.
  - Android or any touch screen: drag a slider slowly with a finger and with a pen (it must follow, never open a menu); double-tap a slider and type a number; tap Close and the X on the Welcome window.
  - Windows or macOS at 150 % and 200 % scaling (or a Retina screen): text and icons are as sharp as before in the shelves, the trays, the Welcome window and a Preferences window; no icon is replaced by a letter.
  - Any OS: Preferences > Language > Chinese, Japanese, Korean, Russian: labels and wrapped help texts look as before; name a Part with a character from another script (an emoji or an accented name): it shows, not a question mark.
---
