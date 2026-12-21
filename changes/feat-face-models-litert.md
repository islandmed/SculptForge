---
security: **Head from face (Experimental):** groundwork for the face-point model download: when the app offers it,
  the model comes only from SculptForge's own release, after you click and agree, with a signed model list (the
  update key, its own signature domain, a list never older than one already accepted) and a size and checksum check
  before the file is kept. Nothing uploads. Not reachable in the app yet.
---
Slice 2a of face capture: src/core/FaceModels (manifest + verified download), Fetch injected; no LiteRT, no UI, no
network call in this build. cto row asked (owner-oks 12-19: the runtime fetch needs it). Slice 2b = LiteRT loader,
slice 3 = UI + wiring through ai::httpGetRestricted with the manifest's per-file cap.
