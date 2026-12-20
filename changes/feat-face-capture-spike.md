---
added: **Head from face (for AI and scripts, Experimental):** the `parametric_head_from_landmarks` command fits the
  Parametric Head to dense face points (729 per picture, one or more pictures of the same face) and opens it still
  reshapeable. Everything runs on your computer. Only use pictures of yourself or of someone who agreed.
---
Slice 1 of face capture: the fitter in core (no new dependency, no network). The landmark model runtime (LiteRT) and
the signed model download are slice 2 (cto row 12-19), and the Scan / From a picture / Live UI is slice 3.
