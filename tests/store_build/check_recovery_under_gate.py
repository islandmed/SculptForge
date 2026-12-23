#!/usr/bin/env python3
"""A store build with its gate closed never loses the autosave a crash left: the real app, a data folder of its own.

  check_recovery_under_gate.py APP DIR     APP: a billing build (its stand-in store, SF_STORE_FAKE_GATE); DIR: emptied, then used

Starts the app twice behind the closed gate and ends it with a quit request (what writes `clean_exit`) and once by killing
it: the autosave stays byte for byte and the next start still offers it. Then a member's start leaves it in place.
"""
import hashlib
import os
import pathlib
import shutil
import signal
import subprocess
import sys
import time

app, root = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
shutil.rmtree(root, ignore_errors=True)
base = root / "data"
data = base / "SculptForge" / "SculptForge"  # (where the app keeps its files under SF_USER_DATA_DIR)
for d in (data, root / "home", root / "xdg-data", root / "xdg-config", root / "live"):
    d.mkdir(parents=True)
env = dict(os.environ, HOME=str(root / "home"), XDG_DATA_HOME=str(root / "xdg-data"), XDG_CONFIG_HOME=str(root / "xdg-config"),
           SF_AI_LIVE_DIR=str(root / "live"), SDL_VIDEO_DRIVER="offscreen", SF_STORE_FAKE_GATE="1")

# A sculpt to stand for the crashed work.
work = root / "work.sfproj"
script = root / "seed.sfui"
script.write_text(f"run new_sphere subdivisions=3\nwait_idle 5\nrun save_project path={work.as_posix()}\nwait_idle 5\n")
subprocess.run([app, "--ui-test", str(script), "--ui-out", str(root / "seed-out")], env=env, check=True, timeout=120)
autosave = data / "autosave.sfproj"
shutil.copy(work, autosave)
os.utime(autosave, (time.time() - 60,) * 2)  # (written a minute before the crash)
original = hashlib.sha256(work.read_bytes()).hexdigest()
env.update(SF_ISOLATE="0", SF_USER_DATA_DIR=str(base) + "/")  # the real app, with its saving and its restore offer
marker = data / "clean_exit"


def run(name, end, **extra):
    log = root / f"{name}.log"
    with open(log, "wb") as out:
        p = subprocess.Popen([app], env=dict(env, **extra), stdout=out, stderr=out, cwd=root)
        try:
            # Drawing: its quit handler is in. (An idle app on software GL draws few frames: then time, not more frames,
            # for the stand-in store to answer, twice a second.)
            deadline = time.time() + 90
            while "View frame 0" not in log.read_text(errors="replace"):
                if p.poll() is not None or time.time() > deadline:
                    sys.exit(f"{name}: the app did not come up (rc {p.poll()}), see {log}")
                time.sleep(0.2)
            time.sleep(4.0)
            p.send_signal(end)
            p.wait(60)
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()


def check(when):
    if not autosave.is_file() or hashlib.sha256(autosave.read_bytes()).hexdigest() != original:
        sys.exit(f"after {when}: the crash's autosave is gone or written over")
    if marker.exists() and marker.stat().st_mtime >= autosave.stat().st_mtime:
        sys.exit(f"after {when}: a clean_exit is newer than the autosave, the next start would not offer it")
    print(f"after {when}: autosave kept and still offered")


run("closed1", signal.SIGTERM)
check("a quit behind the closed gate")
run("closed2", signal.SIGTERM)
check("a second quit behind the closed gate")
run("killed", signal.SIGKILL)
check("a killed run")
run("member", signal.SIGKILL, SF_STORE_FAKE_MEMBER="1", SF_STORE_FAKE_UNLOCK="1")  # (whichever this build sells)
check("a member's start")
