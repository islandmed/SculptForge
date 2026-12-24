---
fixed: **Quad Remesh** no longer hands over a torn mesh as if all were well. At a high Target without Symmetry (a
  2M-triangle head to 200,000 quads and more) the result could come out in thousands of loose pieces with open edges.
  Each result is now counted against the sculpt (loose pieces, holes the model doesn't have, folds, poles, distance); a
  torn Quad Remesh 2 result goes to the Legacy method and the better of the two stays. When both are torn the Part is
  left exactly as it was and the Remesh panel says, in full under the Quad Remesh button, what happened and what helps
  (Symmetry, or a lower Target); it stays there until the next remesh. A small hole in
  both results is closed as before, and a result that only lost one thin tip or strand is handed over and a line
  under the Quad Remesh button says so, until the next remesh or Undo. The same goes for a small nick
  in the open edge of a model with an opening (a head's neck): handed over, and the line says to look along the rim. The Target itself is never changed for you. A whole result with far too many poles is redone the same way and the one with fewer
  poles stays. Under 50,000 quads a piece the result and the time are as before; the status line names loose pieces or
  leftover open edges if there are any. Where a result is redone, the remesh takes about the time of both methods.
testers:
  - A head sculpt of about 2M triangles, Symmetry OFF: Tool > Remesh > Quad Remesh at 200,000 quads, and at 400,000 (the 200% button). One
    whole mesh, no loose bits (Tool > Geometry > Find Problems), the status line says the legacy method stood in.
  - The same with the 100% button (about 2M quads): either a whole mesh, or the Part is unchanged and a red message
    under the Quad Remesh button names Symmetry or a Target of 200,000 or less, readable without hovering; Undo has no
    new step.
  - Any model at 30,000 to 40,000 quads: the result and the time are as before.
---
Cause: Quad Remesh 2's map tears above ~100k-200k quads a piece; the tear test ran only for symmetric pieces, so a
"manifold but torn" result of a plain head was kept. Also: above 100,000 quads a piece a non-manifold first try goes to
Legacy at once (the two finer tries never came out whole there).
Numbers (PC, 6 threads, one run each, the PC shared with another job so times are rough; counts are by the check):
| Input -> Target | Quad Remesh 2's result | Kept | Time |
|---|---|---|---|
| head 2.16M -> 100k | 33 stray open edges, 10,128 poles | Legacy, whole | 61 s |
| head 2.16M -> 200k | 74 loose pieces, 644 stray open edges | Legacy, whole | 126 s |
| head 2.16M -> 400k | 11,449 loose pieces | Legacy, whole | 163 s |
| head 2.16M -> 750k | 11,605 loose pieces | nothing: Legacy torn too (317 loose pieces), Part unchanged | - |
| bust 2.7M -> 200k / 400k | 58 / 11,218 loose pieces | Legacy, whole | 102 / 120 s |
| head 2.16M, Symmetry -> 200k | 1 loose piece, 23 stray open edges | Legacy, whole | 42 s |
| body 1.7M -> 200k | 16 loose pieces, 492 stray open edges | Legacy, whole | 72 s |
| body 1.7M, Symmetry -> 400k / 750k | 24 / 5,410 loose pieces | Legacy, whole | 56 / 59 s |
| bumpy sphere 2M -> 200k | whole, 23,479 poles | Legacy, 2,084 poles | 27 s |
| bumpy sphere 2M -> 400k, 5M -> 1M | 350 / 18,257 loose pieces | Legacy, whole | 37 / 108 s |
| head 2.16M -> 30k, bust 2.7M -> 40k | as before | as before | 21 / 30 s |
Every kept result: 0 new open edges. Two real bug-report sculpts (about 210k triangles each, laptop): 30k as before
(3 s); 100k and 200k redone with Legacy, whole (12-13 s and 23 s). No dense (1M+) member sculpt was tested; the dense
rows are starter and generated models.
Thin parts, main against this branch (PC, one run each; the branch's times ran beside other jobs):
| Input -> Target | main | this branch |
|---|---|---|
| thin horn 2M -> 20k | 20,869 quads, 88 s | the same mesh, 123 s |
| thin horn 2M -> 60k | handed over torn: 21 loose pieces, 36 non-manifold edges, 834 folded quads, 615 s | refused (both methods tear), Part unchanged |
| thin horn 2M -> 100k | handed over torn: 52 loose pieces, 104 non-manifold edges, 2,010 folded quads, 430 s | refused (both methods tear), Part unchanged, after about 500 s |
| hand 839k -> 60k | 59,694 quads, 11 s | the same mesh, 19 s |
| hand 839k -> 100k | 98,300 quads, 11 s | the same mesh, 20 s |
The horn is refused for its loose pieces, not for distance: a result is refused only for loose pieces, non-manifold
edges, folds, or when more than 1 in 1,000 sculpt points lie over 6 quad edges away. A few stray open edges (a small
hole) are capped as before, and one far spot alone (a lost thin tip) is handed over and named under the Quad Remesh button; both
have a test that damages the two results on purpose. A notch that runs into the model's own open rim is no hole of
its own, so nothing caps it: a 2.16M head with two strokes at 60k comes out with one (10 edges, in the neck's rim; main
hands over the same mesh without a word). It is handed over and named under the button and in the status line; a clean
rim says nothing (tested both ways). The same remark covers a thin gap in the outermost row of quads that touches the
rim in a point: too near the model's opening to count as a new hole (seen on Windows in the open test model). Still open: the horn waits minutes before its refusal.
