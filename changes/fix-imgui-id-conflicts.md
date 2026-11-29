---
fixed: a red "Programmer error: 2 visible items with conflicting ID!" message appearing over the Brush panel while a custom brush's "Edit recipe" section was open (Front faces only was in the panel and in the recipe), and over the "Paint into: Vertex | Texture" switch when two paint panels share a tray. Each now has its own scope, and the interface's internal debug messages are shown only in developer builds and tests, never in a release. Reported by Tpqz_ on Discord.
---
UI tests now fail on any two items sharing an ID (every script, plus tests/ui/sweep_ids.sfui over every palette and floating panel).
