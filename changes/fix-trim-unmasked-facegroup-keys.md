---
whats_new: **Trim Unmasked**: one button in **Tool > Cut** keeps what you masked and trims everything else away, with nothing to set. **Ctrl+W** (Group from Mask) now tells you when the mask is too light to group instead of doing nothing, and the Face Group brush's **Shift+click** / **C** pick works every time, also when a press starts just beside the model.
tour: none (a button in an existing panel, no slide)
added: **Trim Unmasked** (Tool > Cut, also in Search): keeps the masked triangles (corners averaging above 50%, a quad whole) and deletes the rest of the visible Part in one undoable step; hidden triangles stay and the mask is cleared on what is left. Grayed out, with a hint, while nothing is masked. Script and macro command `trim_unmasked`. Asked for by rand_gogh on Discord.
fixed: **Ctrl+W** on a mask lighter than 50% everywhere (a heavily blurred edge, a faint stroke) did nothing and said nothing; it now says the mask is too light and how to fix it, and never merges the Part into one group. The **Face Group brush** sculpted with the brush that was picked before when a press began beside the model (Lock camera on) or on another Part (Alt+drag) and reached the surface, instead of picking (Shift) or painting a group; those presses now go through the same path as a press on the model. Reported by rand_gogh on Discord.
testers:
  - Any OS: New sphere, mask half of it (Ctrl+drag), Tool > Cut > Trim Unmasked: only the masked half stays and the mask is gone. Ctrl+Z brings the other half back. With nothing masked the button is grayed and the hint says to mask first.
  - Any OS: Mask a patch, press Tool > Masking > Blur Mask many times until it is faint, then Ctrl+W: the status line and a note over the view say the mask is too light; no group appears and the Part does not turn into one group.
  - Pen: Face Group brush, make two groups with strokes, then Shift+tap (side button set to Smooth, or the keyboard Shift) on each in turn 20 times, and press C over each: the picked group changes every time, with no new group and no sculpted dent.
  - Any OS: Tool > Cut Lock camera on (Shift+L), Face Group brush, Shift+drag from the background onto the model: it picks the group where the drag reaches the model and does not sculpt.
---
Core: trim_unmasked in core/FaceGroups.cpp (trianglesFromMask, extractTriangles). App: App::beginSurfaceStroke (PanelFaceGroupBrush.cpp) is the one door
for a press, the air stroke (Input.cpp) and the Part click (PanelParts.cpp); App::groupMasked checks trianglesFromMask, not any mask above 0.
Tests: tests/ui/facegroup_pick_repeat.sfui and facegroup_ctrl_w_repeat.sfui (50 presses each, generated lines), tests/ui/trim_unmasked.sfui, test_parts.cpp.
Not reproduced from a file: the member's own steps were not available, so the causes are the two found by reading the paths (Ctrl+W's 0 versus 50% rule, the
air-stroke and Part-click starts that skipped the Face group brush). Input.cpp groupMasked is shared with the Ctrl+W re-roll.
