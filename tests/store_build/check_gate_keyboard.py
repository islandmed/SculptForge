#!/usr/bin/env python3
"""ui_signin_keyboard_WxH: the member-code box with the on-screen keyboard up (a member typed 26 characters by hand on an
iPad: the keyboard covered the box). On one device (its pixels and Android density, or an iPad's points x2), with a simulated
keyboard over half the screen: the box and Sign in stay above it on the membership screen and in Help > Membership, Paste
takes the code out of a copied mail line, Sign in answers a tap while the keyboard is up, and neither log nor output holds
the code.

  check_gate_keyboard.py APP OUT WIDTH HEIGHT DENSITY%

Needs a member sign-in build (the desktop stand-in service), with or without the stand-in store.
"""
import os
import pathlib
import shutil
import subprocess
import sys

CODE = "7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1"
COPIED = f"Your member code: {CODE.lower()} - keep it safe."


def main():
    app, out, width, height, density = sys.argv[1:6]
    # (own: the build that sells the app itself, SCULPTFORGE_STORE_OWN)
    gate = ("Sculpt on this device: try the whole app first, or own it with one payment." if sys.argv[6:] == ["own"]
            else "SculptForge on this device is for members.")
    cover = int(os.environ.get("SF_KEYBOARD_COVER", "50"))
    out = pathlib.Path(out).resolve()
    shutil.rmtree(out, ignore_errors=True)
    (out / "log").mkdir(parents=True)
    keyboard = [f"run ui_soft_keyboard cover={cover}", "wait 0.6"]
    away = ["run ui_soft_keyboard cover=0", "wait 0.4"]
    # A finger scrolls the screen down to the box (a swipe that starts on a button doesn't scroll: several start points).
    to_box = []
    for y in (0.75, 0.6, 0.5, 0.65, 0.55, 0.7, 0.6, 0.5):
        to_box += [f"touch_drag_at 0.5 {y} 0.5 {y - 0.4:.2f}", "wait 0.4"]
    flow = ["run new_sphere subdivisions=3", f"touch_display {width} {height} {density} fresh", "ui_scale auto",
            "env SF_STORE_FAKE_GATE 1", "env SF_SIGNIN_FAKE grant_owned", "wait 1.0",
            f"expect_text {gate}", "shot 1_screen"]
    flow += to_box + ["shot 2_box", 'touch_tap "##signin.code"', "wait 0.4"] + keyboard
    flow += ["expect_value signin_box_hidden == 0", "expect_value field_over_keyboard == 0", "shot 3_keyboard"]
    # Paste with the keyboard up: the tap takes the keyboard from the box and the button stays under the finger.
    flow += [f"clipboard {COPIED}", 'touch_tap "Paste##signin.paste"', "wait 0.6", f"expect_text {CODE}",
             "expect_value signin_box_hidden == -1", "shot 4_pasted"]
    # A copy with no code in it says so and leaves the box alone.
    flow += away + to_box + ["clipboard the weather is fine today", 'touch_tap "Paste##signin.paste"', "wait 0.6",
                             "expect_text No member code in what you copied.", f"expect_text {CODE}", "shot 5_no_code"]
    # Sign in, tapped while the keyboard is up.
    flow += to_box + ['touch_tap "##signin.code"', "wait 0.4"] + keyboard
    flow += ["expect_value signin_box_hidden == 0", "shot 6_ready", 'touch_tap "Sign in##signin.send"', "wait 1.5",
             f"expect_no_text {gate}",
             "expect_status Signed in. Thank you for being a member!"]
    # Help > Membership, the same box again (Replace code).
    flow += away + ["action help.membership", "wait 0.6", 'touch_tap "Replace code##signin.replace"', "wait 0.6"]
    flow += to_box + ['touch_tap "##signin.code"', "wait 0.4"] + keyboard
    flow += ["expect_value signin_box_hidden == 0", "shot 7_membership_window"]
    script = out / "signin_keyboard.sfui"
    script.write_text("\n".join(flow) + "\n", encoding="utf-8")
    env = dict(os.environ, SDL_VIDEO_DRIVER="offscreen", SF_NO_CALIBRATION="1") # (no first-run tier card over the window)
    r = subprocess.run([app, "--ui-test", str(script), "--size", f"{width}x{height}", "--ui-out", str(out / "shots"),
                        "--log-dir", str(out / "log")], env=env, capture_output=True, text=True, timeout=280)
    texts = [r.stdout, r.stderr] + [f.read_text(errors="replace") for f in (out / "log").iterdir() if f.is_file()]
    bare = CODE.replace("-", "")
    leaked = any(s in t for t in texts for s in (CODE, CODE.lower(), bare, bare.lower()))
    if r.returncode != 0:
        print(r.stdout[-4000:], r.stderr[-4000:], sep="\n")
        sys.exit(f"the UI test failed ({r.returncode})")
    if leaked:
        sys.exit("the member code is in the output or the log")
    return 0


if __name__ == "__main__":
    sys.exit(main())
