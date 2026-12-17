---
whats_new: **Search help**: type what you want in your own words ("make it smoother", "lost my model") at the top of the right-click menu or **Help**, and get the control, its key and the guide section, with **Show me** and **Do it**.
highlight: Search help, in your own words
tour: none (a search box in the right-click menu and the Help menu; the first-run note says "Lost? Right-click and search")
added: **Search help** at the top of the right-click QuickMenu and of **Help** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>/</kbd>): plain words
  ("undo", "smaller brush", "make a hole", "export for 3D print", "lost my model") find menu items and commands, brushes and
  tools, their keys in the active key style, and the guide's sections. Up to eight answers, each with where it lives, its
  key, **Show me** (opens the panel and flashes the control), **Do it** (harmless one-step commands only) and **Open guide**.
  Works offline, in all ten languages (it also matches the English names); the console command `help_search query=...`
  returns the same rows as text.
testers:
  - Right-click the model: the box is at the top with the cursor in it. Type "make it smoother", press Down, Enter.
  - Help menu > Search help (or Ctrl+Shift+/): type "lost my model"; Show me opens the Parts or View panel and flashes the control.
  - iPad / phone: tap the box; the menu moves up so the keyboard does not cover it.
  - Type nonsense: it says what to try and lists Move, Smooth, Undo, Save and Orbit / Zoom.
---
Provider hook for later search sources: src/app/HelpSearch.h (HelpSearchProvider, setFooter). No network or AI call.
