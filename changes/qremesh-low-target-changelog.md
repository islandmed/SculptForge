---
added: **Quad Remesh**: **Target Quads** goes down to 16 (it stopped at 100), for very simple blockout meshes. A box or a
  ball takes 16 quads; a head or creature blockout needs about 70 for a clean layout, so a lower number is raised until
  it holds and the status line says so. The **50%** button and scripts (`qremesh`) take the same floor. Requested by
  _wacom on Discord (shipped in 0.16.5 without a CHANGELOG entry).
tour: none (the CHANGELOG line for a change 0.16.5 already shipped)
---
The 0.16.5 note (changes/feat-qremesh-low-target.md, commit 8ce92b9c4) had `whats_new:` but no `added:`, so the CHANGELOG section
missed the line while What's New and the launch kit named it. No whats_new here: the guide already has it. The new check is in
assemble_notes.py --check (a note with whats_new/highlight needs an entry) and notes_names.py (launch text vs CHANGELOG).
