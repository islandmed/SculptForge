# Lesson 2: Block out, then remesh

![A sphere pulled into a creature head and remeshed to even triangles](images/learn-2/03-remeshed.jpg)

> **In short:**
> - **Move** pulls big forms out of a sphere; far pulls stretch the net of triangles.
> - **Tool > Remesh > Voxel Remesh** rebuilds an even surface; <kbd>Shift</kbd>+<kbd>R</kbd> does it from the keyboard.
> - **Dynamic** adds triangles where the brush needs them, so you may never need to remesh.

Every sculpt starts as a simple shape pulled into the big forms. The trap is the surface under it: pull far and the
triangles stretch, and detail added later looks smeared. This lesson shows the two ways SculptForge keeps the surface
even, and when to use which. Ten minutes; start from the default sphere.

## 1. Pull the big forms

**Goal:** a snout and two horns.

1. Press <kbd>Ctrl</kbd>+<kbd>N</kbd> for a new sphere and <kbd>F</kbd> to frame it.
2. Press <kbd>4</kbd> for **Move**. Press <kbd>S</kbd>, type **90**, press <kbd>Enter</kbd>.
3. Start high on the left of the sphere and drag up and out past the edge for a horn. **X** symmetry pulls the second horn.
4. Start low on the middle line and drag down past the edge for the snout.

![The sphere with a snout and horns pulled out](images/learn-2/01-pulled.jpg)

## 2. Look at the triangles

**Goal:** see why the surface needs help.

Press <kbd>Shift</kbd>+<kbd>F</kbd> to turn on **Wire**. The surface was one even net of triangles; where you pulled,
the net is stretched. Detail painted onto them would stretch the same way.

![Wireframe showing stretched triangles on the horns](images/learn-2/02-wire.jpg)

## 3. Voxel Remesh

**Goal:** one even net again.

1. Open **Tool > Remesh** in the right tray.
2. Set **Resolution** to **64** and click **Voxel Remesh**. (Or press <kbd>Shift</kbd>+<kbd>R</kbd> over the canvas,
   which remeshes at the Resolution set there.)
3. Wait a moment: the status bar says how many triangles the Part has now. The wire is even again.

A higher **Resolution** keeps more detail and makes about four times as many triangles for each doubling. The default, 200, suits a bit more detail; 64 is plenty for blocking out and makes the net easy to see. Raise it as the forms settle. Mask and Vertex Paint carry over.

![The same shape after Voxel Remesh, wire on](images/learn-2/03-remeshed.jpg)

> **Tip:** remeshing is one undo step, so try 48 and 200 and compare. See [Voxel remesh](geometry.md#voxel-remesh).

## 4. Or let Dynamic do it

**Goal:** pull more shapes without ever remeshing.

1. Click **Dynamic** on the top shelf. **Detail** shows next to it; leave it at **50**.
2. Pick **Tendril** on the bottom shelf (or <kbd>B</kbd> and its first letters), set Size to **90**, and drag a short horn up and out from the upper right of the head. Symmetry makes the left one.
3. Keep **Wire** on: triangles appear under the brush as you drag, small near the tip and big where nothing changes.

![Two horns pulled with Dynamic on, the wire showing the new triangles](images/learn-2/04-dynamic.jpg)

Turn **Wire** off again (<kbd>Shift</kbd>+<kbd>F</kbd>) to see the shape without the net.

![The same head with Wire off](images/learn-2/05-shaded.jpg)

> **Tip:** with **Dynamic** on, a smaller brush makes finer triangles and zooming in does too. **Move** is the exception:
> it drags the surface without remeshing. See [Dynamic topology](dynamic-topology.md).

## Which one when

| You are | Use |
|---|---|
| Blocking out with Move and big strokes | **Voxel Remesh** after each big pull |
| Pulling horns, fingers or ears out with Tendril, Clay or Inflate | **Dynamic** |
| Fusing separate pieces into one surface | **Voxel Remesh** |
| Done blocking out, going for detail | Neither: add subdivision levels in lesson 4 |

## Try it

Make a simple creature head: two Move pulls, Voxel Remesh at 64, Tendril horns with **Dynamic**, then Voxel Remesh
at 128 to even everything. Save it; the next lessons build on it.

## Next

Lesson 3 (planned): mask what you want to protect and split the Part into Face groups.

## See also

- [Geometry: subdivide, remesh, decimate](geometry.md)
- [Dynamic topology](dynamic-topology.md)
- [Lesson 1: View, brush and symmetry](learn-1-view-and-brush.md)
- [Coming from another sculpting app](coming-from-another-app.md)
