---
fixed: On heavy models the view hesitates less when you turn it right after a stroke.
---
- Renderer: drawView keeps the target used before (a moving view of a big model is drawn without antialiasing, one at rest with it) and swaps the two; making and deleting one at every turn waited for the graphics card.
