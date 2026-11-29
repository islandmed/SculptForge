---
whats_new: **Russian and Korean**: **Edit > Preferences > Interface > Language** has two more languages, machine translations that native speakers are welcome to review. A computer set to Russian or Korean starts in them.
added: **Russian and Korean interface** (Edit > Preferences > Interface > Language, and the welcome's language row). Every menu, palette, shelf and message is translated (machine translation, native review welcome); names of tools and brushes stay in English. A Russian (ru) or Korean (ko) system language starts SculptForge in it on the first start. The command palette finds a command by its Russian or Korean name. Cyrillic comes from the bundled UI font; Korean uses a small Hangul subset of Noto Sans CJK KR (SIL OFL).
testers:
  - Edit > Preferences > Interface > Language > Русский, then 한국어: menus, Tool panel, Preferences and the welcome read well, no "?" boxes, no text cut off in the trays (Russian labels run long).
  - Anyone who speaks them: tell us in #testers on Discord which labels read wrong.
---
One I18n<Lang>.cpp each, registered in I18n.cpp. Russian counts are worded without plural agreement (the layer has no plural forms). The KR subset is made by tools/i18n/subset_cjk_font.py.
