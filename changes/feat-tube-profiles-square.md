---
whats_new: **Star tubes and rounded squares**: **Tool > Tube > Shape** has a new **Star** profile with 3 to 12 **Star points**, and **Square** gets a **Corner** slider that rounds its corners from sharp to a full circle.
highlight: Tube: star profile and rounded square corners
added: **Star** tube profile and **Corner** for Square (Tool > Tube > Shape): a star-shaped cross-section with 3 to 12 points (`tube_set profile=star star_points=`), and a square whose corners are rounded from sharp (0) to a circle (1) (`corner=`). Both turn with the curve like the other profiles, mirror exactly with symmetry X, and are saved with the project.
testers:
  - Any OS: Tool > Tube > Shape > Star, draw a tube; drag Star points from 3 to 12 and Turn; undo each.
  - Any OS: Tool > Tube > Shape > Square, drag Corner from 0 to 1 on a bending tube; the corners round off, the flat sides stay flat.
---
Square, Triangle and Ribbon already shipped in 0.14 (Ribbon is the flat strap, Thickness sets how flat); this adds Star and Corner.
