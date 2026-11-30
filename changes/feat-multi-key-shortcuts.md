---
whats_new: **Same key twice**: a two-key shortcut can be one key tapped twice, like A then A (Preferences > Hotkeys, the >> button).
highlight: Bind a key tapped twice (A then A)
member_request: true
added: **Same key twice as a shortcut** (Preferences > Hotkeys, the >> button beside an action's key): A then A, a double tap
  inside the Two-key window with the key let go between the two presses. A held key (or its repeat) is one press and
  never a double tap, a single A still runs on its own once the window is up when nothing else follows, and the same key
  with other modifiers (A then Shift+A) is still not a sequence. The Hotkeys list says in the key's help when a key waits
  for a two-key shortcut.
testers:
  - Windows: Preferences > Hotkeys, click >> beside an action, press A twice; tap A twice quickly runs it, hold A does not, a single A still runs its own action after the Two-key window.
---
Follow-up to the two-key shortcuts of 0.12.8 (member request: A then A).
