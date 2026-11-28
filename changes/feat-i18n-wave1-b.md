---
whats_new: **French and German**: the whole interface in **Français** and **Deutsch**, from **Edit > Preferences > Interface > Language**; computers set to French or German start in it. A machine translation, native review welcome.
highlight: French and German interface
added: **French and German interface** (`src/app/I18nFrench.cpp`, `I18nGerman.cpp`): every interface string translated like Spanish and Japanese (machine translation, native review welcome); Preferences > Interface > Language lists them, the first start picks them from the system language (fr, fr-*, de, de-*), tool and brush names stay in English, tooltips address you as *vous* / *du*. The guide's Interface chapter says how to report a bad translation.
testers:
  - Edit > Preferences > Interface > Language > Français, then Deutsch: open the Tool, Brush, Stroke and Preferences panels; no "?" boxes, no text cut off at the tray edge.
  - French or German speakers: tell us which wording reads wrong (the language, the English text and the better wording).
---
Wave 1 of the interface languages (with Italian, Brazilian Portuguese, Russian and Korean). coverage.py reports 100% for both.
