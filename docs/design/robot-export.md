# Robot export (design, 2026-12-15)

Sculpt a robot out of Parts, give it joints, check that it moves, and export it so a simulator loads it unchanged.
One release. Everything below reuses what the app already has: Parts and folders, each Part's local axes
(`PartFrame`: origin + axes), the transform gizmo, `meshVolume`, decimate, mesh check + Fill holes, the turntable and
still render, the USD writer. Scene units are already metres, so no unit guessing.

## 1. The flow

```
 Parts list            Robot panel (right bar, "Robot")                        viewport
 ┌──────────────┐     ┌──────────────────────────────────────────────┐
 │▣ base        │     │ Robot  ● 3 links · 2 joints · 3.30 kg   [Exit]│      ╭─ limit arc (amber) ─╮
 │▣ upper_arm   │     │ ┌ Links ─────────────────────────────────┐   │         ◜  ↻ hinge ring  ◝
 │▣ forearm     │     │ │ base       root  ABS 1.05  2.00 kg  ◆  │   │      ghost at -90°   ghost at +90°
 │  (folder) ▸  │     │ │ upper_arm  ↻ Hinge  -90..90°  0.80 kg  │   │             ╲   │   ╱
 └──────────────┘     │ │ forearm    ↻ Hinge -115..115° 0.50 kg  │   │              ╲  │  ╱
                      │ └────────────────────────────────────────┘   │               [part]
                      │ Joint: forearm                                │
                      │ [Hinge][Slider][Ball][Fixed]   [Place on seam]│
                      │ Limits  ◀──●━━━━━━━━━━━━━●──▶  -115° .. 115°  │
                      │ Sweep   ▶ Play all  ◀━━━━━●━━━━━━▶  (drag)    │
                      │ Material [ABS ▾] density 1.05 g/cm³           │
                      │ Collision [Hull ▾] pieces 3 (by face groups)  │
                      │ ┌ Will it simulate? ─────────────────── 5/6 ┐│
                      │ │ ✓ every link closed (watertight)          ││
                      │ │ ✓ masses > 0, inertia valid               ││
                      │ │ ✗ forearm hits base at -100°  [Set limit] ││
                      │ │ ✓ one root, no loops                      ││
                      │ └───────────────────────────────────────────┘│
                      │ [Export URDF] [Export MJCF] [Export USD]      │
                      └──────────────────────────────────────────────┘
```

1. **Links.** "Make robot" turns the visible Parts into links (a folder = one link, its Parts merged at export). The
   first Part is the root; dragging a Part onto another in the Robot list sets its parent (click to pick a parent
   works too). One root, no loops: the list is a tree, so a loop cannot be made.
2. **Joint placement.** A joint sits at the child Part's local axes, which the app already stores and draws.
   **Place on seam** (one click) finds where the two Parts meet (the ring of the child's surface within a small gap
   of the parent, through the existing BVH), puts the origin at its centre and the axis along its normal: a sculpted
   elbow gets a correct hinge without typing numbers. The transform gizmo then moves or turns it; Shift snaps to
   15° and to world axes.
3. **Types:** Hinge (with "Spins freely" = no limits), Slider (travel in mm), Ball (cone limit), Fixed.
4. **Limits** are edited three ways that stay in step: drag the two handles at the ends of the limit arc on the
   model, drag the range slider, or type. Effort and speed have defaults by material and are under "More".
