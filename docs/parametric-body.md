# Parametric Body: provenance and maths

The Parametric Body (Tool > Parametric Body, `new_parametric_body`, `parametric_body_shape`; src/core/GnmBody.h) is a
human figure that sliders reshape and pose before sculpting. Its data is a reduced, modified copy of the **GNM Body
v4 preview**, Google's statistical body model (GNM Body by Google, Apache-2.0; https://github.com/google/GNM, weights
on the Hugging Face model card google/gnm-v4). Data only: no GNM code is copied, nothing runs Python at runtime and
no network is used. No endorsement by Google is implied.

## The maths

GNM Body is linear in its shape parameters, then posed by linear blend skinning:

    v = template + sum_i identity[i] * identityBasis[i] + sum_j expression[j] * expressionBasis[j]
    joints = templateJoints + sum_i identity[i] * jointBasis[i]

Identity: 352 (61 bone lengths, mapped through `skeletal_pca_mapping` to keep them in proportion, and 291 surface
modes: 100 body, 100 face, 80 teeth, 8 hand, 3 eye). Expression: 383, the same space as GNM Head's, and the basis is
the head's basis on the body's head vertices (identical values). No pose correctives in this preview.

## What is kept (tools/gnm/bake_gnm_body.py)

Mesh: all 37,105 vertices plus 569 cap vertices (backs of the eyes, teeth, tongue), 37,658 quads, UDIM UVs. Skeleton:
64 joints and 28 hidden twist rows (below), 4 influences per vertex (8-bit).

Sliders: the model is linear, so height, shoulder width and so on are (to first order) linear functions of its
unit-variance parameters. A named slider is the smallest, so most likely, parameter change that moves its own
measurement while the held ones stay put (Height holds nothing; the rest hold the height). One unit moves the
measurement by one population standard deviation, but never takes a change larger than 1.5 standard deviations of the
parameters; head, hands and feet have a gain of 1.6, 1.3 and 0.8. After them come 12 body and 12 face principal
components of the surface modes' mirror-symmetric halves.

Expressions: none stored. Each body vertex records which Parametric Head vertex it follows, and a named expression
reuses the head's 32 baked components (within 0.5 mm per unit).

## Size and error

**2.5 MB** embedded (the model is 78.7 MB): slider moves are 16-bit, 0.002 cm a step. The baked file against the
float model:

| | rms mm | max mm |
|---|---|---|
| each plain slider at +2 (the worst of them) | 0.05 | 0.11 |
| 20 random settings of every slider | 0.07 | 0.23 |

Worst by region (every slider at +-2 and 40 random settings): face and head 0.23 mm, hands 0.20 mm, eyes, teeth and
tongue 0.23 mm, the rest 0.19 mm.

The 36 sliders together reach random bodies of the full model to 2.9 mm rms (they are 80 mm rms from the average).

## Twist helpers

A turned forearm pinches at the wrist with 64 joints alone. The model's deformation rig spreads the twist with helper
joints; SculptForge keeps them hidden (core/Skeleton.h `SkelTwist`: nothing shows or turns them) and derives each
from the joint it follows and the twist of its driver's own turn about the bone, as GNM's `twist_angles` does (the
swing-twist split, `2 * atan2(v . axis, w)`). The upper arms and thighs lose their own twist at the top and regain it
along the limb; forearms and shins take a share of the hand's and foot's. Projects save them with the skeleton.

## Poses

A-Pose is the model's bind pose. T-Pose and Relaxed are turns of the arm and elbow joints computed from the figure's
own joint positions (core/GnmBody.cpp), so they fit every body shape.

## Licence

As the Parametric Head (docs/parametric-head.md): third_party/gnm/LICENSE, no upstream NOTICE file, the MIT tongue
notice in THIRD_PARTY_NOTICES.md; changes listed in third_party/gnm/SOURCE.txt. The credit line is exactly
"GNM Body by Google, Apache-2.0".

## Rebuilding

    python3 -I tools/gnm/bake_gnm_body.py gnm_body.npz gnm_head.npz assets/gnm/gnm-body.bin.z tests/data/gnm_body_ref.txt

with both model files checked against third_party/gnm/SOURCE.txt and numpy installed (`allow_pickle=False`).
