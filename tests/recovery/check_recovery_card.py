#!/usr/bin/env python3
"""The Welcome back card stays unanswered until it is answered: the real app, a settings folder of its own.

  check_recovery_card.py APP DIR answer|answered|held|copies|background|closed|stroke|back|stuck   DIR: emptied, then used; each part fits the test time budget

Each case starts from a crash's autosave. Quit requests and kills go to the app as a person would run it; the card is
answered (or dismissed and worked past) by UI test runs on the same folder, which end like a kill: they write no clean_exit
unless the script says `app_finish`. The crash's autosave is the same bytes all along, whatever it is called.

`copies`: a recovery copy opened by hand (the autosaves, the AI-replaced scenes) is untitled work. Save asks for a name,
picking the copy itself there asks again, and what was saved outlives Start fresh, a quit and the next rotation.
"""
import hashlib
import os
import pathlib
import shutil
import signal
import subprocess
import sys
import time

app, root, group = sys.argv[1], pathlib.Path(sys.argv[2]).resolve(), sys.argv[3]
shutil.rmtree(root, ignore_errors=True)
base = root / "data"
data = base / "SculptForge" / "SculptForge"  # (where the app keeps its files under SF_USER_DATA_DIR)
for d in ("home", "xdg-data", "xdg-config", "live"):
    (root / d).mkdir(parents=True)
isolated = dict(os.environ, HOME=str(root / "home"), XDG_DATA_HOME=str(root / "xdg-data"),
                XDG_CONFIG_HOME=str(root / "xdg-config"), SF_AI_LIVE_DIR=str(root / "live"), SDL_VIDEO_DRIVER="offscreen",
                SF_NO_UPDATE_CHECK="1",
                SF_STORE_FAKE_MEMBER="1")  # (a members-only store build: its gate open)
env = dict(isolated, SF_ISOLATE="0", SF_USER_DATA_DIR=str(base) + "/")
autosave, previous = data / "autosave.sfproj", data / "autosave.prev.sfproj"
held, marker = data / "autosave.unanswered.sfproj", data / "clean_exit"

CARD = 'expect "Restore my work##recovery"\n'
NO_CARD = 'expect_not "Restore my work##recovery"\n'
ASKS = 'expect_no_text Save changes to\n'
# Past the card without an answer, work, and an autosave right away (what Reset Layout does first).
WORK = ("close_popups\nwait 0.3\nrun new_sphere subdivisions=2\nwait_idle 5\nrun subdivide\nwait_idle 5\n"
        "expect_value dirty == 1\naction config.reset_layout\nclick \"Replace my layout##reset_confirm\"\nwait_idle 5\n")


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def ui(name, script, environment=env):
    path = root / f"{name}.sfui"
    if environment is env:  # (a UI test run has an empty settings folder of its own: it starts again on ours)
        script = f"recovery_folder {data.as_posix()}\n" + script
    path.write_text("wait 0.5\n" + script)
    r = subprocess.run([app, "--offline", "--ui-test", str(path), "--ui-out", str(root / f"{name}-out"), "--size", "1440x900"],
                       env=environment, capture_output=True, text=True, errors="replace", timeout=180)
    if r.returncode:
        sys.exit(f"{case}: {name} failed (rc {r.returncode})\n{(r.stdout + r.stderr)[-3000:]}")


def real(name, end):
    """The app as a person runs it, ended by a quit request (SIGTERM: what Alt+F4 and a logout send) or a kill."""
    log = root / f"{name}.log"
    with open(log, "wb") as out:
        p = subprocess.Popen([app, "--offline"], env=env, stdout=out, stderr=out, cwd=root)
        try:
            deadline = time.time() + 90
            # Its first frame: the main loop runs. (Not a later one: an idle app redraws the view only when something changes.)
            while "View frame 0" not in log.read_text(errors="replace"):
                if p.poll() is not None or time.time() > deadline:
                    sys.exit(f"{case}: {name}: the app did not come up (rc {p.poll()})\n{log.read_text(errors='replace')[-2000:]}")
                time.sleep(0.05)
            time.sleep(1.0)  # (the card is up by the first frame; this lets the app finish its start)
            p.send_signal(end)
            p.wait(60)
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()


