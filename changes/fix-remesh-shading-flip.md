---
changed: A dense model's coarse view while the view moves no longer collapses to a few big flat facets when no coarse level fits the
  frame budget: it takes the finest level near the cheapest one instead of the coarsest. This is a possible cause of a model
  flickering between a coarse faceted look and the smooth one after Quad Remesh (reported by rand_gogh on Discord; tell us if it still flickers).
testers:
  - A figure with thin pieces (belts, visor, pads) and vertex paint, 1M triangles or more: Quad Remesh, then orbit slowly; the model keeps its shape while it moves and settles to the smooth look when you stop. Tell us if it still flickers.
---
Reviewers: the pick is Clusters.cpp coarsePickLevel (test coarse_level_pick_stays_near_the_cheapest_when_none_fits, sized to the member's frames).
The cause is a hypothesis from his frames (no project file, no repro): the coarsest level was picked whenever no level fit the budget.
