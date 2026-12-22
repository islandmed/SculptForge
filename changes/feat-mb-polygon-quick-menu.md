---
whats_new: **Polygon menu** (<kbd>Shift</kbd>+<kbd>Q</kbd>, a right click in Polygon mode, or hold the pen or a finger still): Points, Edges or Faces, selection helpers, **Shortest path** and the operations right at the pointer.
highlight: Polygon menu at the pointer, with Shortest path
tour: none (a menu for an existing mode)
queue: 1575858629628792892
open: polygon.menu
added: **Polygon menu** (<kbd>Shift</kbd>+<kbd>Q</kbd>, Search, or **Tool > Polygon > Polygon menu**): a small menu at
  the pointer with Points / Edges / Faces, the selection helpers and the operations for what is picked. In Polygon mode a
  right click, or a finger or the pen held still on the view, opens it too (thanks tpqz.draw on Discord).
added: **Shortest path** in Polygon mode: with two points, edges or faces selected, selects the shortest way between
  them (`poly_select op=path`).
testers:
  - Tool > Polygon mode on a box: Shift+Q, pick Edges, select two, Shortest path; good: a connected run of edges.
  - Tablet: hold the pen still on the model in Polygon mode; good: the menu opens and nothing gets selected.
---
