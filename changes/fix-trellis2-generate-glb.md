---
fixed: **Generate 3D with TRELLIS.2 (free Hugging Face preset)**: the Space changed its interface and every TRELLIS.2 job
  failed with "no endpoint". Generate 3D now uses the Space's new single call. The Space now also asks for a GPU slot longer than
  a free Hugging Face account may have; then Hunyuan3D 2.1 runs instead and the note says why (no more "GPU time is used up" for it). The TRELLIS.2 entry now says it needs a Hugging Face PRO token, so nobody picks it expecting free.
testers:
  - Any OS with a free Hugging Face token (Preferences > AI), TRELLIS.2 chosen: Generate 3D from a picture: either a model arrives from TRELLIS.2, or Hunyuan3D 2.1 runs with a note that TRELLIS.2 needs a paid plan just now.
  - Any OS: Hunyuan3D 2.1 (no token) still works.
---
Preset trellis-2 (ImageTo3DService.cpp): start_session, preprocess_image, generate_glb (image, seed, resolution, 12 sampler sliders,
decimation, texture size, all at the Space's own defaults). gradioModelUrl reads a download-button output; gradioNeedsPro +
runHuggingFaceWithFallback move to Hunyuan 2.1 on the 360 s GPU-slot refusal. hf-space-health.sh watches generate_glb.