def crashed(title):
    """A fresh settings folder with the autosave a crash left a minute ago."""
    global case
    case = title
    print(f"-- {title}")
    shutil.rmtree(base, ignore_errors=True)
    data.mkdir(parents=True)
    shutil.copy(work, autosave)
    os.utime(autosave, (time.time() - 60,) * 2)


def kept(path):
    if not path.is_file() or sha(path) != original:
        sys.exit(f"{case}: the crash's autosave is gone or written over ({path.name}); "
                 f"there: {sorted(f.name for f in data.glob('*.sfproj'))}")


# A sculpt to stand for the crashed work.
case = "seed"
work = root / "work.sfproj"
ui("seed", f"run new_sphere subdivisions=3\nwait_idle 5\nexpect_value triangles == 1280\n"
           f"run save_project path={work.as_posix()}\nwait_idle 5\n", isolated)
original = sha(work)

if group == "answer":
    crashed("a quit with the card unanswered")
    real("quit1", signal.SIGTERM)
    kept(autosave)
    ui("quit1-next", CARD)
    real("quit2", signal.SIGTERM)
    kept(autosave)
    ui("quit2-next", CARD)

    crashed("two kills in a row")
    real("kill1", signal.SIGKILL)
    real("kill2", signal.SIGKILL)
    kept(autosave)
    ui("kill-next", CARD)

if group == "answered":
    crashed("What's New (the first start after an update) waits behind the card")
    ui("news", "action help.whats_new\nwait 0.5\n" + CARD + 'click "Start fresh##recovery"\nwait 0.8\nexpect_value whats_new_open == 1\nclose_popups\n')

    crashed("answered: start fresh")
    ui("fresh", 'click "Start fresh##recovery"\nwait 0.3\n')  # (then killed: no save, no quit)
    kept(autosave)
    ui("fresh-next", NO_CARD)

    crashed("answered: restore, then a quit")
    ui("restore", 'click "Restore my work##recovery"\nwait_idle 10\nexpect_value triangles == 1280\napp_finish\n')
    kept(autosave)
    ui("restore-next", NO_CARD)

    crashed("restore, then a crash before the next autosave: offered again")
    ui("restore2", 'click "Restore my work##recovery"\nwait_idle 10\n')
    kept(autosave)
    ui("restore2-next", CARD)

    crashed("a normal quit, no card")
    autosave.unlink()
    real("plain", signal.SIGTERM)
    if not marker.is_file():
        sys.exit(f"{case}: no clean_exit after a quit request")
    ui("plain-next", NO_CARD)

if group == "held":
    crashed("work goes on past the unanswered card, two sessions that autosave")
    ui("work1", CARD + WORK + "app_finish\n")  # (a quit with the card still unanswered)
    kept(held)
    ui("work2", CARD + WORK)  # (a kill)
    kept(held)
    if len(list(data.glob("autosave*.sfproj"))) != 3:
        sys.exit(f"{case}: expected the held, current and previous autosaves: {sorted(f.name for f in data.glob('*.sfproj'))}")
    ui("work3", 'click "Restore my work##recovery"\nwait_idle 10\nexpect_value triangles == 1280\napp_finish\n')
    kept(autosave)
    if held.exists():
        sys.exit(f"{case}: the held autosave is still there after Restore")
    ui("work3-next", NO_CARD)

    crashed("the held autosave, declined")
    ui("held1", CARD + WORK)
    kept(held)
    ui("held2", 'click "Start fresh##recovery"\nwait 0.3\n')
    kept(held)
    ui("held2-next", NO_CARD + "app_finish\n")
    kept(held)  # (no card was answered in that run: nothing is dropped)

    crashed("the held autosave, declined, then a quit")
    ui("held3", CARD + WORK)
    newest = sha(autosave)
    ui("held4", 'click "Start fresh##recovery"\nwait 0.3\napp_finish\n')
    if held.exists() or sha(autosave) != newest:
        sys.exit(f"{case}: Start fresh and a quit drop the declined autosave only: {sorted(f.name for f in data.glob('*.sfproj'))}")
    ui("held4-next", NO_CARD)
