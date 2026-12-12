---
changed: **Edges**: one solid line per panel. Every shelf, tray and the Library now draws the same plain line on its edge toward the
  model; where two panels share an edge (a shelf and its tray, the top shelf and the Library), a small gap keeps their two
  halves apart. Click it to open or close the panel, drag it to resize, as before.
testers:
  - Desktop 1920x1080 and 1280x720: fold every shelf (Tab over each) and the Tool panel; each side edge shows two plain lines, the upper for the shelf and the lower for the tray, with a small gap between them. Click each: only its own panel comes back.
  - Library (comma): its edge is the same plain line; click it, it closes; click the right half of the top edge, it opens.
  - Android phone and tablet, dark and light: the lines look the same, finger-wide to tap and drag.
---
Owner 12-11 ("just make them all solid"): the lower/trailing half (tray, Library) drew 5-on/4-off dashes; it now draws solid like the
shelf half. Split position unchanged; the gap between halves is fixed (kEdgeHalfGap 12 x UI scale, never under 8 px; a short edge shortens the halves instead, artist-qa 12-11)
(unit test edges_touch_zones_*, UI query edge_gap_min_px in shelf_chips_slim).
