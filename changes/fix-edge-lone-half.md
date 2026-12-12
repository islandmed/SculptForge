---
fixed: **Edges**: a panel alone on its edge now has a line along the whole edge, not half of it (the brushes shelf when the Library
  lives at the top, a side shelf with an empty tray). With the Timeline at the bottom (or the top) of the model, the line stays on
  the shelf's own edge under the Timeline and its tab instead of floating above them, and a click on the Timeline or its tab is
  still the Timeline's. (Reported by ebarranco)
testers:
  - Desktop 1920x1080, Menu size Large: Preferences > Interface > Timeline position: Bottom, then hide the Timeline strip with its arrow ("Timeline 0/0" tab). The brushes shelf's edge is one line along the whole bottom of the model, under the tab; click it: the shelf folds, its line stays whole on the new edge; click it again: it comes back. Click the tab: the Timeline opens.
  - Same with the strip shown and with Timeline position: Top of viewport; and Left-handed layout. Nothing is drawn over the model.
  - Android phone both ways up and a tablet: the same, with a finger.
---
computeEdges: a lone half takes the edge's whole span (halves(..., both)); the History band no longer moves the top/bottom line: the zone
goes around a narrow band (the tab) or stops short of a wide one (inD), and side zones stop short of a strip beside them. EdgeMetrics.bandX0/1
from App::timelineBandX0_/X1_ (strip or tab). Tests: edges_lone_half_and_history_strip (7 windows x lefty x fold x partners x 5 History
placements), edges_fixed_halves_and_absent_panels updated, ui edge_lone_half (+1920x1080: the report's setup), UI fields span_pct / off_edge_px.
