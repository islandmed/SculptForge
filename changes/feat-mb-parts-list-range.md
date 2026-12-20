---
whats_new: **Parts list selection**: Shift+click a Part to select the range from the last one you clicked, Ctrl+click to add or remove one. Drag any selected Part to move them all together, or use right-click > Folder > Move to Folder for all of them (one undo step). The list scrolls by itself when you drag a Part to its top or bottom edge. Ctrl+Shift+click a Part to Solo it.
highlight: Select a range of Parts, drag them together
tour: none (the Parts list, no slide)
member_request: true
queue: 1580617862064775188
added: **Parts list: range select, drag together, edge scroll, Solo** (Tool > Parts). Shift+click selects the Parts from the last row clicked to this one; Ctrl+click adds or removes one (as before); right-click > **Select up to here** does the same for touch and pen. Dragging any selected row moves the whole selection (the Parts keep their order and land together beside the row you drop on, or inside the folder you drop on), and **Folder > Move to Folder**, **New folder** and **Out of the folder** act on all of them, each as one undo step (moving a Part into or out of a folder can be undone now). While you drag a row, the list scrolls by itself near its top or bottom edge, faster the closer the pointer is (pen and touch drags too). Ctrl+Shift+click a row to Solo that Part; click it again to show the others again (Ctrl+Shift+click in the view still isolates a face group). The commands `part_reorder` and `part_set_folder` take `indices` for several Parts. Thanks wacom and rand_gogh on Discord.
testers:
  - Any OS: New sphere, Append four more Parts. Click the first Part, Shift+click the fourth: the rows between are highlighted. Drag one of them below the fifth row: all four move together, in order. Ctrl+Z puts them back in one step.
  - Any OS: with Parts selected like that, right-click one > Folder > New folder: all of them go inside it. Undo takes them out again.
  - Any OS: add 20 Parts so the list scrolls; drag a row to the bottom edge of the list and hold: it scrolls by itself, faster the nearer the edge.
  - Any OS: Ctrl+Shift+click a Part in the list: only it stays shown. Ctrl+Shift+click it again: the others come back. Ctrl+Shift+click on the model still isolates a face group.
---
Overlaps: parts-eye (eye column gestures) is already on main; Shift on the eye column is untouched by Shift on a row.
