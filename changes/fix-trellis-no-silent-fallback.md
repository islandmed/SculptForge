---
changed: **Generate 3D with TRELLIS.2**: without a Hugging Face PRO token, TRELLIS.2 no longer switches to Hunyuan3D 2.1 on its own. It stops before anything is sent and says "TRELLIS.2 needs a Hugging Face PRO token (Edit > Preferences > AI). Pick another model, e.g. Hunyuan3D 2.1 or Stable Fast 3D." The same goes when its free Space asks for more GPU time than the account has. A model runs only if you pick it, which matters where the Hunyuan3D licence doesn't apply (EU, UK, South Korea).
testers:
  - Any OS, no Hugging Face token, TRELLIS.2 chosen: Generate 3D stops with the message above and nothing runs.
  - Any OS: Hunyuan3D 2.1 (no token) still generates; with a PRO token TRELLIS.2 still runs.
---
resolveHfPreset keeps trellis-2 (no token, or switched off); generate3DOnce refuses before the consent question; runHuggingFaceWithFallback's PRO-slot hop to Hunyuan 2.1 is gone. The Hunyuan Space rotation is unchanged.