5. **Mass and inertia from the sculpt.** Volume and the full inertia tensor of each closed link come from its
   triangles (divergence theorem, signed tetrahedra about the link's own origin), times a density picked from a
   short list (PLA, ABS, nylon, aluminium, steel, carbon fibre, foam) or typed. Mass can also be typed, which
   scales density. Shown live in kg.
6. **Collision.** Default per link: one convex hull of the decimated link. Face groups split it: paint a face group
   per piece (the tool sculptors already use) and each becomes its own hull, so a C-shaped gripper finger gets two
   pieces, not one filled block. Hulls draw as a translucent overlay ("Show collision").

## 2. Not budget: what makes it feel premium

- **Live joint gizmos on the model**: a ring for a hinge, an arrow track for a slider, a cone for a ball, a lock for
  fixed. The allowed range is a filled arc in the accent colour; the blocked part is grey. Big, solid, labelled
  ("forearm · Hinge"), never hover-only (ui-ux rule 1). Handles 44 pt for touch and pen, drawn smaller.
- **Ghosted limits:** the child Part drawn translucent at both ends of its range, so the reach reads at a glance.
- **Sweep (pose scrubber):** one slider moves every joint together through its range, or one joint alone; drag it
  or press Play for a looping sweep. Drag a Part in the viewport and it turns about its own joint only (no chain
  solving, so it is predictable). Posing is a preview of Part transforms only, never written into
  meshes; **Rest pose** (labelled, always on screen while posing) returns to the sculpted pose. Exit closes the
  panel's mode and comes back the same way (rule 2).
- **Self-hit highlight:** while sweeping, collision proxies are tested pairwise (BVH on the decimated hulls, not the
  full sculpt) and the touching areas glow red on both Parts. The checklist lists the first angle where each pair
  touches, with **Set limit here** as the fix.
- **"Will it simulate?" checklist**, each line with a one-click fix: closed mesh (Fill holes), positive mass and a
  valid inertia (fix by density or by closing), one root, no zero-length or parallel slider axis, limits lower <
  upper, no self-hit at rest (Separate: nudges the child out along the joint axis), collision pieces under the
  per-link cap (Decimate), names unique and file-safe (Rename). Export stays possible with warnings; a red line
  says what the simulator will do with it.
- **Presentation:** "Robot turntable" = the existing turntable while the Sweep plays, so the clip shows the robot
  moving, plus a still with the joint gizmos drawn as a clean overlay (for a portfolio or a pitch). Lit Sphere and
  the studio looks apply as usual.
- **Every input kind:** gizmo handles follow click AND drag; pen and touch drag the same handles; all edits are
  one undo step each (craft rule 9).

## 3. Export set and round trip

| Format | What is written | Checked with |
|---|---|---|
| URDF | `robot.urdf` + `meshes/<link>.stl` (visual) + `meshes/<link>_hull<N>.stl` (collision); revolute / continuous / prismatic / fixed; Ball = three revolute joints with tiny massless links, named so the reader merges them back | PyBullet (zlib licence) headless; MuJoCo reads URDF too |
| MJCF | `robot.xml`: nested bodies, root on a free joint (or welded, a toggle "Fixed base"), hinge / slide / ball, `range`, explicit `inertial` (full inertia), mesh assets | MuJoCo (Apache-2.0) headless |
| USD | `robot.usda` with UsdPhysics: ArticulationRoot, Revolute / Prismatic / Spherical / Fixed joints, MassAPI (mass, centre of mass, inertia), CollisionAPI + convex hull meshes; metersPerUnit 1, Z up | `usdchecker` from `usd-core`, as tools/export_check already does |

- Axis convention: the app is Y up; all three files are written Z up (the robotics convention), one rotation at
  export, tested both ways.
- Our own XML writers and a small bounded XML reader (no new dependency). Mesh paths are relative and must stay
  inside the export folder: the reader refuses `..`, absolute paths and URLs.
- **Round trip:** "Open robot" reads URDF and MJCF (the subset above: links, joints, limits, inertials, STL/OBJ
  meshes) into Parts with their joints. Exporting what was read gives the same joints, limits and masses.

## 4. Tests (no real robot needed)

| What | How | Where |
|---|---|---|
| Inertia, mass, centre of mass | Box, sphere, cylinder, an offset torus: analytic values within 1e-4; a sculpted sphere at 1M tris within 0.5 % | ctest unit (T0) |
| Axis + units | A hinge along app +Y comes out along file +Z; a 1 m Part is 1 m in each file | ctest unit (T0) |
| Writers | Golden structure tests: element counts, joint types, limits in radians (URDF/MJCF) and degrees (USD) | ctest unit (T0) |
| Round trip | write -> read -> compare joints, limits, masses, transforms to 1e-6 | ctest unit (T0) |
| Reader safety | Malformed XML, 10^6 links, cycles, deep nesting, `..`/absolute/URL mesh paths, huge numbers, NaN: refused with a message, never a crash; size and count caps | ctest + fuzz corpus (T0), parser review |
| Self-hit and sweep | Two boxes on a hinge: hit reported at the analytic angle ±1° | ctest unit (T0) |
| It really simulates | `tools/export_check/robot.py` (spike: `tools/robot_spike/check_robot.py`): load in MuJoCo and PyBullet headless, link/joint counts, total mass within 1 %, every moving joint limited, 1 s drop with no NaN, sweep stays in range, no self-hit at rest. 0.2 s per file, no GPU | CI job beside export_check (pip in a throwaway venv; CI only, never T0) |
| Corpus | A few permissively licensed robot descriptions (Apache-2.0 / BSD / MIT only, licence recorded per model) fetched in CI, read, re-exported, re-checked; never committed | CI weekly |
| UI | `.sfui` flow: three Parts, Make robot, Place on seam, drag a limit handle, sweep, export; shots at 1440 + 2880, dark + light, Normal + Compact, panel open and folded; touch_tap / pen_tap on the handles | UI tests (T1) |

Perf: export is offline and linear in triangles. The sweep tests decimated hulls (a few thousand triangles per link)
at the viewport's rate; gizmos and ghosts reuse existing draws. Nothing runs unless the Robot panel is open.

## 5. Scope

**First release:** Robot panel; links from Parts and folders; Hinge, Slider, Ball, Fixed; Place on seam; limit
arcs, ghosts, Sweep, self-hit highlight; mass and inertia from volume and density; hull collision split by face
groups; checklist with fixes; URDF + MJCF + USD Physics export; Open robot (URDF, MJCF); robot turntable; tests above.

**Later, in order:** SDF export (checked with `gz sdf` in CI); automatic convex decomposition; motors and sensors
(actuator ranges, cameras, IMU frames); a package layout for ROS; synthetic training renders (many lit, labelled
views); scan to twin (photo scan or splats -> Parts -> joints); soft gripper check. **Live link to a running
simulator** needs a port or IPC: not without the owner's approval (attack surface). Until then the file is the link.

## 6. Names and public wording

- Feature name: **Robot** (panel), **Robot export**, **Sweep**, **Place on seam**, **Will it simulate?**. Joint names:
  Hinge, Slider, Ball, Fixed.
- Formats and simulators are named only as what we write and test against: "Exports URDF, MJCF and USD Physics;
  tested by loading in MuJoCo and PyBullet." No comparisons with other tools, no "replaces CAD", no mesh-size ceiling
  figures, no personal names. Passes `tools/check_marks.py`.
