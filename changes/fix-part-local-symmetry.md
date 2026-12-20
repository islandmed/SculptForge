---
whats_new: **Pose a Mirror Copy apart**: with **Follow** ticked the Gizmo moves, turns or scales one copy and its twin goes mirrored, live. Untick **Follow** under **Tool > Parts > Mirrors** and the copy and its Part move and turn each on their own, so the two ears can be posed differently. Strokes still change both, and **Symmetry > Local** still mirrors about the Part's own centre and axes. **Re-mirror** snaps the copy back.
tour: none (a Parts checkbox, no slide)
added: **Mirror Copy twin follows the Gizmo, or is posed apart**: with Follow ticked (the default) a Gizmo move, turn or scale of one copy moves its twin mirrored, live while you drag, as one undo step (Esc puts both back).  Untick **Follow** (Tool > Parts, `part_mirror_follow follow=false`) and the copy and its Part are moved and turned each on their own while they stay one mesh, so a stroke on either shows on both. With **Symmetry > Local** every stroke still mirrors about the Part's own centre and axes, on either Part, for every brush, after a save and reopen. **Re-mirror** (`part_mirror_follow follow=true`) snaps the copy back to the mirrored place and follows again. One undo step each; projects keep it (an older version opens the pair following). Thanks tysoares on Discord.
member_request: true
testers:
  - Any OS: sculpt an ear, Tool > Parts > Mirror Copy > X. Untick Follow, then drag and turn the copy with the Gizmo: the other ear stays put. Stroke on either ear with Symmetry X + Local: both ears change, and each stroke is mirrored about the ear's own centre. Click Re-mirror: the copy snaps back and follows again. Ctrl+Z walks it back.
  - Save and reopen a project with the copy posed apart: still apart, strokes still symmetric. Try mouse and pen strokes on the turned copy.
---
Follow-up to Mirror Copy (0.16.17): the copy can now be posed apart, and Local symmetry is checked with every brush.
