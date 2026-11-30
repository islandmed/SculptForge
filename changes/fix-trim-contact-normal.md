---
whats_new: **Trim follows the surface under the pen**: a big Trim brush no longer cuts the far wall of a cavity or a slot, or surface turned well away from where you touch; turn it off with **Trim follows contact** in **Sculpt > Brush**.
fixed: **Trim** cut the far wall of a cavity or slot when the brush was wider than it. It now weighs each point by how much its surface faces the way the surface under the pen does: full strength within 20 degrees, none from 45, so the far wall of a deep cavity or a slot stays put. Shallow grooves (walls under about 20 degrees) still cut as any plane cut does. Flat and gently curved surfaces cut as before. **Sculpt > Brush > Trim follows contact** (on by default; in Classic it shows with **Show newer menu rows**). Independent of **Front faces only** and **Contact facing**.
testers:
  - Cut a deep slot or groove into a sphere, then Trim along its edge with a brush wider than it, the pen on one wall: the opposite wall stays where it was.
  - Trim over a plain sphere or a flat plane: the cut looks as before. Turn **Trim follows contact** off to compare.
---
Brief: trim-contact-normal (p2 fix). Trim only; Clay, Clay Block and Flatten keep the opt-in Contact facing option. Shallow grooves are a follow-up.
