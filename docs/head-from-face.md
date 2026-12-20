# Head from face (Experimental)

Builds a Parametric Head (docs/parametric-head.md) from pictures of a face, all on the user's computer. Nothing is
uploaded, there is no account, and no face is compared with another: the result is a shape, not an identity.
Only use pictures of yourself or of someone who agreed.

## Pieces
- **Fitter** (`src/core/FaceFit.h`): fits the head's 40 face-shape and 32 expression parameters to Google GLR v4's 729
  dense face points (each with a sigma in pixels), from one or more views of the same face. It uses Levenberg-Marquardt
  with a Huber loss and a unit-Gaussian prior, and gives one pose per view. A live step updates the expression and pose
  for each camera frame while the face shape stays fixed.
- **Landmark table** (`assets/gnm/face-landmarks.tsv`, written by `tools/gnm/bake_face_landmarks.py`): each GLR point's
  head vertex (as Part + position, so the baker's cap vertices don't shift it), whether it is on the front face or an
  eyeball, and a calibration for each landmark model. The calibration says where the model really puts the point and
  how far to trust its sigma. It was learned once from synthetic renders of GNM heads with a known shape; no real faces
  were used.
- **Command** `parametric_head_from_landmarks`: takes the points as JSON and opens the fitted head, still reshapeable.
  - Format: `{"model": "GLR v4 small"|"GLR v4 large", "image": {"w", "h"}, "camera": {"f", "cx", "cy"}?,
    "frames": [{"points": [{"i", "uv": [x, y], "sigma"}]}]}`.
  - Limits: 4 MiB of text, 1-16 frames.
- **Coming next:** the landmark model runtime (LiteRT, CPU-only, static) behind one `FaceLandmarker` interface, and the
  model downloaded on first use from our own signed release assets. Then the Scan a face / From a picture / Live
  screens.

## Accuracy (synthetic heads, measured in the spike)
Face error (RMS on the front-face skin) with the small landmark model and a relaxed face: about 1.9 / 1.3 / 1.2 mm for
1 / 3 / 5 pictures. The average head is about 2.5 mm off. With the large model: 1.3 / 0.9 / 0.85 mm. One front picture
gives the proportions; depth (nose, brow, chin) needs a side or three-quarter view.
