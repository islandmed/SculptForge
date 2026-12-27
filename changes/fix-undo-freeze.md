---
whats_new: **Undo on very dense Micro levels**: undoing or redoing a big stroke on hundreds of millions of fine triangles no longer freezes the window for many seconds.
tour: none (a fix, no slide)
fixed: **Undo, redo and Move on dense Micro levels**: the window froze until every changed fine triangle had its shading again (13 seconds on a
  450-million level). The changed surface now shows at once, and its stored shading follows over the next moments while you keep working.
  With Focus Detail, an undo no longer leaves the old stroke's shading on close-up detail for a moment.
testers:
  - A Part with a Micro level of 100 million fine triangles or more: one stroke with a big brush, then undo and redo; the view changes at once, and nothing flickers or jumps afterwards.
  - Undo, turn the view straight away, then sculpt on; no patch shows the stroke you took back.
  - The same with a glass Part in the PBR view, on a Mac if you have one.
---
