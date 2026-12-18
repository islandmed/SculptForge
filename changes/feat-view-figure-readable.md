---
whats_new: **A View Figure that reads**: a calm head with a strong brow, a nose wedge, a jaw and ears sits in the corner under the compass by default, bigger and sharper, with a built-in **Anvil** too; a right click on it picks Head, Planar head, Skull, Anvil or Model, or hides it (**Draw > Camera > View Figure** brings it back).
tour: none (a small change to a corner widget, no slide)
member_request: true
queue: 1574335957002485801
changed: **View Figure** (Draw > Camera) is shown by default for a new profile (a saved choice is kept), about 60% bigger and scales with Gizmo size. It is shaded per pixel (a bright upper-left key, a deep terminator, a soft ambient, a thin rim and outline) instead of per triangle. The head is a calm clay head from our own CC0 starter head with its big forms (brow, nose, jaw, chin, ears) pushed out and no eye or lip detail; the skull is made of flat planes. **Planar head** is an extra choice: a head hand-modelled from about three hundred flat planes, for those who read a head by its planes.
added: **Anvil**, a built-in View Figure beside **Head**, **Planar head**, **Skull** and **Model** (Draw > Camera > View Figure): the horn is its front, with a flat face on top, a waist and a foot, made in SculptForge. Saved in the preferences like the others.
added: **Right-click the View Figure** to pick Head, Planar head, Skull, Anvil or Model in one click, or to hide it: a labelled **Show View Figure** button then waits where it was for a few seconds, and **Show View Figure** is also in Search (F3) and under Draw > Camera > View Figure.
fixed: the **Anvil** choice (and the figure choice generally) is now kept between sessions.
testers:
  - Any OS, new profile: the head is in the corner under the compass; turn the view, the lit side and the outline follow; Draw > Camera > View Figure turns it off and on.
  - Any OS: right-click the figure: the menu lists Head, Planar head, Skull, Anvil, Model (a tick on the current one) and Hide View Figure; a right-drag on it still turns the view. Restart: the choice is kept.
  - Any OS: pick Anvil, then Skull, Head and Model; each reads at Small, Medium and Large gizmo size; clicking the figure still snaps to the nearest side view.
  - Both light and dark canvas backgrounds: the outline and the lit edge keep the figure separate from the background.
---
Requested by tpqz.draw on Discord (#member-requests, December Member Request; first asked in #ideas, a 60 px thumbnail of the old head).
Meshes are baked by tools/view_figure/bake.cpp (src/core/ViewFigureData.cpp, generated) from our CC0 starter head and boxes: a better head is a data swap.
The picture is shaded in software (renderViewFigure, 3x supersampled) only when the view or size changes, then drawn as one texture.
kViewFigureShownByDefault (Config.h) is the one switch for "on for a new profile".
