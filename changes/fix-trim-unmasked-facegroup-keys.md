---
whats_new: **Trim Unmasked**: one button in **Tool > Cut** keeps what you masked and trims everything else away, with nothing to set. **Ctrl+W** (Group from Mask) now tells you why when there is nothing it can group instead of doing nothing.
tour: none (a button in an existing panel, no slide)
added: **Trim Unmasked** (Tool > Cut, also in Search): keeps the masked triangles (corners averaging above 50%, a quad whole) and deletes the rest of the visible Part in one undoable step; hidden triangles stay and the mask is cleared on what is left. Grayed out, with a hint, while nothing is masked. Script and macro command `trim_unmasked`. Asked for by rand_gogh on Discord.
fixed: **Ctrl+W** on a mask lighter than 50% everywhere (a heavily blurred edge, a faint stroke) did nothing and said nothing; it now says the mask is too light and how to fix it, or that the masked part is hidden, and never merges the Part into one group. Reported by rand_gogh on Discord.
testers:
  - Any OS: New sphere, mask half of it (Ctrl+drag), Tool > Cut > Trim Unmasked: only the masked half stays and the mask is gone. Ctrl+Z brings the other half back. With nothing masked the button is grayed and the hint says to mask first.
  - Any OS: Mask a patch, press Tool > Masking > Blur Mask many times until it is faint, then Ctrl+W: the status line and a note over the view say the mask is too light; no group appears and the Part does not turn into one group. Mask a patch, hide it, Ctrl+W: it says the masked part is hidden.
---
Core: trim_unmasked in core/FaceGroups.cpp (trianglesFromMask, extractTriangles). App: App::groupMasked checks trianglesFromMask, not any mask above 0, and
says whether the mask is too light or only on hidden triangles.
Tests: tests/ui/facegroup_ctrl_w_repeat.sfui (50 presses, generated lines), tests/ui/trim_unmasked.sfui, test_parts.cpp.
Not reproduced from a file: the member's own steps were not available; the Ctrl+W cause (0 versus 50% rule) was found by reading the path.
Input.cpp groupMasked is shared with the Ctrl+W re-roll.
