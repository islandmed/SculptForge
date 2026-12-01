---
whats_new: **Stored Masks** (**Tool > Stored Masks**, after Viewport Look): keep masks by name, load them back with Replace, Union, Intersect or Subtract, merge several into one, flatten soft edges, reorder, delete or wipe them. Pick several with Ctrl+click or Shift+click. They are saved in the project and kept apart from face groups.
highlight: Stored masks: keep, merge and reorder
added: **Stored Masks** (Tool > Stored Masks): a small list of the Part's masks. Store keeps just the mask, Restore loads it (Replace, Union, Intersect or Subtract), Merge makes a new mask from the picked ones (the larger value at every vertex), Flatten makes soft edges hard, Up and Down reorder, Delete and Wipe All remove. Ctrl+click and Shift+click pick several. It is the Selection Sets list narrowed to masks, so the masks are saved in the project, work at any subdivision level and never touch face groups.
added: **Selection Sets** (Tool > Selection Sets) take several picks too, and gain Merge, Flatten, Up, Down and Wipe All. New commands `selection_set_move`, `selection_set_merge`, `selection_set_flatten` and `selection_set_wipe` for scripts, the CLI and MCP.
testers:
  - Any OS: sculpt a mask, Tool > Stored Masks > Store; mask something else, Store again; Ctrl+click both, Merge: the new mask is the union of the two. Restore it with Replace.
  - Any OS: Flatten a soft-edged stored mask, restore it: the edge is hard. Up / Down change the order; save and reopen the project, the order and masks are still there.
---
Extends Selection Sets (core/SelectionSets.*): reorder, merge = max, flatten, wipe, multiselect; Stored Masks is a mask-only view of the same list (PanelSelectionSets.cpp).
