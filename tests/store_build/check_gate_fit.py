#!/usr/bin/env python3
"""ui_store_gate_fit_WxH: on a store build's membership screen nothing is cut off (cto 12-13).

  check_gate_fit.py APP OUT WIDTH HEIGHT DENSITY%

One device (its pixels and Android density, or an iPad's points x2): every interface language with the usual price and with a
long one, no label or line of the screen wider than its place (clipped_labels@StoreScreen; a price cut off a buy button is a
store-review fault). Then the longest language is swiped to the foot and the last button tapped: everything stays reachable.
Last, the Save name sheet the screen's own Save As opens, in every language, also asking to replace a file.
Needs a billing build (the desktop stand-in store).
"""
import os
import subprocess
import sys

LANGUAGES = ("es", "en", "fr", "de", "it", "pt-BR", "ru", "ja", "ko", "zh-CN", "zh-TW")


def main():
    app, out, width, height, density = sys.argv[1:6]
    os.makedirs(out, exist_ok=True)
    flow = ["run new_sphere subdivisions=3", "run subdivide",  # (unsaved work: the "save first" line shows too)
            f"touch_display {width} {height} {density} fresh", "ui_scale auto", "env SF_STORE_FAKE_GATE 1", "wait 1.0",
            "expect_text SculptForge on this device is for members."]
    for name, price in (("short", "US$4.99"), ("long", "US$ 1.234,99")):
        flow += [f"env SF_STORE_FAKE_PRICE {price}", "wait 1.0"]
        for language in LANGUAGES:
            flow += [f"ui_language {language}", "expect_value clipped_labels@StoreScreen == 0", f"shot {name}-{language}"]
    flow += ["ui_language es"]
    for y in (0.8, 0.6, 0.5, 0.4, 0.7, 0.6):  # (a swipe that starts on a button doesn't scroll: some start on text)
        flow += [f"touch_drag_at 0.5 {y} 0.5 {y - 0.35:.2f}", "wait 0.6"]
    flow += ["shot foot-es", "dialog_answer cancel", 'touch_tap "Exportar GLB...##store.export_glb"', "wait 0.5",
             "expect_value dialogs_requested == 1",
             # The name sheet from this screen's Save As (a phone's, shown on a desktop): saved once, so it asks to Replace.
             "save_name_sheet saved", 'touch_tap "Guardar como...##store.save_as"', "wait 0.6",
             "expect_value save_name_open == 1", 'touch_tap "Guardar##savename.save"', "wait 1.0",
             "expect_value save_name_open == 0", 'touch_tap "Guardar como...##store.save_as"', "wait 0.6",
             "expect_value save_name_open == 1"]
    for language in LANGUAGES:
        flow += [f"ui_language {language}", "wait 0.3", "expect_value save_name_open == 1",
                 "expect_value clipped_labels@SaveSheet == 0", f"shot sheet-{language}"]
    flow += ["ui_language es", "wait 0.3", 'touch_tap "Cancelar##savename.cancel"', "wait 0.6",
             "expect_value save_name_open == 0"]
    script = os.path.join(out, "gate_fit.sfui")
    with open(script, "w", encoding="utf-8") as f:
        f.write("\n".join(flow) + "\n")
    env = dict(os.environ, SDL_VIDEO_DRIVER="offscreen")
    return subprocess.run([app, "--ui-test", script, "--size", f"{width}x{height}", "--ui-out", out], env=env).returncode


if __name__ == "__main__":
    sys.exit(main())
