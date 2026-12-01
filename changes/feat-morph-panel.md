---
whats_new: **Morph panel** (Tool > Morph): store a Part's shape, then blend back to it with the Morph slider, per axis with Width, Height and Distance, or snap onto it with Project Morph.
highlight: Morph panel: store a shape, blend back to it
added: **Morph panel** (Tool > Morph): Store Morph Target and Delete Morph Target (per Part, saved in the project, one
  undo step each), a live Morph slider from the current shape (0) to the stored one (1), Width / Height / Distance
  sliders for the share of the move along X / Y / Z, Apply, and Project Morph (each vertex onto the stored shape's
  surface within Reach). The target is the one the Morph brush pulls toward, apart from sculpt layers. Commands
  `morph_store`, `morph_delete`, `morph_apply` and `morph_project` for scripts and the AI assistant.
testers:
  - Any OS: sculpt a Part, Tool > Morph > Store Morph Target, sculpt a bump; drag Morph from 0 to 1, the bump flattens to the stored shape; Ctrl+Z puts it back in one step.
  - Any OS: set Width to 0 and Apply, the surface keeps its X positions; Project Morph with a small Reach snaps nearby detail onto the stored shape.
---
