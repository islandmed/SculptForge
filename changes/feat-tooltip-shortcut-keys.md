---
whats_new: **Tooltips show the key**: hover Size, Intensity, Falloff or any button and its tooltip names the key, like "Size (S)", following your own key bindings.
added: **Shortcut keys in tooltips** (thanks to DorienG on Discord): hovering a control that has a key shows it after its name, "Size (S)", for the
  Size, Intensity, Falloff and Colour intensity sliders and every toolbar, shelf and panel button. The key is read when the tooltip is
  drawn, so a rebind in Preferences > Hotkeys or the Classic sculpting keys, Blender or Maya setups show their own key; a control
  with no key shows its name without parentheses. The key text is not translated.
testers:
  - Any OS: hover the Size slider (Draw palette or Quick Menu) and wait: "Size (S)". Preferences > Hotkeys, rebind Size to J, hover again: "Size (J)".
  - Preferences > Input > Blender: Size shows "Size (F)"; back to SculptForge keys: "Size (S)".
  - Hover a shelf button with a key (a brush): "Name (key)". A button with no key shows no empty parentheses.
---
Plain hover tooltips for controls with a key: `ui::ShortcutTooltip` (Ui.cpp), called by HelpText / HelpAction and the shelf tiles; sliders'
fixed key strings now read the action (`ui::HelpTextKey`). Test: tests/ui/tooltip_shortcut_keys.sfui.
