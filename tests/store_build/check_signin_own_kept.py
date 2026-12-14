#!/usr/bin/env python3
"""A store build keeps what a member code said about owning the app between starts: the real app, a data folder of its own.

  check_signin_own_kept.py APP DIR     APP: a billing and sign-in build with SCULPTFORGE_STORE_OWN (its stand-ins); DIR:
                                       emptied, then used

First start: the stand-in service says the app is theirs, and project.json keeps that answer. Second start: no code and no
answer; the answer is read, verified for this install and saved again. (The flows tests/ui/store/signin_own*.sfui check
what it opens; a UI test can't restart the whole app.)
"""
import json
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
           SF_AI_LIVE_DIR=str(root / "live"), SDL_VIDEO_DRIVER="offscreen", SF_ISOLATE="0", SF_USER_DATA_DIR=str(base) + "/",
           SF_STORE_FAKE_GATE="1")
env.pop("SF_SIGNIN_FAKE_CODE", None)
prefs = data / "project.json"


def run(name, **extra):
    log = root / f"{name}.log"
    with open(log, "wb") as out:
        p = subprocess.Popen([app], env=dict(env, **extra), stdout=out, stderr=out, cwd=root)
        try:
            deadline = time.time() + 90  # (drawing: its quit handler is in)
            while "View frame 0" not in log.read_text(errors="replace"):
                if p.poll() is not None or time.time() > deadline:
                    sys.exit(f"{name}: the app did not come up (rc {p.poll()}), see {log}")
                time.sleep(0.2)
            time.sleep(4.0)  # (the stand-in's answer is read twice a second)
            p.send_signal(signal.SIGTERM)
            p.wait(60)
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()


def kept(when):
    value = json.loads(prefs.read_text()).get("signin_own", "") if prefs.is_file() else ""
    if not value:
        sys.exit(f"after {when}: project.json doesn't keep the answer that says the app is theirs")
    print(f"after {when}: kept")
    return value


run("answered", SF_SIGNIN_FAKE_CODE="1", SF_SIGNIN_FAKE="own")
first = kept("the answer")
written = prefs.stat().st_mtime_ns
run("alone")
if prefs.stat().st_mtime_ns == written:
    sys.exit("the second start never saved its preferences: nothing was checked")
if kept("a start with no answer") != first:
    sys.exit("the kept answer changed without a new one")
