---
fixed: Masking, clearing a mask and undoing one no longer holds the view up on a very dense model: every point of it was prepared for the graphics card again, though a mask moves none.
---
Mesh::maskOnlyDirty: every mark since the last upload came from a mask, so Renderer::sync packs no vertex; a mask marks only the vertices it changed. Any other mark takes it back.
Tests: test_masking.cpp (incl. an invariant on the 1.3M sphere), tests/ui/mask_packs_nothing.sfui (part_packed_slots). 28M, longest frame: mask undone 255..269 -> 119..121 ms, cleared 220..233 -> 74..75, masked again 447..463 -> 188..191.