def save_as(n, path):
    """Ctrl+S on untitled work asks for a name (the n-th dialog of this run), answered with `path`."""
    return (f"expect_value dirty == 1\ndialog_answer {path.as_posix()}\nkey ctrl+s\nwait 0.5\nwait_idle 10\n"
            f"expect_value dialogs_requested == {n}\nexpect_value dialog_kind == 2\n")


def opened(path):
    return f"run open_project path={path.as_posix()}\nwait_idle 10\n"


if group == "copies":
    crashed("each recovery copy opens untitled; Save asks for a name and never writes over it")
    copies = [data / f"{n}.sfproj" for n in
              ("autosave", "autosave.prev", "autosave.unanswered", "ai-replaced", "ai-replaced.1", "ai-replaced.2")]
    for c in copies:
        shutil.copy(work, c)
        os.utime(c, (time.time() - 60,) * 2)
        pathlib.Path(f"{c}.info").write_text("Dragon\n")
    marker.write_text("")  # (all older than the last quit: no card)
    script, asked = NO_CARD, 0
    for i, c in enumerate(copies):
        asked += 1
        script += opened(c) + save_as(asked, root / f"saved{i}.sfproj") + "expect_value dirty == 0\n"
    prev = copies[1]
    # Dropped on the window, and through File > Open.
    asked += 1
    script += f"drop {prev.as_posix()}\nwait 0.5\nwait_idle 10\n" + save_as(asked, root / "dropped.sfproj")
    asked += 2
    script += (f"dialog_answer {prev.as_posix()}\naction file.open\nwait 0.5\nwait_idle 10\n" +
               save_as(asked, root / "picked.sfproj"))
    # The copy itself picked as the name: refused, and asked again (nothing answers the second dialog).
    asked += 2
    script += opened(prev) + save_as(asked, prev) + 'expect_value dirty == 1\nexpect_status recovery copies\n'
    # The phone's name sheet: the autosave's own name is suggested.
    script += opened(prev) + 'save_name_sheet named\nkey ctrl+s\nwait 0.5\nclick "Save##savename.save"\nwait 0.8\nexpect_value dirty == 0\n'
    ui("each", script)
    for c in copies:
        kept(c)
    for f in [root / f"saved{i}.sfproj" for i in range(len(copies))] + [root / "dropped.sfproj", root / "picked.sfproj",
                                                                    root / "each-out" / "named" / "Dragon.sfproj"]:
        if not f.is_file():
            sys.exit(f"{case}: nothing saved as {f}")

    crashed("saved from a recovery copy, then Start fresh, a quit and the next rotation")
    shutil.copy(work, previous)
    mine = root / "mine.sfproj"
    ui("saved", 'click "Start fresh##recovery"\nwait 0.3\n' + opened(previous) + save_as(1, mine) + "app_finish\n")
    saved = sha(mine)
    ui("saved-next", NO_CARD + WORK.replace("close_popups\nwait 0.3\n", ""))  # (no card to get past)
    if sha(mine) != saved:
        sys.exit(f"{case}: the saved project changed")

    crashed("opening the held copy is no answer to the card")
    autosave.rename(held)
    ui("peek", CARD + "close_popups\nwait 0.3\n" + opened(held) + save_as(1, root / "peeked.sfproj") + "app_finish\n")
    kept(held)
    ui("peek-next", CARD)
