---
whats_new: **Relax Surface** brush and **Keep shape** for Relax: even out stretched, pinched triangles without losing the shape or the detail, optionally pulled toward a stored shape.
highlight: Relax Surface: clean up topology, keep the shape
added: **Relax Surface** (a brush) evens out stretched and pinched triangles without changing the shape: each vertex slides along
  the surface toward the middle of its neighbours and is put back onto the surface as the stroke found it, so a groove keeps
  its depth. Intensity is how much; the mask and symmetry work as for any brush; not on Micro levels, and Dynamic topology does not remesh under it.
  The whole-Part **Relax** step in Tool > Reshape > Stack gets **Keep shape** (every pass snaps back onto the Part's surface).
  **Store shape for Relax** (one per Part, saved in the project) lets both go onto the nearest point of the stored shape's
  surface instead (**Snap to stored shape** on the brush, **Stored shape** on the step). Commands `relax_store_shape`,
  `relax_delete_shape`, and `keep_shape` / `stored` on `deform_relax`.
member_credit: @_wacom
testers:
  - Any OS: Crease a deep groove across a sphere, then paint Relax Surface over it with Intensity near 100; the triangles around the groove even out and the groove stays as deep.
  - Any OS: Tool > Reshape > Stack > Add step > Surface > Relax with Keep shape on; Apply; compare with it off.
  - Any OS: Brush > Store shape for Relax, sculpt a bump, paint Relax Surface over it with Snap to stored shape on; the bump goes back toward the stored form.
tour: none (a brush and a Relax option, no slide)
---
