---
fixed: **Parts list**: a Linked Duplicate's link badge (the chain and its count) now sits on the Part's thumbnail instead of at the end of its name, where it printed over the last letters ("Sphere 2 link" read as garbled text with a "+1" after it); names keep the whole name column, and one too long for it ends in "..." instead of being cut through a letter. Merge Down and Linked Duplicate themselves add no extra piece (checked by a test).
---
Reported by wacom on Discord (#members, beta.1): after Merge Down of two Parts and a Linked Duplicate of the result, the
Linked Duplicate "has a +1 X attached". The geometry is right (the merged Part and its link hold the same 2 cubes, the
scene's triangle count is unchanged: tests/test_parts.cpp part_merge_down_then_linked_duplicate_adds_nothing,
tests/ui/merge_down_linked_dup.sfui); what showed was the link badge drawn over the name; it now sits on the thumbnail corner. "Keep symmetry when splitting
Parts" (the member's other ask) is the queued idea and is not part of this fix.
