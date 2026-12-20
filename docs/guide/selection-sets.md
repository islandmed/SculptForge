# Selection sets and morph targets

![A sculpted head, before and after](images/mirror-weld.jpg)

> **In short:**
> - A selection set is a named snapshot of a Part's mask, groups, paint, visibility, UVs and shape.
> - Store, restore, rename and combine sets in **Tool > Selection Sets**.
> - Sets work across subdivision levels; a stored shape can drive the **Morph** brush.

A selection set is a named snapshot of a Part's mask, face groups, vertex paint, visibility (which faces are
hidden), UVs and shape. Store as many as you like, bring any of them back later, combine them, and use a stored
shape as the target of the **Morph** brush. Sets belong to the Part, travel with the project, and work across its
subdivision levels: store at one level, restore at any other.

## Store a set

Open **Tool > Selection Sets**.

1. Type a name in the field next to **Store** (it suggests "Set 1", then "Set 2" and so on).
2. Tick the channels the set should hold:

   | Channel | What it keeps | Command name |
   |---|---|---|
   | **Mask** | The mask, soft edges included. | `mask` |
   | **Groups** | The face groups. | `facegroups` |
   | **Visibility** | Which faces are shown and which are hidden. | `visibility` |
   | **Vertex Paint** | The vertex colours. | `paint` |
   | **UVs** | The UV layout (only when the Part has UVs). | `uvs` |
   | **Shape** | The surface itself, as a morph target. | `morph` |

3. Click **Store**. Storing again under the same name replaces that set.

**From Visible** is the quick way: it stores the faces shown right now as a set called **Visible** (then
**Visible 2**, ...). Isolate a part with the <kbd>Ctrl</kbd>+<kbd>Shift</kbd> gestures
([Face Groups and visibility](face-groups.md)), click **From Visible**, and you can get back to exactly that view
whenever you need it.

There is no limit on the number of sets. They are kept compactly: masks, vertex paint and visibility store only the
parts that differ from an empty mask, white paint and a fully shown Part, and face groups are run-length coded, so a
mask on a few million vertices usually costs a few kilobytes. Shapes and UVs are stored as they are.

## Restore, rename and delete

Select a set in the list (hover it to see its channels and the level it was stored at), then:

- **Restore** puts its channels back. The shape is not restored here: **Morph to Set** does that, so you can keep
  a set with a shape in it and still restore just its mask. Double-clicking a set restores it too.
- **Rename** edits its name; **Delete** removes it.

The menu next to **From Visible** sets how **Restore** meets what you have now, for the mask and visibility:

| Mode | Mask | Visibility |
|---|---|---|
| **Replace** | The set's mask. | The set's shown faces. |
| **Union** | Masked in either. | Shown in either. |
| **Intersect** | Masked in both. | Shown in both. |
| **Subtract** | Masked now but not in the set. | Shown now but not in the set. |

Every store, restore, rename, delete and combine is one undo step.

A set greyed out in the list no longer fits the Part: its topology changed since (a remesh, Dynamic topology,
Remove Hidden). Undo the change, or delete the set.

## Several sets at once

Click a set to pick it, **Ctrl**+click to add or remove one, **Shift**+click to pick a range. With more than one
picked:

- **Delete** deletes all of them (one undo step).
- **Merge** makes a new set ("Merged") from the picked ones: at every vertex the **larger** of their masks, and the
  faces any of them shows. The picked sets stay. Sets merge by the mask and visibility they all hold.
- **Flatten** makes the picked sets' masks hard-edged in place: from one half up becomes fully masked, the rest
  unmasked. Their other channels stay.

**Up** and **Down** move the picked set along the list; the order is saved in the project. **Wipe All** deletes
every set of the Part (one undo step).

## Stored Masks

**Tool > Stored Masks** (after Viewport Look) is the same list narrowed to masks, for when you only want to keep and
reuse masks and nothing else. **Store** keeps just the mask (soft edges included), the list shows the sets that hold
a mask, **Restore** brings back only the mask (with the mode menu: Replace, Union = the larger of the two,
Intersect, Subtract), and Merge, Flatten, Up and Down work as above. **Wipe All** here deletes the mask-only sets
and leaves any that also hold groups, paint, visibility, UVs or a shape. Stored masks are separate from face groups:
storing or restoring a mask never touches them. They are saved in the project with each Part, at any subdivision
level.

