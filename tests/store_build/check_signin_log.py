#!/usr/bin/env python3
"""Runs the member sign-in UI test (tests/ui/store/member_signin_gate.sfui) with its own log folder, then fails if the member
code (as typed or normalized) or any part of a token reached the log or the shots' folder (docs/design/member-signin.md:
nothing about the sign-in is logged). Usage: check_signin_log.py APP SOURCE_DIR OUT_DIR"""
import os, pathlib, re, shutil, subprocess, sys

app, src, out = sys.argv[1:4]
out = pathlib.Path(out)
shutil.rmtree(out, ignore_errors=True)
(out / "log").mkdir(parents=True)
env = dict(os.environ, SF_HW_PROFILE_IN_TESTS="1", SF_NO_CALIBRATION="1", SF_HW_SIMULATE="high", SDL_VIDEO_DRIVER="offscreen")
r = subprocess.run([app, "--ui-test", f"{src}/tests/ui/store/member_signin_gate.sfui", "--size", "1080x2424",
                    "--ui-out", str(out / "shots"), "--log-dir", str(out / "log")], env=env, capture_output=True, text=True, timeout=280)
fixtures = pathlib.Path(src, "tests/member_token_fixtures.h").read_text()
tokens = re.findall(r'constexpr const char\* k\w+ = "([A-Za-z0-9_-]{100,})";', fixtures)
secrets = ["7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1", "7K3M9QXW2RHT5VB8NC4DZJ6FG1", "7k3m9-qxw2r-ht5vb-8nc4d-zj6fg1"]
secrets += [t[i:i + 24] for t in tokens for i in range(0, len(t) - 24, 24)] # (any 24-character piece of a token)
found = []
texts = [("stdout", r.stdout), ("stderr", r.stderr)]
for f in out.rglob("*"):
    if f.is_file() and f.suffix not in (".png", ".mp4"):
        texts.append((str(f), f.read_text(errors="replace")))
for where, text in texts:
    for s in secrets:
        if s in text:
            found.append(f"{where}: contains {s[:6]}...")
if r.returncode != 0:
    print(r.stdout[-4000:], r.stderr[-4000:], sep="\n")
    sys.exit(f"the UI test failed ({r.returncode})")
if not any(f.name.startswith("sculptforge") for f in (out / "log").iterdir()):
    sys.exit("no log was written: nothing was checked")
if found:
    sys.exit("member code or token in the output:\n" + "\n".join(sorted(set(found))))
print(f"no member code or token in {len(texts)} outputs")
