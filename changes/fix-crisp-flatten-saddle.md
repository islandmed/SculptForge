---
fixed: Crisp Flatten with its plane locked no longer folds the surface into spikes when a stroke climbs over a rising form: the deeper the plane lies under the surface, the gentler the cut's wall, so it never stands past upright and folds over. Ridges and chamfers keep their crisp edges.
testers:
  - Any OS: Brush > Hard Surface > Crisp Flatten, start a stroke in a dip and drag it up over a rise well above where it started (a cheek onto the nose, the side of a sphere up to its top); the cut's walls slope and show no spikes, specks or folded triangles from a grazing angle.
  - Same brush across a flat area and a sharp ridge: the facet stays flat and its edge as crisp as before.
---
The wall band of a locked crisp cut (Sculpt.cpp, kWall) widened to three times the cut's depth but stopped at one radius, so a cut deeper than a third of the radius stood steeper the deeper it went and folded past two radii (geometric invariants, Crisp Flatten on a saddle: 2732 flipped triangles, 290 edge spikes on every platform). The band now widens without that cap, from the tip's own band at the depth where it starts (no step in the weight, which left rim spikes), so cuts up to that depth keep the crisp edge they had. crisp_flatten_invariant is a normal check again (no kKnown entry); crisp-edge recipes take a spike limit of 0.3 (their hard rim reads 0.26-0.28, folds 0.7 and up).