## Combine sets

Pick a second set in the menu under **Restore**, choose **Union**, **Intersect** or **Subtract** above, and click
**Combine**: a new set ("Head + Arms", "Head & Arms" or "Head - Arms") holds the mask and visibility of the two
combined that way. Your current mask and visibility are not touched until you restore it.

## Subdivision levels

A set remembers the level it was stored at, and restores at any level of the same Part:

- going down, each vertex and face takes the value of the matching one on the level above, as the levels themselves
  do;
- going up, masks and vertex paint are interpolated, face groups and visibility are inherited from the face they lie
  in, and UVs are interpolated across each face;
- a shape travels as its difference from that level's own surface, so the detail of the levels in between stays
  where it is.

So you can store a mask at Level 1, sculpt at Level 5 and restore the mask there, or keep a high-resolution face group
set and use it at the base cage. Sets survive **Add Level**, **Remove Below**, **Remove Above** and **Rebuild
Lower Levels** as long as the level they were stored at still exists.

## When the mesh changes

A set only fits the mesh it was stored on (or a level of its subdivision stack). Anything that gives the Part new
topology (**Decimate**, **Remesh**, **Quad Remesh**, a **Dynamic** stroke that adds or removes triangles, **Remove
Below** or **Remove Above** taking the level a set lives on) clears the sets that no longer fit, and the Morph target
with them, and says so in the status line ("2 selection sets cleared: the mesh changed"). It is one undo step: **Undo**
brings the mesh and its sets back. A saved project never carries sets that don't fit its mesh, so a decimated
sculpt stays small; an older project that still holds some loads without them and says so.

## Morph targets

Store a set with **Shape** ticked to keep the surface as it is now. Then:

- **Morph Target** makes it the target of the **Morph** brush and picks that brush. Strokes pull the surface back
  toward the stored shape, as much as the brush's strength; <kbd>Alt</kbd> pushes away from it. The set's name
  shows **[morph]** in the list; **Clear Morph Target** turns it off.
- **Morph to Set** moves the whole surface toward the set's shape by **Amount** (1 = all the way, 0.5 = halfway,
  negative values push away), respecting the mask, as one undo step.

Both work at any subdivision level, not only the one the shape was stored at, and with sculpt layers (the change
goes into the active layer). Use them to undo a sculpting session locally, to blend between two versions of a
form, or to keep a neutral pose while you sculpt an expression.

## The Morph panel

**Tool > Morph** is the short way to the same thing: one stored shape per Part, and a slider to go back to it.

- **Store Morph Target** keeps the Part's shape as its morph target (storing again replaces it); **Delete Morph
  Target** removes it. Both are one undo step, and the target is saved in the project. It is the set called
  "Morph Target" in **Tool > Selection Sets**, so the **Morph** brush pulls toward it too.
- **Switch** swaps the surface with the stored shape: the surface becomes the stored shape and the **Morph Target**
  becomes the shape the surface was (positions only, the whole Part, one undo step; it needs the same mesh, and says why
  it is greyed out when there is no target or the mesh changed). Store the original, sculpt heavy detail, press
  Switch: the original is the surface again and the detailed version is the target, so the **Morph** brush brings it back
  where you stroke. Press Switch again to flip back.
- The **Morph** slider blends the surface from where it is (0) to the stored shape (1) while you drag; letting go is one
  undo step and the slider returns to 0, the new "current". The mask and hidden faces hold vertices back.
- **Width**, **Height** and **Distance** set how much of the move happens along X, Y and Z (1 = all, 0 = that axis stays),
  for the slider and **Apply**. **Apply** moves the whole surface all of the way to the stored shape.
- **Project Morph** moves every vertex onto the nearest point of the stored shape's surface within **Reach**, so
  detail you sculpted since follows the target. Vertices close to the surface land on it; the pull fades out toward
  Reach, so the edge of what moves is a slope, not a step.

