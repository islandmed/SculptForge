---
fixed: **AI tools in Live mode**: a tool that ran for minutes (a big export) could end with "AI tool disconnected": while the window worked, the link didn't answer the AI tool's pings or tell it the call was still running. It now answers at once, sends progress for calls that ask for it, and drops a call the AI tool cancelled before it started (Reported by Ohmio).
fixed: **Fill with material channels**: `paint_fill` on a Part painted into a texture wrote the base colour only. It now also fills the channels `paint_material` set (metallic, roughness, height...) on the active layer, with the same strength and mask, in one undo step (Reported by Ohmio).
added: **Viewport shading for AI tools**: `viewport_shading` (Lit Sphere or PBR, environment, exposure, tone map) is on the tool list an AI tool reads before it connects, not only after (Reported by Ohmio).
testers:
  - Any OS: Preferences > AI > Let AI tools control this window on; from an AI tool call live_connect, open a 1.6M-triangle Part and export_ply it: the call returns and the window keeps the link.
  - Any OS: a texture with Metallic and Roughness turned on, paint_material metallic=1 roughness=0.2, paint_fill color=#c0c0c0: the Metallic channel view shows the whole Part metal, and Undo takes both back.
---
Progress needs the AI tool to send a progress token with the call; its pings and cancels are answered whether it does or not.
