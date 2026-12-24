---
whats_new: **Tube**: **Spiral** groups Twist, Spin and Spread and can set them for the whole tube, start to end or point by point; **Subdivide** makes the tube denser before Bake.
highlight: Twist and spread a tube point by point, subdivide before bake
tour: none (extra controls in Tool > Tube)
added: **Tube spiral and subdivide** (Tool > Tube): **Spiral** groups Twist, Spin and Spread; **Along the tube** takes their values
  from the whole tube, its start and end, or each point (`tube_set along= twist_end= spin_end= spread_end=`, `tube_set_point twist= spin= spread=`);
  **Subdivide** halves the edges while the points stay editable (`tube_set subdiv=`). Thanks Artizmo on Discord.
member_request: true
testers:
  - Draw a braid, Spiral > Start and end, Spread at start 0.1, at end 0.9: tight at one end, open at the other; undo steps back.
  - Draw a ribbon, Spiral > Each point, select the middle point, Point twist 90: it turns there only.
  - Subdivide 2 then Bake: the mesh is much denser than at 0.
---
Core: Tube.cpp (spiralAlong, tubeSetAlong), Mesh.h. UI: PanelTube.cpp. Tests: tests/test_tube.cpp, tests/ui/tube_spiral.sfui.