The morph is separate from sculpt layers: layers keep their own offsets, and the morph changes the active layer's
offsets the way a brush does.

## Projects, files and other apps

Sets are saved in the project with each Part (older versions of SculptForge open such projects and leave the sets
out). To move them between Parts, scenes or tools, use the commands:

```
selection_sets_export path=head.sfsets            # every set of the active Part (name=... for one)
selection_sets_import path=head.sfsets            # into the active Part
```

A `.sfsets` file is a ZIP with a JSON manifest and one small binary file per set. Importing a set that was stored on
a different mesh keeps it, but it shows greyed out and can't be restored until the Part has a level it fits.

**USD** (`export_usd`) writes the sets of each Part inside its Mesh prim: the shown faces of each set as a
`GeomSubset` (`sculptforge_set0_visible`), its face groups as a partition of `GeomSubset`s (`sculptforge_set0_group7`),
and its mask and vertex paint as vertex primvars (`primvars:sculptforge_set0_mask`, `..._color`), with the names in
`sculptforge:selectionSets`. Houdini, Maya, Blender and Omniverse read these as ordinary face sets and primvars, and
SculptForge turns them back into selection sets when it imports the file. UVs and shapes are not written to USD.

**OBJ, glTF / GLB, FBX, PLY and STL** have no place for named selections, so sets are not written to them (OBJ
still writes the current face groups as `g` groups). Export the sets to a `.sfsets` file alongside the model instead.

## Scripting

Every button is a command, so scripts, `sculptforge-cli`, the MCP server and the AI assistant can use sets:

| Command | What it does |
|---|---|
| `selection_set_store name=Head channels=mask,visibility` | Store (or replace) a set. `channels` takes `mask`, `facegroups`, `paint`, `visibility`, `uvs`, `morph` or `all`. |
| `selection_set_restore name=Head mode=union` | Restore; `channels=` restores some of them (add `morph` to restore the shape). |
| `selection_set_rename name=Head to=Face` | Rename. |
| `selection_set_delete name=Head` | Delete. |
| `selection_set_move name=Head position=1` | Move a set to a place in the list (1 = first). |
| `selection_set_merge names="Head\|Ears" into=HeadEars` | Merge sets (names joined with `\|`): the larger mask at every vertex, shown faces united; `channels=mask` for the mask only. |
| `selection_set_flatten names="Head\|Ears"` | Make the sets' masks hard-edged in place. |
| `selection_set_wipe names="Head\|Ears"` | Delete several sets in one step. **With no `names` it deletes every set of the Part** (scripts, the command line and AI tools can do this too); `mask_only=true` keeps the sets that hold more than a mask. One Undo brings them all back. |
| `selection_set_list json=true` | List the sets with their channels and levels. |
| `selection_set_combine a=Head b=Ears op=union into=HeadEars` | Combine two sets into a new one. |
| `selection_set_from_visible` | The quick set from the visible faces. |
| `selection_set_morph_target name=Rest` | Make a set the Morph brush's target (empty name: none). |
| `selection_set_morph name=Rest amount=0.5` | Morph to Set. |
| `morph_store` / `morph_delete` | The Morph panel's Store and Delete Morph Target. |
| `morph_apply amount=0.5 width=1 height=1 distance=0` | Move the surface `amount` (0..1) toward the morph target, per axis. |
| `morph_project distance=0.05` | Project Morph. |
| `selection_sets_export` / `selection_sets_import` | `.sfsets` files. |

In Python (`import sculptforge as sf`), push and pull sets as NumPy arrays:

```python
doc.set_selection_set("Eyes", mask=eye_mask, hidden=hidden_faces)   # store from arrays (one undo step)
doc.selection_sets                                                  # [{'name': 'Eyes', 'channels': [...], ...}]
arrays = doc.selection_set("Eyes")                                  # {'mask': ..., 'hidden': ...} at this level
sf.run(doc, "selection_set_restore", name="Eyes")
```

See [Scripting and automation](scripting.md) for running commands.
