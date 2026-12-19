---
whats_new: **Hide or show many Parts at once**: in the Parts list, drag down or up the eye column to show or hide every row you pass, or Alt+click an eye to show only that Part (click again to bring the others back). On touch or pen, rest on an eye for **Show only this / Show all**.
highlight: Drag down the eyes to hide many Parts
tour: none (a Parts list gesture, no slide)
queue: 1583636003820933210
added: **Eye column gestures** (Parts panel): press an eye and drag down or up to set every row you pass to the same
  state in one undo step; Alt+click an eye shows only that Part (Solo from the eye) and again brings the others
  back; a long press with a finger or pen opens **Show only this / Show all**. New commands `part_visibility_set`;
  `part_solo` takes an optional Part. Thanks tysoares on Discord.
testers:
  - Parts list with 6+ Parts: press an eye and drag down over three rows; they all hide (or show) together, and one Undo restores them.
  - Alt+click the eye of one Part: only it stays; Alt+click it again and the others come back (a Part hidden before stays hidden).
  - iPad or touch screen: rest a finger on an eye for half a second; the menu shows Show only this and Show all.
---
Requested on Discord; folder eyes are unchanged.
