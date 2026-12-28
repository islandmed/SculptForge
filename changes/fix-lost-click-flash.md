---
fixed: After Search help's "Show me", a panel in a window of its own could stay stuck on the control it had shown
  and not scroll. It scrolls freely again.
---
The flash's state held one ImGui context's time: a panel window (and the test server's next script) counts from zero,
so the flash never ended there and pulled the panel back every frame. One SDL clock now, scrolling in the first draws
only, and the state is cleared between scripts.
Tests: ui_show_me_detached (both orders); ui_serve_leftovers (levels_freeze, levels_rebuild, geometry_groups after
help_search_shots). All red without the cure.
The touch hints' start times were file statics of the same kind: now the app's own (sculpt_hint_phone twice in one server).
