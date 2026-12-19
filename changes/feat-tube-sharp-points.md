---
whats_new: **Sharp or smooth, point by point**: in **Tool > Tube**, select points and press **Sharp corner** (or Shift+K, or right-click a dot) to make them corners on a smooth curve. The tube is mitred there, a clean bend with no pinch or twist. Sharp points show as square dots; press again for smooth. Thanks tysoares on Discord.
open: tube.sharp
tour: none (one more button in Tube; the Tube slide is unchanged)
added: **Tube and Curve: Sharp or Smooth per point** (Tool > Tube > **Sharp corner**, Shift+K, right-click a dot > Sharp corner, `tube_corner`): each control point is Smooth (the curve bends through it, as before) or Sharp (the curve is smooth up to it and leaves it in a new direction). The tube is mitred at a sharp point: its ring is the bisector of the two spans, stretched across the bend, so the width holds round the corner with no pinch or twist (round, square and the other profiles; rope and braid take the bisector without the stretch). Sharp points are square dots, smooth ones round. One undo step per toggle; saved in the project as an optional `sharp` list on the tube (older projects open unchanged, and an older SculptForge opens a project with corners as a smooth curve). Simplify, Fit Smooth and Resample keep the sharp points. Thanks tysoares on Discord.
testers:
  - Any OS: Tool > Tube, draw a curve with Draw > Points (click five points, Line: Smooth), then Draw Tube off. Click the middle dot (orange) and press Sharp corner: the dot turns square, the curve gets a corner there and the tube makes a clean mitred bend. Press again: smooth. Ctrl+Z each time steps back one toggle.
  - Right-click a dot: a menu with Sharp corner, Insert Point, Delete Point. Shift+K does the same from the keyboard. Select several dots with Shift+click and toggle them together.
  - Try the Square profile and Ribbon on a sharp point: the flat sides stay flat round the bend. Save, reopen: the square dots are still there.
---
Core: TubePoint::sharp (Mesh.h); tubeCenterline ends the spline at a sharp point (phantom neighbour = mirrored span, so the tangent
runs along the chord), puts a ring exactly on it with the bisector tangent and TubeSample::miter / miterDir; Builder::addRing
stretches that ring across the bend by 1 / cos(half the turn) (clamped to 5x). Only flagged points are mitred: the all-Straight line
(TubeShape::straight) sweeps as before, so saved polylines still match tubeMatchesMesh. Project: optional "sharp" index list in the
tube JSON, written only when a point is sharp (no format bump, like the other optional tube keys). tube_corner command (toggle or
explicit), tubeSimplify / tubeFit keep sharp points, tubeResample puts them back on the nearest new point.
App: Sharp corner action (Shift+K), square dots, right-click point menu (same arm/open path as the Forge Sphere menu).
