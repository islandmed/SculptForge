#!/usr/bin/env python3
"""A save still waiting for a stroke when the app quits writes the project with its thumbnail (App::shutdown).

Ctrl+S while the last stroke is still being placed, and the script ends there: the app quits with the save queued, shutdown
places the stroke and saves. The file is looked at once the app is gone.

  quit_save_thumbnail.py --app APP
"""
import argparse
import os
import subprocess
import sys
import tempfile
import zipfile

SCRIPT = """# cold
run ui_look look=classic layout=classic
run new_sphere subdivisions=6
interactive_strokes on
expect_value background_dabs == 1
camera 0 0
key f
wait_idle 30
brush_size 40
run save_project path={project}
expect_value unsaved == 0
stroke 0.25 0.30 0.35 0.45 0.4 hold
wait 0.1
release
expect_value stroke_draining == 1
key ctrl+s
expect_status Finishing stroke
"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--app", required=True)
    a = ap.parse_args()
    with tempfile.TemporaryDirectory(prefix="sf-quitsave-") as work:
        project = os.path.join(work, "quit.sfproj").replace(os.sep, "/")
        script = os.path.join(work, "quit_save.sfui")
        with open(script, "w", encoding="utf-8") as f:
            f.write(SCRIPT.format(project=project))
        env = dict(os.environ, SF_BACKGROUND_DABS="1", SF_DAB_DELAY_MS="40", SF_STROKE_BACKLOG="0",
                   SF_NETWORK_GUARD="1", SDL_VIDEO_DRIVER=os.environ.get("SDL_VIDEO_DRIVER", "offscreen"))
        r = subprocess.run([a.app, "--ui-test", script, "--ui-out", os.path.join(work, "out"), "--size", "1440x900"],
                           cwd=work, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=280)
        out = r.stdout.decode("utf-8", "replace")
        if r.returncode != 0:
            print(out[-3000:])
            print(f"FAIL: the script exited {r.returncode}")
            return 1
        with zipfile.ZipFile(project) as z:
            names = z.namelist()
            png = z.read("thumbnail.png") if "thumbnail.png" in names else b""
        if not png.startswith(b"\x89PNG"):
            print(out[-3000:])
            print(f"FAIL: the file saved while quitting has no thumbnail (it holds {names})")
            return 1
        print("ok: the file saved while quitting has its thumbnail")
    return 0


if __name__ == "__main__":
    sys.exit(main())
