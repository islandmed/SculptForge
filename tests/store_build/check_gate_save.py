#!/usr/bin/env python3
"""Behind a closed gate a phone or iPad still saves and exports: the gate's own buttons ask the name in the app's sheet.

  check_gate_save.py APP DIR WIDTH HEIGHT DENSITY [signin|own]
      APP: a store build (its stand-ins); DIR: emptied, then used; WIDTH HEIGHT DENSITY: the screen faked, in pixels and
      percent; signin: the members' build (member sign-in, no store): the same screen, without the steps that buy;
      own: the build that sells the app itself (SCULPTFORGE_STORE_OWN): its trial ends instead of a membership.

Every step by finger. Save As, Export OBJ and Export GLB each write a file; Cancel, Android Back and a lost pop-up write
nothing and the gate is back; a taken name asks to Replace; a save asked past the gate is refused; after a crash the
restored work saves the same way; and a sheet that is up when the gate closes stays until it is answered.
The sheet is the phone's and the iPad's (save_name_sheet shows it on a desktop).
"""
import os
import pathlib
import shutil
import subprocess
import sys

app, root, width, height, density = sys.argv[1], pathlib.Path(sys.argv[2]).resolve(), *sys.argv[3:6]
signin, own = sys.argv[6:] == ["signin"], sys.argv[6:] == ["own"]
shutil.rmtree(root, ignore_errors=True)
root.mkdir(parents=True)

# (On a small phone with the longer buy-the-app screen the file buttons are below the fold: scrolled to first, then tapped.)
SAVE = ('wheel_item "Save As...##store.save_as" 0 -20\nwait 0.4\n'
        'touch_tap "Save As...##store.save_as"\nwait 0.6\n')
OK = 'touch_tap "Save##savename.save"\nwait 1.0\n'
CLOSED = f"expect_value save_name_open == 0\nexpect_value store_screen == 1\n"


def export(kind):
    item = f'"Export {kind.upper()}...##store.export_{kind}"'
    return f'wheel_item {item} 0 -20\nwait 0.4\ntouch_tap {item}\nwait 0.6\nexpect_value save_name_open == 1\n'


head = f"""env SF_STORE_FAKE_GATE 1
run new_sphere subdivisions=3
window_size {width} {height}
touch_display {width} {height} {density}
ui_scale auto
save_name_sheet saved
wait 1.5
expect_value store_screen == 1
"""
# Cancel, Back and a lost pop-up: nothing written, the gate is there again.
closed = head + SAVE + f"""expect_value save_name_open == 1
shot sheet-on-gate
touch_tap "Cancel##savename.cancel"
wait 0.6
{CLOSED}""" + SAVE + f"""android_back
wait 0.6
{CLOSED}""" + SAVE + f"""expect_value save_name_open == 1
close_popups
wait 0.1
{CLOSED}""" + f"""action file.save_as
wait 0.6
{CLOSED}"""
# Each button writes a file; a name that is taken asks to Replace.
closed += SAVE + 'type "##savename.name" Gate work\n' + OK + CLOSED + SAVE + f"""expect_text Replace
shot sheet-replace-on-gate
touch_tap "Replace##savename.save"
wait 1.0
{CLOSED}""" + export("obj") + 'type "##savename.name" Gate export\n' + OK + CLOSED \
    + export("glb") + 'type "##savename.name" Gate export\n' + OK + CLOSED + "shot gate-after-exports\n"
wrote = ["Gate work.sfproj", "Gate export.obj", "Gate export.glb"]
flows = {"closed": (closed, wrote)}
if not signin:
    # A crash's autosave restored on the card, then saved from the gate: the autosave is held all along.
    flows["recovered"] = (head + """crashed
touch_tap "Restore my work##recovery"
wait 1.0
expect_value dirty == 1
""" + SAVE + 'type "##savename.name" Recovered work\n' + OK + CLOSED + """expect_value dirty == 0
expect_value autosave_file == 1
""", ["Recovered work.sfproj"])
    # The membership (or the trial) ends while the sheet is up: it stays, saves, and then the gate is there.
    start, end, ended = ("Try free for 7 days##store.trial", "store_clock 8", "Your free trial has ended.") if own else (
        "Start the free trial, then US$4.99 a month##store.monthly", "env SF_STORE_FAKE_LAPSED 1", "Your membership has ended.")
    flows["lapse"] = (head + f"""touch_tap "{start}"
wait 1.5
expect_value store_screen == 0
run subdivide
action file.save_as
wait 0.6
expect_value save_name_open == 1
{end}
app_foreground
wait 1.5
expect_value store_gate == 1
expect_value save_name_open == 1
type "##savename.name" Lapsed work
""" + OK + f"""expect_value save_name_open == 0
expect_text {ended}
""", ["Lapsed work.sfproj"])

env = dict(os.environ, SF_HW_PROFILE_IN_TESTS="1", SF_NO_CALIBRATION="1", SF_HW_SIMULATE="high", SDL_VIDEO_DRIVER="offscreen")
env.pop("SF_STORE_FAKE_MEMBER", None)
failed = []
for name, (text, files) in flows.items():
    out = root / name
    out.mkdir()
    script = root / f"{name}.sfui"
    script.write_text(text)
    r = subprocess.run([app, "--ui-test", str(script), "--size", f"{width}x{height}", "--ui-out", str(out)], env=env,
                       capture_output=True, text=True, timeout=250)
    if r.returncode != 0:
        print(r.stdout[-3000:], r.stderr[-3000:], sep="\n")
        failed.append(f"{name}: the UI test failed ({r.returncode})")
        continue
    for f in files:
        path = out / "saved" / f
        if not path.is_file() or path.stat().st_size == 0:
            failed.append(f"{name}: {f} was not written")
    extra = sorted(p.name for p in (out / "saved").iterdir() if p.name not in files)
    if extra and name == "closed":
        failed.append(f"{name}: files nobody saved: {extra}")
    print(f"{name}: {len(files)} files written")
if failed:
    sys.exit("\n".join(failed))
