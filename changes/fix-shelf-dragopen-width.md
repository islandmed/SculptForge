---
whats_new: **Panels**: pulling a folded shelf, tray or the Library open with a drag brings it back at the size it had, as a click on its edge line does.
tour: none (a bug fix, no slide)
fixed: Pulling a folded panel open by its edge line could open it wider than it was before the fold (the left shelf at its widest wherever
  the pull ended) while a click brought it back at its own size. A pull now opens it at the size it had; pull again from the open edge to resize it.
testers:
  - Any OS: fold the left shelf, pull its edge line open with a long drag; it is as wide as before the fold. Same for the Tool tray and the Library.
---
Follow-up to the fold/open size fix for #278 (a separate branch). artist-qa found it: left shelf 88 -> 168 on a long pull.
