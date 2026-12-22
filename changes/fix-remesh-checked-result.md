---
fixed: **Quad Remesh** no longer hands over a torn mesh as if all were well. At a high Target without Symmetry (a
  2M-triangle head to 200,000 quads and more) the result could come out in thousands of loose pieces with open edges.
  Each result is now counted against the sculpt (loose pieces, holes the model doesn't have, folds, poles, distance); a
  torn Quad Remesh 2 result goes to the Legacy method and the better of the two stays. When both are torn the Part is
  left exactly as it was and the status line says what happened and what helps (Symmetry, or a lower Target). The Target
  itself is never changed for you. Under 50,000 quads a piece the better result is kept and the status line names any
  tears.
testers:
  - A head sculpt of about 2M triangles, Symmetry OFF: Tool > Remesh > Quad Remesh at 200,000 and at 400,000 quads. One
    whole mesh, no loose bits (Tool > Geometry > Find Problems), the status line says the legacy method stood in.
  - The same at 750,000 quads: either a whole mesh, or the Part is unchanged with a message that names Symmetry or a
    lower Target; Undo has no new step.
  - The same head with Symmetry on at 50,000 to 400,000 quads: the result and the time are as before.
---
Cause: Quad Remesh 2's map tears above ~100k-200k quads a piece; the tear test ran only for symmetric pieces, so a
"manifold but torn" result of a plain head was kept. Also: from 100,000 quads a piece a non-manifold first try goes to
Legacy at once (the two finer tries never came out whole there).
Numbers: PC run pending (the first run's check was too strict; rows will be added here before READY).
