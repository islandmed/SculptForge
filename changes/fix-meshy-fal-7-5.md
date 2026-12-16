---
whats_new: **Meshy 7.5 on fal.ai**: Generate 3D > fal.ai > Model lists Meshy 7.5, and Meshy models on fal now return the shape only.
highlight: Meshy 7.5 in Generate 3D
tour: none (one more entry in an existing model list)
added: **Meshy 7.5** in the fal.ai model list (Generate 3D). Meshy models on fal.ai (7.5 and 6) now skip texturing, as the direct Meshy service already did: SculptForge sculpts the shape, so you save the texturing time and credits. Suggested by @ChenZiHong-Gavin (#277).
testers:
  - Any OS with a fal.ai key: Generate 3D > fal.ai > Model > Meshy 7.5 (and Meshy 6), generate from an image; a grey shape arrives, no texture step.
---
Verified on fal's OpenAPI: the id is `meshy/v7.5/image-to-3d` (no `fal-ai/` owner; the prefixed id 404s), input has `image_url` and `should_texture`. Reported by @ChenZiHong-Gavin (they/them). No new hosts, ports or key handling.
