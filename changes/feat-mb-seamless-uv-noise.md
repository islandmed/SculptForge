---
whats_new: **Patterns through UVs**: in the **Noise** window turn on **Through UVs**, or add a **Pattern** effect to a
  Fill layer, and an alpha tiles along your UVs with no seam at island borders.
highlight: Patterns through UVs with no seams
tour: none (an option in two existing panels)
added: **Through UVs** in the Noise window (Alpha type) tiles the alpha along the Part's UVs, and Fill layers have a new
  **Pattern** mask effect that does the same in the texture. The borders between UV islands are joined by the edges
  they share, so no seam shows. Thanks Hameron on Discord.
member_request: true
queue: 1583090332437053500
testers:
  - A Part with UVs: Tool > Reshape > Noise > Make Noise, Alpha, one from a family at the top of the list (Goosebumps) or a picture of yours that tiles, Through UVs, then Apply. No line along the UV seams.
  - With a texture: Tool > Paint Layers > + Fill Layer, Add mask effect > Pattern. No line along the UV seams.
---
