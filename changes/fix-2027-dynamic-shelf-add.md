---
whats_new: **Add to a shelf shows where it went**: in the 2027 interface, **Add to the top shelf** (right-click or long-press a control) puts it right after the tools, where you can see it, and it flashes; a folded shelf opens for it, and the status line says when it sits under a button.
whats_new: **Dynamic in the bar's More**: the 2027 bar's **More** has **Dynamic** (and its **Detail** while it is on), each with a star that puts it on the bar. **Solo** has its own button beside the view buttons again.
tour: none (shelf and bar details, no slide)
fixed: 2027 interface: **Add to the top shelf** put the item at the end of the tool row, behind its **Options** button, and the status line still said "Added to the shelf"; adding to the left shelf or the brush row, which this layout folds, landed out of sight too. An added item now goes where it shows, flashes, an item already there moves instead of being added twice, and the status line names the shelf (or the button it is under, or why it does not show).
fixed: 2027 interface: **Solo** was hidden inside the **View** button; it is a button of its own on the view rail again.
fixed: With the Blender or Maya keys, the Brush palette still said **Invert (Alt)** and the Add / Sub help said Alt flips a stroke; both now name Ctrl, the key those styles invert with.
added: The 2027 bar's **More** holds **Dynamic** (dynamic topology) beside **Detail**, each with a star that puts it on the bar.
testers:
  - 2027 interface (desktop): Sculpt > Draw & Tablet, right-click **Dynamic** > **Add to the top shelf**: it shows right after the tool buttons and flashes; the status line says "Added to the top shelf".
  - 2027 interface: right-click any control > **Add to the left shelf**: the folded left shelf opens and the control flashes there.
  - 2027 interface: the bar's **More** > star beside **Dynamic**: Dynamic appears on the bar. **Solo** is beside the view buttons at the top right.
  - Preferences > Input > Blender: Brush palette shows **Invert (Ctrl)**.
---
Reported in #ui-next-gen, 12-21. The bar slot for Dynamic is new in this version.
