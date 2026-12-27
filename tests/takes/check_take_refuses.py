#!/usr/bin/env python3
# bench_take_refuses_files: a benchmark take may only set up its scene. One that would save a file is refused when it loads, exit code 1, and writes
# nothing; and a take can't lift that itself. (SF_TAKE_TESTS, set from outside for the tests' own takes, does: check_views_take.py.)
# Such a take runs its checks: a wrong one fails it, and one that a take can't run is refused, never passed over.
#   check_take_refuses.py APP OUT_DIR
import os, shutil, subprocess, sys

app, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
shutil.rmtree(out, ignore_errors=True)
os.makedirs(os.path.join(out, "user"))
saved = os.path.join(out, "saved.sfproj")
env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_ISOLATE="1", SF_USER_DATA_DIR=os.path.join(out, "user"))
env.pop("SF_TAKE_TESTS", None)
save = "run save_project path=saved.sfproj\n"
cases = {"save": ("run new_sphere subdivisions=3\n" + save, "'run save_project' can't be used in a benchmark take"),
         "lift": ("env SF_TAKE_TESTS 1\nrun new_sphere subdivisions=3\n" + save, "'env' can't be used in a benchmark take"),
         "test-wrong": ("run new_sphere subdivisions=3\nremember moved before\nexpect_value moved > 5\nwait 0.1\n", "FAIL test-wrong.sfui:3: moved is 0"),
         "test-unchecked": ("run new_sphere subdivisions=3\nexpect_text Nothing\n", "'expect_text' isn't checked in a take")}
fails = []
for name, (text, says) in cases.items():
    take = os.path.join(out, name + ".sfui")
    with open(take, "w") as f:
        f.write(text)
    run = subprocess.run([app, "--benchmark-script", take, "--size", "640x480", "--benchmark-out", os.path.join(out, name + ".csv"), "--benchmark-no-video"],
                         cwd=out, env=dict(env, SF_TAKE_TESTS="1") if name.startswith("test-") else env, capture_output=True, text=True, timeout=120)
    words = run.stdout + run.stderr
    if run.returncode != 1:
        fails.append(f"{name}: exit code {run.returncode}, not 1:\n{words[-2000:]}")
    if says not in words:
        fails.append(f"{name}: the reason isn't given:\n{words[-2000:]}")
    if os.path.exists(saved):
        fails.append(f"{name}: the take saved a file")
        os.remove(saved)
for f in fails:
    print("FAIL", f)
print("refused, nothing saved" if not fails else f"{len(fails)} failed")
sys.exit(1 if fails else 0)
