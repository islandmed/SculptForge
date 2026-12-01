---
whats_new: **Custom colours** (**Edit > Preferences > Interface > Look**): pick an accent, a panel and a text colour of your own, in any look and either layout, with a warning when they fall below WCAG AA contrast.
highlight: Custom interface colours
added: **Custom colours** (Preferences > Interface > Look): an accent, a panel background and a text colour of your own in place of the look's scheme, in every look (Classic included) and both layouts. The shelves, buttons, borders and hovers are worked out from the panel and the text. A contrast check warns when text on the panel is below WCAG AA (4.5:1) or the accent below 3:1, and changes nothing. **Reset colours** returns to Neutral's three. Saved in the preferences (`look.custom` in ui.json); the `ui_look` command takes `custom`, `accent`, `panel` and `text`.
testers:
  - Any OS: Edit > Preferences > Interface > Look > tick Custom colours, click each swatch and pick a colour; the interface follows at once, in Forge Terminal and in Classic.
  - Pick a text colour close to the panel's (a mid grey on dark grey): the warning appears under the swatches; Reset colours clears it.
  - Restart: the colours and the tick are kept; untick, and the look's own colours return.
---
Clean-room: the three-colour derivation is our own (mixes from the panel and text, as the Omarchy reader does); nothing from another app.
