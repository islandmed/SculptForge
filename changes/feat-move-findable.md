---
whats_new: **Move Surface** pulls only what is connected along the surface (one lip, one finger), and **Move Group** pulls only the face group you start on: both are in the Move brushes, ready with one click.
added: **Move Surface** and **Move Group** brushes (the Move family and Sculpt > Brush): Move limited to the surface connected to the point pressed, or to the face group pressed, with nothing to set up (asked for by RichardAMcC).
testers:
  - Any OS: New head or sphere, pick Move Surface (Sculpt > Brush), pull one side of a narrow gap: the other side stays.
  - Any OS: make face groups (Tool > Face Groups > By normals), pick Move Group, drag near a group border: only the group you started on moves.
tour: none (two brushes in the Move family)
---
Core: BrushType MoveSurface/MoveGroup, isMoveBrush and moveTraits (core/Sculpt.h). Tests: tests/test_surface_falloff.cpp.
