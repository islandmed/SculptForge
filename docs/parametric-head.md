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
| Mesh | skin, both eyes, teeth with gums, tongue: all 17,821 vertices as five Parts, closed with quad caps (900 vertices: the bust cut, the backs of the eyes, teeth and tongue), 18,705 quads, UVs per corner, a colour per vertex | |
| Face shape | 40 components: the principal components of the mirror-symmetric halves of GNM's 170 head identity components (unit variance, biggest first) | 3 eyeball, 80 teeth |
| Expression | 16 mouth components (the same, from the 150 lower-face ones); left eye 0-7, right eye 0-7 (each eye's are exact mirror images, so "Both eyes alike" is a true mirror) | the rest, tongue, pupil |
| Sampler outputs | 16 named expressions, a masculine-feminine direction, 4 ancestry offsets, 256 random faces (see below) | the decoders themselves |
| Joints, skinning, pose correctives, vertex groups | | all |

Why symmetric principal components: GNM's own identity components each carry some left-right asymmetry, so a
handful of large values made lopsided faces. Their symmetric halves, re-orthogonalised by an SVD and scaled by
their singular values, are components whose parameters are again unit-variance and independent (the same
statistics), biggest first, and every slider keeps the head symmetric. The 40 kept cover the symmetric face shape
to within about 1 mm RMS (3 mm at most) on the sampler's faces; the dropped asymmetric part is what a sculptor
adds by hand.

Slider range: -2 to 2 (two standard deviations). Each of the first shape and mouth components at both ends still
looks like a person (the review contact sheet); further out they do not. Random Face keeps every parameter within
1.

Each component is stored as int8 per coordinate with its own scale, planar, and the whole file is zlib-compressed:
**1.7 MB** (assets/gnm/gnm-head.bin.z, embedded). The original model file is 53.8 MB compressed.

## The semantic sampler (named sliders)

GNM ships two small pre-trained neural decoders (five dense layers each, relu) that map a 64-number random latent
plus a condition to GNM parameters: identity conditioned on 2 gender weights and 4 ancestry weights (the groups
the model was trained with: Middle Eastern, Asian, White, Black), expression conditioned on 20 classes (happy,
surprise, wink...). **SculptForge runs them once, in the bake, and ships only their outputs as slider values:**

- **Named expressions**: each class decoded at latent 0 (its most typical expression), projected onto the kept
  mouth and eye components (within 1.7 mm of the full decode on the skin). Left out: mouth left/right (one-sided;
  the mouth components are symmetric), tongue out (no tongue components kept), neck tension (reads badly).
- **Masculine - Feminine**: half the difference of the average decoded face (20,000 latents, ancestry even) at each
  gender, per +1; nearly linear in the decoder (5-7% off between the ends). The model's average difference is
  subtle, at most about 5 mm on the skin; the slider goes to 2 for an exaggeration.
- **Ancestry**: each group's average decoded face (gender even) less the mean of the four; the sliders' weights
  are normalised and summed, so an even mix is the average head. Group differences are subtle (at most about
  1.5 to 3 mm), as the model learned them. Labels in the app: African, Asian, European, Middle Eastern.
- **Random Face**: 256 faces decoded from random latents (spread 1.5), a random gender weight and a random ancestry
  mix (Dirichlet), each stored as its slider values.

No image is generated and no network runs in the program: the outputs are numbers (mesh parameters).

## What is changed

Metres become centimetres; the head stands on Y = 0, centred on X and Z, looking down +Z (the starter meshes'
convention, docs/starter-meshes.md). The template is made exactly mirror-symmetric (averaged with its mirror image,
using GNM's own mirror map; it moves at most 2.2 mm). Every change is listed in third_party/gnm/SOURCE.txt (Apache
License 2.0, section 4(b)).

## Licence

Apache License 2.0 (code and weights), compatible with SculptForge's GPL-3.0-or-later. The licence file as fetched
is third_party/gnm/LICENSE; the repository has no NOTICE file. Its MIT notice covers GNM's tongue animation meshes
(adapted from work by Salvador Medina); SculptForge ships the tongue, so that notice is reproduced in
THIRD_PARTY_NOTICES.md under GNM Head. The credit line, used in THIRD_PARTY_NOTICES.md, the About box and the guide, is exactly:
"GNM Head by Google, Apache-2.0". No other Google names or marks appear in the app.

## Rebuilding

    python3 -I tools/gnm/bake_gnm_head.py gnm_head.npz <sampler dir> assets/gnm/gnm-head.bin.z tests/data/gnm_head_ref.txt

with gnm_head.npz and the sampler's identity_decoder_model.npz and expression_decoder_model.npz (in <sampler dir>)
checked against the SHA-256s in third_party/gnm/SOURCE.txt, and numpy installed (every file is read with
`allow_pickle=False`: data only). The last argument rewrites the reference positions that `tests/test_gnm_head.cpp`
checks the C++ evaluator against (the float components at the template and three random parameter sets, within the
int8 rounding bound).