if group == "background":
    # Android ends an app in the background without a word. SDL tells event watchers only, and its pause then waits in the event
    # pump: the save is the watcher's (AppLifecycle.cpp). A UI test run never autosaves by itself and ends like a kill.
    case = "to the background, then ended there"
    print(f"-- {case}")
    shutil.rmtree(base, ignore_errors=True)
    data.mkdir(parents=True)
    ui("sculpted", "run new_sphere subdivisions=3\nwait_idle 5\nrun subdivide\nwait_idle 5\nexpect_value dirty == 1\n"
                   "shot sculpted\napp_background\nwait 0.3\n")
    if not autosave.is_file():
        sys.exit(f"{case}: nothing was saved on the way to the background")
    if not (data / "background_saved").is_file():
        sys.exit(f"{case}: no background_saved marker after the save")
    # Ended in the background is no crash: the work comes back without the Welcome back card (BackgroundRestore.h).
    ui("back", NO_CARD + "wait_idle 10\nexpect_value triangles == 5120\nexpect_value dirty == 1\nshot restored\n")

    case = "to the background, back in front, then ended"
    print(f"-- {case}")  # (in front again an end is a crash: the card asks, nothing is restored without a word)
    ui("returned", "wait_idle 5\napp_background\nwait 0.3\napp_foreground\n")
    if (data / "background_saved").is_file():
        sys.exit(f"{case}: the background_saved marker outlived the return")
    ui("returned-next", CARD)

    case = "closed by the system with nothing unsaved"
    print(f"-- {case}")
    shutil.rmtree(base, ignore_errors=True)
    data.mkdir(parents=True)
    ui("clean", f"run new_sphere subdivisions=3\nwait_idle 5\nrun save_project path={(root / 'clean.sfproj').as_posix()}\nwait_idle 5\n"
                "expect_value dirty == 0\napp_background\nwait 0.3\napp_destroyed\n" + ASKS)
    if not marker.is_file() or autosave.is_file():
        sys.exit(f"{case}: not a clean end: {sorted(f.name for f in data.iterdir())}")
    ui("clean-next", NO_CARD + "expect_value dirty == 0\n")
if group == "closed":
    # Android closes the window itself (Back, a window's X, swiped away): no question nobody can see, the work is kept.
    for title, before in (("after the pause", "app_background\nwait 0.3\n"), ("with no pause first", ""),
                          ("autosave off", "autosave_minutes 0\napp_background\nwait 0.3\nexpect_value autosave_file == 0\n")):
        case = f"closed by the system with unsaved work, {title}"
        print(f"-- {case}")
        shutil.rmtree(base, ignore_errors=True)
        data.mkdir(parents=True)
        ui("closed", "run new_sphere subdivisions=3\nwait_idle 5\nrun subdivide\nwait_idle 5\nexpect_value dirty == 1\n"
                     + before + "app_destroyed\n" + ASKS)
        if not autosave.is_file() or not (data / "background_saved").is_file():
            sys.exit(f"{case}: the work was not kept: {sorted(f.name for f in data.iterdir())}")
        ui("closed-next", NO_CARD + "wait_idle 10\nexpect_value triangles == 5120\nexpect_value dirty == 1\n")
if group == "stroke":
    # A model's first stroke, still being placed (the stroke thread slowed down), is unsaved work too: the next start has it.
    env.update(SF_BACKGROUND_DABS="1", SF_DAB_DELAY_MS="40", SF_STROKE_BACKLOG="0")
    for title, leave in (("closed with no pause first", ""), ("closed after the pause", "app_background\nwait 0.3\n")):
        case = f"a first stroke still being placed, {title}"
        print(f"-- {case}")
        shutil.rmtree(base, ignore_errors=True)
        data.mkdir(parents=True)
        plain = (root / "plain.sfproj").as_posix()
        ui("stroke", f"run new_sphere subdivisions=6\ninteractive_strokes on\nwait_idle 5\nrun save_project path={plain}\n"
                     "expect_value dirty == 0\nstroke 0.40 0.45 0.60 0.55 0.5 hold\nwait 0.2\nrelease\n"
                     "expect_value stroke_draining == 1\n" + leave + "app_destroyed\n" + ASKS)
        if not autosave.is_file() or not (data / "background_saved").is_file():
            sys.exit(f"{case}: the stroke was not kept: {sorted(f.name for f in data.iterdir())}")
        ui("stroke-next", NO_CARD + f"wait_idle 10\nexpect_value dirty == 1\nsnapshot\nrun open_project path={plain}\nwait_idle 10\n"
                                    "expect_value moved > 100\n")
