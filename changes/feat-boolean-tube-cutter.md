---
whats_new: **Cut with tube**: draw a tube along a surface, click Cut with tube, and the Part is shown carved by it. Drag the tube's points, thicken it or change its shape and the groove or channel follows; Make Boolean Mesh keeps the result.
added: **Tube**: Cut with tube (also `tube_cut`) makes a Tube Part a Boolean Subtract cutter of the Part it lies on, so the cut follows every edit of the tube; the tube stays editable (Result > Subtract still cuts once, as before).
member_request: true
testers:
  - Any OS: a sphere, then Tool > Tube, Result New Part, draw along its top, click Cut with tube: a groove appears; drag a point, the groove follows.
  - Any OS: Ctrl+drag a point to thicken the tube (the groove widens), move the whole tube with the gizmo, click Cut with tube again (the cut stops).
  - Any OS: Make Boolean Mesh after the cut: the new Part matches the view, Mesh Check finds no problems.
---
