---
fixed: **Fill Holes** no longer puts back a duplicate triangle for every loose triangle in a Part. A loose triangle (three open
  edges of its own) was "capped" with the same triangle turned round, so Find Problems then showed duplicate triangles, **Fix
  all** deleted them, Fill Holes made them again, and so on round and round on a scanned or generated model. Fill Holes now
  leaves a loose triangle alone and says so ("1 loose triangle left (a cap would only repeat it)"), and Find Problems >
  Holes > Fix reports the same ones as loose sheets or fins.
testers:
  - Open a model with loose single triangles (a generated or scanned mesh after deleting a masked area), run Find Problems > **Fix all**, then Tool > Geometry > **Fill Holes**, then Find Problems: no duplicate triangles come back, the status line names the loose triangles it left.
  - Fill Holes still closes the real holes (round holes, an open bottom) and Undo brings the Part back in one step.
tour: none (a fix)
---
Fill Holes found a loop of three open edges for each loose triangle and capped it with that triangle again.
