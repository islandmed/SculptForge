---
fixed: **Dynamic** with Smooth: a neck smoothed down to nothing now comes apart into two clean, closed pieces with Symmetry on
  too (X, Y, Z and radial), on the centre line or off it. Before, only Symmetry off cut it; with X on, the parts stayed
  joined by a long hair-thin strand however long you smoothed. Thanks tpqz.draw on Discord.
tour: none (a fix, no new control)
testers:
  - Add a Cylinder, make it long, turn Dynamic on with X symmetry (the default), and Smooth across the middle at Intensity 100
    with a brush wider than the cylinder: it splits into two rounded pieces with no strand between them. Tool > Geometry >
    Find Problems finds nothing. Ctrl+Z brings the whole cylinder back.
  - Same with Y, with Z, and with radial symmetry round the cylinder.
  - Stroke up and down along the neck instead of across it, long strokes and single ones: both ends come out rounded, no
    whisker or thorn on either.
  - Two arms with X on: thin one arm through; the other comes off with it.
  - A thin claw or finger: one light Smooth tap with a big brush leaves it whole, tip and all.
---
Dyntopo's cutNecks returned at once with any mirror map. Now each neck is planned with its symmetric copies (copies that share
triangles are one neck), whole strands are taken, and a cut needs two solid bodies: a thin spike with a free
end (a claw, a finger) is somebody's detail and is never cut off. Each end is trimmed back to where the form is solid, then evened with its mirror image. Not cut, as before: a neck between two
sides that both have more than 200,000 triangles; a ring worn through at one spot (one body, not two: a thin link can stay).
