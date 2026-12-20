---
whats_new: **My Panel** on its key stays as tall as what it holds: fold or unfold a section in it and the window follows, until you size it yourself.
tour: none (a fix, no slide)
fixed: **My Panel** (the window on its key): it kept the height of its first frames, so a section folded in it left an empty band and one unfolded in it scrolled behind a scrollbar. It now fits what it holds again whenever that changes, until the window is resized by hand.
member_request: true
testers:
  - Windows or Linux: put a section (Tool > Masking, Alt+drag its title) and two buttons into My Panel, press the My Panel key (F4). Fold and unfold the section in the window: it grows and shrinks to fit, no scrollbar over a short section, no empty band under a folded one.
  - Drag the window's edge to size it: it keeps that size (and no longer follows the content).
  - Stacked, Free grid, and as a popup (My Panel > Settings): no blinking when it opens, when you hover its buttons or when you resize it.
---
Reviewers: the reported "flickers sometimes" was NOT reproduced as a layout ping-pong. The new watch_layout / layout_flips /
layout_pingpong checks (tests/ui/my_panel_stable*.sfui) compare every My Panel rect frame to frame, over: the docked panel, the
key's window (stacked, free grid, fitted, resized by its edge at 100 % and 200 %), the popup, a detached panel window (offscreen it floats
inside the main one), 40 entries (taller than the window), sections and single controls, Alt held (cells show). All hold 0 flips and 0
ping-pongs. Real second OS windows (Windows) draw outside what the harness can see; if the reporter still sees it there it is the
window's rendering, not the layout. The fix itself (the window following its content) is the one defect the new frame checks found.
