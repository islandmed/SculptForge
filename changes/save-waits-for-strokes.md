---
fixed: Saving a heavy sculpt (2 million points and more) right after quick strokes could leave out the stroke drawn last, since 0.13.6: with two strokes still being placed when saving by button, menu, script or AI tool, with three or more also by Ctrl+S. Every save and export now waits for all strokes, and says so.
fixed: The unsaved mark stays until the file has every stroke. It could say "saved" while the last ones were still being placed.
fixed: The recovery copy is also written when the app goes to the background in the middle of a stroke, and closing asks while a new model's first stroke is still being placed.
fixed: When another program holds a project file open, the old file stays as it was and the new one is kept beside it, with a message that names it. Since 0.12.15 the new one was copied over the old, which a full disk could cut short.
fixed: Saving a project on a full disk says so and leaves no half file behind.
---
iPad testers: not shown on a device. On a heavy model, draw a long stroke and swipe to the app switcher at once; after coming back, or after the app was ended there, the stroke must be in the sculpt. A long finish that runs into the background is the risk left.
