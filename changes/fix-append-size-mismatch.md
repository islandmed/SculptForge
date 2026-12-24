---
whats_new: **A model you add is always seen**: when an imported file lands inside the start sphere or behind your sculpt, or is far smaller or larger, the view frames it and a line offers **Scale to fit** or **Keep real size**.
tour: none (a fix, no slide changes)
fixed: A model added with **Append** could vanish: a print-size STL (196 mm is 0.196 units) sat inside the start sphere
  with nothing to see. The untouched start sphere now steps aside (hidden, not deleted); with your own work in the scene
  the new Part is shown alone. The view frames it, **Scale to fit** matches it to what was there, **Keep real size** (the
  size in the file) stays as it is, and one Undo takes the import back.
testers:
  - Start the app, Parts > Append > From file, pick a small STL (10-20 cm): you see it, with the line below the view.
  - Press Scale to fit: it becomes about the sphere's size; Undo twice brings the sphere back alone.
---
