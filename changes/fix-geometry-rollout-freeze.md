---
fixed: A freeze after every stroke while Tool > Geometry was open on a dense Part: Merge by Distance counted the points that would merge on the main thread after each stroke (about 0.1 s per 650,000 points), and the panel measured the Part and counted its polygons every frame. A big Part is now counted on a worker once it has been still for a moment, and the rest is kept until the mesh changes.
---
Tool > Geometry (PanelMeshCheck.cpp, PanelRetopo.cpp); new UI test geometry_rollout_stroke.
