---
fixed: **MCP `batch`**: a Part appended from a file (OBJ, STL, PLY, GLB, FBX, USD, a project) rolls back like a primitive when a
  later command fails, and so does everything after it, so a Boolean chain with cutters from files is all or nothing.
  Checkpoints made before such an append stay valid too. Showing, hiding, shading and folders of Parts, and Parts made by
  Forge Spheres, mannequins or Extract, also roll back. A command that can't be undone (a new scene, an open, merging or
  splitting Parts, splat edits, or a macro that holds one of these) is now refused before the batch runs anything: call it alone, or pass
  `stop_on_error: false` to run them all without a rollback
  (#266, reported by @SurrealByDesign).
testers:
  - Headless MCP: a batch of part_append path=cutter.obj, boolean_parts, part_rename, then a Boolean with a Part that doesn't
    exist. The reply says "Rolled back: the scene is exactly as before the batch".
---
Cause: the "history was cleared" counter was one for the whole process, and part_append loads a file through a scratch
Document whose own first mesh clears its (empty) history. The counter is now each Document's own (Document::historyEpoch).
Behaviour change: a batch holding new_*, open*, a merge or a split needs stop_on_error=false; before, it ran and could not be
rolled back.
