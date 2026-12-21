---
fixed: **Wireframe through a neighbouring Part**: with one Part pushed into another (a leg into a body), the buried end of its wireframe showed through the surface in perspective. Lines covered by any surface now stay hidden, near and far, with every lens. Thanks tysoares on Discord.
testers:
  - Any OS, perspective: append a capsule, push its top into a sphere, keep the capsule selected and turn Wire on (Shift+F); no grid shows on the sphere, at 24 and 135 mm, zoomed in and far out.
  - The same on a head from the front: no eye socket or lip lines drawn over the face, and the grid on the visible surface stays even while you orbit.
---
kWireVS moved perspective lines 50x the orthographic shift toward the eye (5-65 px of depth). Now 2x, plus 4 depth-buffer steps for far views. Orthographic unchanged. New view_wire_px / view_wire_leak values (tests/ui/wire_part_occlusion.sfui). coplanar_parts_invariant: one wire check expected lines to show through a layer ~2.5 px thick at the rod's tips; its limit is 150 now.