if group == "back":
    # Android's Back with nothing open to close leaves the app: a stroke still being placed is there at the next start. Android 12 and
    # later send the app to the background and may end it there without a word; older ones close it (App::androidBackToSystem).
    env.update(SF_BACKGROUND_DABS="1", SF_DAB_DELAY_MS="40", SF_STROKE_BACKLOG="0")
    for title, leave in (("then ended in the background", ""), ("then closed", "app_destroyed\n" + ASKS)):
        case = f"a stroke, Back, {title}"
        print(f"-- {case}")
        shutil.rmtree(base, ignore_errors=True)
        data.mkdir(parents=True)
        plain = (root / "plain.sfproj").as_posix()
        ui("back-stroke", f"run new_sphere subdivisions=6\ninteractive_strokes on\nwait_idle 5\nrun save_project path={plain}\n"
                          "expect_value dirty == 0\nstroke 0.40 0.45 0.60 0.55 0.5 hold\nwait 0.2\nrelease\n"
                          "expect_value stroke_draining == 1\nandroid_back\nexpect_value back_to_system == 1\n"
                          "app_background\nwait 0.3\n" + leave)
        if not autosave.is_file() or not (data / "background_saved").is_file():
            sys.exit(f"{case}: the stroke was not kept: {sorted(f.name for f in data.iterdir())}")
        ui("back-next", NO_CARD + f"wait_idle 10\nexpect_value dirty == 1\nsnapshot\nrun open_project path={plain}\nwait_idle 10\n"
                                  "expect_value moved > 100\n")
if group == "stuck":
    # The app gives up on a stroke that never ends: the older recovery file is not restored without a word.
    for title, leave in (("to the background", "app_background\nwait 0.3\n"), ("closed by the system", "app_destroyed\n")):
        case = f"a stroke that never ends, {title}"
        print(f"-- {case}")
        for name in ("SF_BACKGROUND_DABS", "SF_DAB_HANG_AT", "SF_SETTLE_LIMIT_S"):
            env.pop(name, None)
        shutil.rmtree(base, ignore_errors=True)
        data.mkdir(parents=True)
        ui("older", "run new_sphere subdivisions=3\nwait_idle 5\nrun subdivide\nwait_idle 5\nexpect_value dirty == 1\napp_background\nwait 0.3\n")
        if not autosave.is_file() or not (data / "background_saved").is_file():
            sys.exit(f"{case}: no older recovery file to begin with")
        older = sha(autosave)
        env.update(SF_BACKGROUND_DABS="1", SF_DAB_HANG_AT="1", SF_SETTLE_LIMIT_S="1")
        ui("hangs", NO_CARD + "wait_idle 10\nexpect_value triangles == 5120\ninteractive_strokes on\nstroke 0.40 0.45 0.60 0.55 0.5 hold\n"
                    "wait 0.2\nrelease\nexpect_value stroke_draining == 1\n" + leave)
        if (data / "background_saved").is_file() or marker.is_file():
            sys.exit(f"{case}: a marker says all is saved, and the stroke is not: {sorted(f.name for f in data.iterdir())}")
        if sha(autosave) != older:
            sys.exit(f"{case}: the older recovery file was touched")
        ui("hangs-next", CARD)

print("ok")
