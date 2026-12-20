---
fixed: A saved layout with a huge My Panel cell number (a damaged or hand-edited file) no longer overflows when it loads; the cell is clamped to the grid.
tour: none (a file-load guard, no slide)
---
Clamps col/row as double before the int cast in UiLayout fromJson; non-finite values go to 0 (+inf to the last cell).
