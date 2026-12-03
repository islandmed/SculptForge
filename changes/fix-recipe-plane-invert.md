---
fixed: **Brush Lab recipes with a Scrape or Fill plane now follow Invert** (Alt, the pen's eraser end): an inverted Scrape fills the low spots and an inverted Fill scrapes the high ones, as the built-in brushes flip. Before, an inverted Scrape brush kept cutting only the high spots and never filled. Reported by a member.
testers:
  - Any OS: Brush Lab, a recipe with Plane = scrape (or a Brush Pack's Scrape brush); stroke over a dip and a bump: the bump flattens. Hold Alt and stroke again: the dip fills and the bump stays. Plane = fill is the other way round.
---
Clay and Flatten recipes are unchanged (Clay already flips through its sign; Flatten has no side to swap).
