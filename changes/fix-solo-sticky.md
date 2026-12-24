---
whats_new: **Solo stays on while you pick Parts**: the Part you pick becomes the solo one instead of Solo turning off. A **Solo: <Part>** label with an **Exit Solo** button sits at the top of the canvas while it is on, and **Alt+S** toggles Solo (rebindable, also in the command search).
tour: none (Solo existed; no slide changes)
fixed: Picking another Part while Solo is on (`part_select`, a click in the Parts list) now hands the solo to that Part instead of showing both. Duplicate, and appending a primitive or a one-object model, hand it to the new Part too; after a route that shows a second Part (a file with several objects, Linked Duplicate, Mirror Copy) the Solo label and Exit Solo stay while any Part is still hidden by Solo, and deleting the solo Part hands it to the next one (one undo brings back the Part before). New default key Alt+S for Solo (`part.solo`), shown in its tooltip and in the command search.
testers:
  - Any OS: Parts > Solo (or Alt+S) with three Parts, then click another Part in the list: only that Part is shown and Solo stays on.
  - Any OS: while Solo is on, the label "Solo: <Part>" with Exit Solo shows at the top of the canvas; Exit Solo brings back every Part that was shown before.
  - Any OS: Alt+S again leaves Solo; with Solo off, picking a Part shows it and leaves the rest alone.
---
Requested by wacom (a member) on Discord. Core: Document::soloOn(); part_select hands the solo over. App: App::drawSoloChip; part.solo gets Alt+S.
