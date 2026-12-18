---
whats_new: **A View Figure that reads**: the head now has a strong brow, deep eyes, a nose, lips and a chin, lit and outlined so it shows at a glance; there is a built-in **Anvil** too, and a right click on the figure picks Head, Skull, Anvil or Model (**Draw > Camera > View Figure**).
highlight: A View Figure that reads at a glance
tour: none (a small change to a corner widget, no slide)
member_request: true
queue: 1574335957002485801
changed: **View Figure** (Draw > Camera): the default head is redrawn as a face that reads in the corner at any gizmo size: a strong brow, deep eye sockets, a long nose, lips and a chin. All figures (head, skull, your own model) are lit by a key light, a fill and a rim and darkened in their hollows, with a dark outline; the corner was a soft, nearly featureless egg before.
added: **Anvil**, a built-in View Figure beside **Head**, **Skull** and **Model** (Draw > Camera > View Figure): the horn is its front, with a flat face on top, a waist and a foot, made in SculptForge. Saved in the preferences like the others.
added: **Right-click the View Figure** to pick Head, Skull, Anvil or Model in one click, or to hide it (Draw > Camera > View Figure shows it again).
testers:
  - Any OS: Draw > Camera > View Figure on; the head shows eyes, nose, mouth and chin; turn the view, the lit side and the outline follow.
  - Any OS: right-click the figure: the menu lists Head, Skull, Anvil, Model (a tick on the current one) and Hide View Figure; a right-drag on it still turns the view. Restart: the choice is kept.
  - Any OS: pick Anvil, then Skull, Head and Model; each reads at Small, Medium and Large gizmo size; clicking the figure still snaps to the nearest side view.
  - Both light and dark canvas backgrounds: the outline and the lit edge keep the figure separate from the background.
---
Requested by tpqz.draw on Discord (#member-requests, December Member Request; first asked in #ideas, a 60 px thumbnail of the old head).
Own formulas only (displaced sphere, bent cube): no third-party mesh. Per-frame cost: same triangle bound (4000), the hollows and
neighbour table are built once with the figure; the outline is a few hundred lines.
