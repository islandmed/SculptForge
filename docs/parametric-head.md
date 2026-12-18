# Parametric Head: provenance and maths

The Parametric Head (Tool > Parametric Head, `new_parametric_head`, `parametric_head_shape`; src/core/GnmHead.h) is
a realistic human head that sliders reshape before sculpting. Its data is a reduced, modified copy of **GNM Head
v4**, Google's statistical model of the human head learned from 3D scans (GNM Head by Google, Apache-2.0;
https://github.com/google/GNM, weights on the Hugging Face model card google/gnm-v4). Data only: no GNM code is
copied, and nothing runs Python at runtime. No endorsement by Google is implied.

## The maths

GNM is linear in its shape parameters. In its bind pose (GNM's `vertex_positions_bind_pose`):

    v = template + sum_i identity[i] * identityBasis[i] + sum_j expression[j] * expressionBasis[j]

Identity (253 parameters: 170 head, 3 eyeball, 80 teeth) and expression (383: 100 per eye region, 150 lower face,
32 tongue, 1 pupil) are unit-variance, useful from about -3 to 3. Head pose adds joint rotations (neck, head, two
eyes) by linear blend skinning plus pose correctives driven by (R - I); at rest both are exactly zero, so a static
base for sculpting needs neither. The evaluator in src/core/GnmHead.cpp is that sum.

## What is kept (tools/gnm/bake_gnm_head.py)

| | Kept | Dropped |
|---|---|---|
| Mesh | skin (12,466 vertices) and both eyes (771 each): 14,008 vertices, 13,922 quads, UVs per corner (GNM's per-region layout; each Part has its own) | teeth, gums, tongue |
| Identity | head_000-039 (sorted by variance: 0.8 mm RMS from the full 170 on random faces) | 130 head, 3 eyeball, 80 teeth |
| Expression | lower face 0-15, left eye 0-7, right eye 0-7 (each eye's components are exact mirror images, so "Both eyes alike" is a true mirror) | the rest, tongue, pupil |
| Joints, skinning, pose correctives, vertex groups | | all |

Each component is stored as int8 per coordinate with its own scale (rounding under 0.04 mm per unit of parameter),
planar, and the whole file is zlib-compressed: **1.7 MB** (assets/gnm/gnm-head.bin.z, embedded). The original
model file is 53.8 MB compressed.

## What is changed

Metres become centimetres; the head stands on Y = 0, centred on X and Z, looking down +Z (the starter meshes'
convention, docs/starter-meshes.md). The template is made exactly mirror-symmetric (averaged with its mirror image,
using GNM's own mirror map; it moves at most 2.2 mm), so X symmetry works from the first stroke. Every change is
listed in third_party/gnm/SOURCE.txt (Apache License 2.0, section 4(b)).

## Licence

Apache License 2.0 (code and weights), compatible with SculptForge's GPL-3.0-or-later. The licence file as fetched
is third_party/gnm/LICENSE (its MIT notice covers the tongue animation meshes, which are not used); the repository
has no NOTICE file. The credit line, used in THIRD_PARTY_NOTICES.md, the About box and the guide, is exactly:
"GNM Head by Google, Apache-2.0". No other Google names or marks appear in the app.

## Rebuilding

    python3 -I tools/gnm/bake_gnm_head.py gnm_head.npz assets/gnm/gnm-head.bin.z tests/data/gnm_head_ref.txt

with gnm_head.npz checked against the SHA-256 in third_party/gnm/SOURCE.txt and numpy installed (the file is read
with `allow_pickle=False`: data only). The third argument rewrites the reference positions that
`tests/test_gnm_head.cpp` checks the C++ evaluator against (GNM's float maths at the template and three random
parameter sets, within the int8 rounding bound).
