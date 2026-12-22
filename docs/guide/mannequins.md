# Mannequins

> **In short:**
> - Ready-made posable figures: three adult bodies, a hand, a head, a four-legged animal and a bird.
> - **Rotate** mode: drag a joint and everything growing from it turns with it. <kbd>Shift</kbd> twists.
> - Starter poses (A-pose, T-pose, Standing, Sitting, Walking), and your own saved poses.
> - **Make Mesh** turns the posed figure into a Part you sculpt as usual.

Mannequins are figures to start from: each is a [Forge Sphere](forge-spheres.md) armature whose joints have names
(`left_elbow`, `index_2`, `jaw`), modelled from general proportion rules. Use one to block out a pose before you
sculpt, as a stand-in for scale beside a prop, or as the base of a character.

## Add a mannequin

- **Library** (<kbd>,</kbd>) **> Tool > Mannequins**: double-click a figure.
- <kbd>F3</kbd> and type *mannequin*: pick **Mannequin: Hand**, **Mannequin: Bird** and so on.
- **Tool > Forge Spheres > Mannequins...** opens the Library there.

The figure is added as a new Forge Sphere Part beside what is shown, as tall as it (in an empty scene, at the
centre), and becomes the active Part in **Rotate** mode. A brush or <kbd>Esc</kbd> goes back to the Part you were
sculpting.

| Figure | What it has |
|---|---|
| **Adult Body (Neutral)** | 7.5 heads tall, between the two builds below |
| **Adult Body (Male)** | 7.75 heads tall, broad shoulders, narrow hips |
| **Adult Body (Female)** | 7.25 heads tall, wider hips, a narrower waist |
| **Hand** | A right hand, palm forward: wrist, palm, three joints per finger and thumb |
| **Head** | A head on its neck: skull, brow, a jaw that opens, chin, nose, ears |
| **Four-legged Animal** | Spine, neck, head, ears, a three-joint tail, four legs down to the paws |
| **Bird** | A perching bird: folded wings, a tail, three toes forward and one back |

The bodies stand on the ground facing the front view, arms a little away from the sides, palms in.

## Pose

**Tool > Forge Spheres > Rotate** (the mode button):

- **Drag a joint** to turn it about the joint it grows from. Everything growing from it comes along and keeps its
  shape: drag the elbow and the forearm and hand swing with it. Every link keeps its length, so the proportions
  never change while you pose.
- **<kbd>Shift</kbd>+drag** twists the joint's branch about its link: drag sideways to turn a forearm or a head.
- **Drag the root** (the pelvis, the wrist, the body) to move the whole figure; <kbd>Shift</kbd>+drag turns it.
- **Symmetry** (<kbd>X</kbd>) poses the left and right twin together, mirrored.

The pointer shows the joint's name. Every drag is one undo step.

> **Tip:** pose from the middle out: the spine and chest first, then the upper arms and legs, then the hands, feet and
> head.

The other Forge Sphere modes still work on a mannequin: **Scale** to make a joint thicker, **Draw** to add a tail or
a horn, **Move** to change a proportion. Added spheres have no name; they follow their parent when you pose.

## Starter poses and saved poses

Under **Pose**, the list holds the starter poses for the figure, then the poses you saved:

- Bodies: **A-pose**, **T-pose**, **Standing**, **Sitting**, **Walking**.
- Hand: **Open**, **Fist**, **Point**.

**Apply Pose** puts the figure in the picked pose (one undo step). A pose is the direction of each named joint, not
its position, so a pose saved on the male body fits the female and neutral ones too.

Type a name beside **Save Pose** and click it to keep the figure's pose: it is saved as a small file in the
library's **Poses** folder (`.sfpose`) and shows in the list for every figure of the same kind.

## Make Mesh

**Make Mesh** builds the skin over the posed figure as a new Part right below it: watertight quads, one
[face group](face-groups.md) per limb segment. Use **Preview** (<kbd>A</kbd>) to check the skin first and
**Resolution** for fingers and toes (160 or more for the hand). The mannequin is hidden and kept: show it, change
the pose and Make Mesh again. To pose a mesh you already sculpted, use **Pose all Parts**
([Parts](parts.md)).

## Scripting and AI

The same works from scripts, Python and an AI assistant (see [Scripting](scripting.md)):

```
mannequin_insert figure=body-female pose=walking
pose_set joint=left_elbow dx=1 dy=0.2 dz=0.3 symmetry=x
pose_set joint=head turn=30 ax=0 ay=1 az=0
pose_save name="Reaching" path=reaching.sfpose
pose_set path=reaching.sfpose
```

`pose_save` refuses to replace a file unless you add `overwrite=true`. `mannequin_list` names the figures, and for the active mannequin its joints and starter poses. `pose_save` without
a path returns the pose as JSON, which `pose_set json=...` applies.
