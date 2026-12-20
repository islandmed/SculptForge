---
whats_new: **Search help** (Ctrl+Shift+/) opens on every keyboard layout, including when Windows switches the input language on Ctrl+Shift.
fixed: **Search help** (Help menu, Ctrl+Shift+/) did nothing for a member on 0.16.17: a shortcut written with a punctuation key now also matches by where the key is (the character it has on a US keyboard), after the character it types, so a layout switched by Ctrl+Shift or a slash key that types another character still reaches it. A Ctrl+Shift press that has not moved gives way to a shortcut typed meanwhile, so the release no longer hides or shows anything.
tour: none (a shortcut fix, no slide)
testers:
  - Windows with two input languages (Ctrl+Shift switches them): press Ctrl+Shift+/ in the viewport; Help opens with the cursor in Search help.
  - Russian, German and French layouts: the same key opens it; F3 and Ctrl+Shift+P still open the Command palette.
---
Tests: tests/test_actions.cpp action_search_help_key_on_every_layout, tests/ui/search_hotkey.sfui.
