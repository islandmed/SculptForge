---
fixed: **Ctrl brush picker**: the Mask brushes flyout (Ctrl+click the Brush tile, or Ctrl+B) no longer cuts off the fifth tile, **Polyline Mask**. The flyout now sizes itself from its tiles and wraps to a second row in a narrow window, and the tile names wrap onto two lines so **Lasso Mask**, **Rectangle Mask** and **Circle Mask** read in full. Reported by ionselat.
testers:
  - Any OS: hold Ctrl and click the Brush tile in the left shelf: all five mask tiles (Mask Pen to Polyline Mask) are fully inside the panel, with their full names under them.
  - Set Preferences > Interface > UI scale to 150% and repeat, then hold Ctrl+Shift and click the Brush tile: the eight selection and Cut tiles are all inside.
  - Phone or small tablet: the tiles wrap to a second row instead of running past the screen edge.
---
Before: the flyout's width was a fixed four tiles (five for Ctrl+Shift) from before Polyline Mask. Now it is sized from the live list and wraps to the window; the tile name wraps at its spaces (AssetTile labelLines). Test: held_flyout_tiles (1440, 2880, UI scale 100/125/150) and held_flyout_narrow (640 wide) count the tiles inside the flyout's window.
