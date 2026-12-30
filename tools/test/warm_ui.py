#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Warm UI tests: a pool of `sculptforge --ui-serve` servers (src/app/UiServe.h) runs tests/ui/*.sfui scripts
without starting a process, SDL, a window and an OpenGL context for each one.

  warm_ui.py start  --dir D --app APP      start the pool in the background (ctest fixture ui_warm)
  warm_ui.py client --dir D --app APP -- ARGS...   run one test through the pool, as `APP ARGS...` would run it
                                           cold: same output, same exit code (each ctest ui_* test)
  warm_ui.py stop   --dir D                stop the pool (ctest fixture cleanup)
  warm_ui.py suite  --build B [--cold] [--repeat K] [--shuffle] [--json F]
                                           every ui test ctest knows, through a pool of its own (or cold), with
                                           wall time and screenshot hashes: to compare warm with cold
  warm_ui.py clipboard-check --app APP   a second server's scripts leave the first one's clipboard alone
  warm_ui.py leak-check --app APP [--runs N] [--max-mb M]
                                           one server runs N scripts in a row: its memory must stay under M MB
  warm_ui.py compare COLD.json WARM.json   verdicts and screenshots of WARM's runs that differ from what every run
                                           in COLD agrees on

The pool talks to its servers over their standard input and output, and clients reach the pool through files in
D (made private to this user, 0700): no port, no socket. A server that hangs or loses its GPU device is restarted and its
script rerun cold, once. One that crashes too, but its test is red whatever the cold run says ("warm_ui: crashed: ...", which
tools/test/run.py reads); the cold run is there for the log. A script with a `# cold` line, or SF_UI_COLD=1 in the environment, always runs cold. Servers:
SF_UI_SERVERS or half the CPU threads.
"""
import argparse
import hashlib
import json
import os
import queue
import random
import re
import shutil
import signal
import subprocess
import sys
import threading
import time
import uuid

# Seconds a script may take: ctest gives a ui test 300; a test with its own ctest TIMEOUT sets SF_UI_TIMEOUT a little
# under it (ui_mode_matrix_*: 600, its eight shards 1-2 min each on a loaded CI runner).
TIMEOUT = int(os.environ.get("SF_UI_TIMEOUT", "290"))
# A cold app that prints nothing for STALL_S seconds is sampled where the system can (macOS), at most 3 times a run. STALLS is set by
# cmd_client and cmd_serve: BUILD/ui-stalls.
STALL_S = float(os.environ.get("SF_UI_STALL_S", "60"))
SAMPLE = "/usr/bin/sample" if sys.platform == "darwin" and os.path.exists("/usr/bin/sample") else ""
STALLS = ""
IDLE_EXIT = 900  # a pool nobody used for this long stops (a ctest run that never reached the cleanup)
# A server used to grow by ~50 MB per script it ran (7-8 GB after ~150 on the 4-core runner: two of them ran its 16 GB out, and
# the kernel's OOM kill ended the whole T0 job, exit 143). Two causes, both fixed: Renderer::shutdown left the screenshot
# framebuffers behind (software Mesa keeps them in RAM), and a script's worker threads left free heap in malloc arenas the next
# script's could not use (UiServe.cpp: one arena, a trim after each script). `leak-check` (ctest ui_serve_leak) holds both.
# A server is still replaced once it has run MAX_RUNS scripts or holds MAX_MB (Linux: /proc; elsewhere only the count
# applies), as a backstop. SF_UI_SERVER_MB / SF_UI_SERVER_RUNS change them.
MAX_MB = int(os.environ.get("SF_UI_SERVER_MB", "1500"))
MAX_RUNS = int(os.environ.get("SF_UI_SERVER_RUNS", "300"))


def rss_mb(pid):
    """Resident memory of a process in MB, 0 where /proc doesn't say."""
    try:
        with open(f"/proc/{pid}/status", encoding="ascii", errors="replace") as f:
            for line in f:
                if line.startswith("VmRSS:"):
                    return int(line.split()[1]) // 1024
    except (OSError, ValueError, IndexError):
        pass
    return 0


def servers_wanted():
    n = os.environ.get("SF_UI_SERVERS")
    return max(1, int(n)) if n else max(1, (os.cpu_count() or 2) // 2)


def script_of(args):
    return args[args.index("--ui-test") + 1] if "--ui-test" in args[:-1] else None


def wants_cold(args):
    """Runs that stay cold: anything but a UI test script, scripts marked `# cold`, and SF_UI_COLD=1."""
    if os.environ.get("SF_UI_COLD", "0") not in ("", "0"):
        return True
    script = script_of(args)
    if not script:
        return True
    try:
        with open(script, encoding="utf-8") as f:
            return any(re.match(r"\s*#\s*cold\b", line) for line in f)
    except OSError:
        return True


def ending(code):
    """How a process ended when that was no exit of its own: "signal 11 (SIGSEGV)" (from -11, or 139 out of a wrapper); else ""."""
    n = -code if code < 0 else code - 128 if 128 < code < 160 else 0
    if n:
        try:
            return f"signal {n} ({signal.Signals(n).name})"
        except ValueError:
            return f"signal {n}"
    return f"exception 0x{code:08x}" if code >= 0xC0000000 else ""  # (Windows)


def sample_stall(pid, args, said, limit):
    """What a silent app is doing (macOS `sample`: every thread's stack, 1 s long, every 10 ms; reading the names took it over 7 s on an M1), into STALLS/<test>-<n>.txt, which CI uploads
    with the second tries whatever the verdict. Returns the line for the test's output."""
    name = os.path.basename(os.path.normpath(args[args.index("--ui-out") + 1])) if "--ui-out" in args[:-1] else ""
    name = re.sub(r"[^A-Za-z0-9_.-]", "_", name or os.path.basename(script_of(args) or "app"))
    os.makedirs(STALLS, exist_ok=True)
    n = 1
    while os.path.exists(path := os.path.join(STALLS, f"{name}-{n}.txt")):
        n += 1
    try:
        p = subprocess.run([SAMPLE, str(pid), "1", "10", "-mayDie", "-file", "/dev/stdout"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=limit)
        text = p.stdout.decode("utf-8", "replace")
    except subprocess.TimeoutExpired as e:
        text = (e.stdout or b"").decode("utf-8", "replace") + f"\n(sample did not end in {limit:.0f} s)\n"
    except OSError as e:
        text = f"(no sample: {e})\n"
    home = os.path.expanduser("~")
    if len(home) > 1:
        text = text.replace(home, "~")  # (a public artifact: no user name)
    last = said.rstrip().rsplit("\n", 1)[-1] if said.strip() else "(nothing yet)"
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"{name}: silent for {STALL_S:g} s; its last line: {last}\n\n{text}")
    return f"warm_ui: the app said nothing for {STALL_S:g} s: what it was doing is in {os.path.basename(STALLS)}/{os.path.basename(path)}\n"


def run_cold(app, args, env, cwd, timeout=TIMEOUT):
    """(exit code, output) of one cold run, as ctest would see it. This process ends normally where the app died: ctest can't see
    the signal then, so the output says it and the code is 128 + n. The app names its start-up steps as it reaches them
    (StartupTimes.h), so a start that hangs says where; on macOS it is sampled too when it stays silent (sample_stall)."""
    p = subprocess.Popen([app] + args, env={"SF_STARTUP_TIMES": "1", **env}, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         stdin=subprocess.DEVNULL)
    chunks, heard = [], [time.monotonic()]

    def read():
        while chunk := os.read(p.stdout.fileno(), 65536):
            chunks.append(chunk)
            heard[0] = time.monotonic()

    reader = threading.Thread(target=read, daemon=True)
    reader.start()
    said = lambda: b"".join(chunks).decode("utf-8", "replace")
    end, notes, asked = time.monotonic() + timeout, "", 0.0
    while reader.is_alive() and (left := end - time.monotonic()) > 0:
        reader.join(min(left, 1.0))
        silent_since = max(heard[0], asked)
        left = end - time.monotonic()
        if SAMPLE and STALLS and notes.count("\n") < 3 and left > 5 and time.monotonic() - silent_since >= STALL_S and p.poll() is None:
            notes += sample_stall(p.pid, args, said(), min(60.0, left - 2))
            asked = time.monotonic()
    try:
        code = p.wait(max(0.0, end - time.monotonic()) if not reader.is_alive() else 0.0)
        if reader.is_alive():  # (ended, but a child of it still holds the pipe: as before, that is no end)
            raise subprocess.TimeoutExpired(p.args, timeout)
    except subprocess.TimeoutExpired:
        p.kill()
        p.wait()
        reader.join(2)
        return 124, said() + "\n" + notes + f"warm_ui: cold run timed out after {timeout} s\n"
    p.stdout.close()
    out = said() + ("\n" + notes if notes else "")
    if how := ending(code):
        out += f"\nwarm_ui: crashed: the app ended by {how}\n"
    return 128 - code if code < 0 else code, out


class Server:
    """One `APP --ui-serve`; run() sends it a script and waits for the answer."""

    def __init__(self, app, logdir, index, threads):
        self.app, self.index, self.threads = app, index, threads
        self.errlog = os.path.join(logdir, f"server-{index}.log")
        self.proc = None
        self.lines = None
        self.runs = 0
        self.died = ""  # how the last server ended when it crashed in run()

    def start(self):
        self.lines = queue.Queue()
        err = open(self.errlog, "ab")
        self.proc = subprocess.Popen([self.app, "--ui-serve", "--threads", str(self.threads)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=err, bufsize=0)
        err.close()
        self.runs = 0
        out, lines = self.proc.stdout, self.lines

        def read():
            for raw in iter(out.readline, b""):
                lines.put(raw.decode("utf-8", "replace").rstrip("\r\n"))
            lines.put(None)  # the server is gone

        threading.Thread(target=read, daemon=True).start()
        if self._answer(120) == "ready":
            return True
        self.stop(kill=True)
        return False

    def start_retrying(self, tries=4):
        """start(), again after a pause when it fails: an OpenGL context can fail to come up while many others start
        (WSL's d3d12: "Could not find a valid EGL device")."""
        for i in range(tries):
            if self.start():
                return True
            time.sleep(0.5 + random.random() * (i + 1))
        return False

    def _gone(self):
        """How the server ended by itself, "" when it still runs (a hang) or the network guard ended it (exit 86, ai/Http.h)."""
        try:
            code = self.proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            return ""
        return ending(code) or ("" if code == 86 else f"exit {code} without an answer")

    def _answer(self, timeout):
        try:
            return self.lines.get(timeout=timeout)
        except queue.Empty:
            return None

    def stop(self, kill=False):
        if not self.proc:
            return
        try:
            if kill:
                self.proc.kill()
            else:
                self.proc.stdin.write(b"quit\n")
                self.proc.stdin.flush()
            self.proc.wait(timeout=10)
        except (OSError, subprocess.TimeoutExpired):
            self.proc.kill()
        self.proc = None

    def run(self, args, env_changes, cwd, log, timeout):
        """Exit code, or None when the server crashed, hung or lost its GPU device during a failed script (it is
        then gone; `died` says how it crashed)."""
        self.died = ""
        if not self.proc and not self.start_retrying():
            return None
        fields = ["run", log]
        for k, v in env_changes.items():
            fields += ["-e", f"{k}={v}"]
        fields += ["-C", cwd] + args
        if any("\t" in f or "\n" in f for f in fields):
            return None
        try:
            self.proc.stdin.write(("\t".join(fields) + "\n").encode("utf-8"))
            self.proc.stdin.flush()
        except OSError:
            if how := self._gone():
                self.died = f"{how} after its script before this one"
            self.stop(kill=True)
            return None
        t0 = time.monotonic()
        answer = self._answer(timeout)
        if not answer or not answer.startswith("done\t"):
            if answer is not None or time.monotonic() - t0 < timeout:  # (its output closed: gone, not slow)
                self.died = self._gone()
            self.stop(kill=True)
            return None
        self.runs += 1
        fields = answer.split("\t")
        code = int(fields[1])
        if "lost" in fields[3:]:  # the GPU dropped its device: the server quit; a failure may be that, not the script
            self.stop(kill=True)
            return None if code != 0 else code
        if self.runs >= MAX_RUNS or rss_mb(self.proc.pid) > MAX_MB:
            self.stop()  # a fresh one starts with the next script: a server keeps ~50 MB of each script it ran (see MAX_MB)
        return code


class Pool:
    """N servers; run() takes a free one (blocking) and falls back to a cold run when a server fails."""

    def __init__(self, app, workdir, n):
        self.app, self.workdir = app, workdir
        os.makedirs(os.path.join(workdir, "logs"), exist_ok=True)
        self.free = queue.Queue()
        # The CPU threads shared out: each server's brush thread pool gets its part (at least 2).
        threads = max(2, (os.cpu_count() or 2) // n)
        self.servers = [Server(app, workdir, i, threads) for i in range(n)]
        for s in self.servers:
            self.free.put(s)
        self.base_env = dict(os.environ)
        self.cold_reruns = 0

    def warm_up(self):
        threads = [threading.Thread(target=s.start_retrying) for s in self.servers]
        for t in threads:
            t.start()
        for t in threads:
            t.join()

    def env_changes(self, env):
        return {k: v for k, v in env.items() if self.base_env.get(k) != v}

    def run(self, args, env, cwd, timeout=TIMEOUT):
        """(exit code, output, how): how is warm, cold (asked for) or rerun (a server crashed, hung or lost its GPU device). After a
        crash the code is never 0."""
        if wants_cold(args) or env.get("SF_UI_COLD", "0") not in ("", "0"):
            return run_cold(self.app, args, env, cwd, timeout) + ("cold",)
        server = self.free.get()
        log = os.path.join(self.workdir, "logs", uuid.uuid4().hex + ".log")
        try:
            code = server.run(args, self.env_changes(env), cwd, log, timeout)
            died = server.died
        finally:
            self.free.put(server)
        output = ""
        try:
            with open(log, encoding="utf-8", errors="replace") as f:
                output = f.read()
            os.remove(log)
        except OSError:
            pass
        if code is not None:
            return code, output, "warm"
        self.cold_reruns += 1
        code, cold = run_cold(self.app, args, env, cwd, timeout)
        if died:
            code = code or 1
            note = f"warm_ui: crashed: the warm server ended by {died}, in {script_of(args)}\nwarm_ui: red whatever the cold run says; that run:\n"
        else:
            note = f"warm_ui: the warm server failed on {script_of(args)} (timeout or lost GPU device); rerun cold:\n"
        return code, output + "\n" + note + cold, "rerun"

    def stop(self):
        for s in self.servers:
            s.stop()


# --- the pool as a background process, for ctest -------------------------------------------------------------------

def private_dir(d):
    os.makedirs(d, mode=0o700, exist_ok=True)
    if os.name != "nt":
        os.chmod(d, 0o700)
    for sub in ("queue", "done"):
        os.makedirs(os.path.join(d, sub), mode=0o700, exist_ok=True)


def pid_alive(pid):
    if os.name == "nt":  # (os.kill would end it)
        import ctypes
        h = ctypes.windll.kernel32.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
        if not h:
            return False
        code = ctypes.c_ulong()
        ctypes.windll.kernel32.GetExitCodeProcess(h, ctypes.byref(code))
        ctypes.windll.kernel32.CloseHandle(h)
        return code.value == 259  # STILL_ACTIVE
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False


def pool_alive(d):
    try:
        with open(os.path.join(d, "pool.pid")) as f:
            return pid_alive(int(f.read()))
    except (OSError, ValueError):
        return False


def cmd_start(a):
    if os.environ.get("SF_UI_COLD", "0") not in ("", "0"):
        print("SF_UI_COLD=1: UI tests run cold")
        return 0
    d = os.path.abspath(a.dir)
    cmd_stop(a, quiet=True)
    shutil.rmtree(d, ignore_errors=True)
    private_dir(d)
    log = open(os.path.join(d, "pool.log"), "ab")
    kw = {"start_new_session": True} if os.name != "nt" else {"creationflags": 0x00000008}  # DETACHED_PROCESS
    subprocess.Popen([sys.executable, os.path.abspath(__file__), "serve", "--dir", d, "--app", a.app],
                     stdin=subprocess.DEVNULL, stdout=log, stderr=log, close_fds=True, **kw)
    for _ in range(100):  # until its pid file is there (the servers warm up while the first tests queue)
        if pool_alive(d):
            print(f"warm UI pool started: {servers_wanted()} servers ({d})")
            return 0
        time.sleep(0.05)
    print("warm UI pool did not start; UI tests run cold")
    return 0


def stalls_beside(pool_dir):
    global STALLS
    STALLS = os.path.join(os.path.dirname(os.path.abspath(pool_dir)), "ui-stalls")


def cmd_serve(a):
    d = a.dir
    stalls_beside(d)
    pool = Pool(a.app, d, servers_wanted())
    with open(os.path.join(d, "pool.pid.tmp"), "w") as f:
        f.write(str(os.getpid()))
    os.replace(os.path.join(d, "pool.pid.tmp"), os.path.join(d, "pool.pid"))
    threading.Thread(target=pool.warm_up, daemon=True).start()
    jobs = queue.Queue()
    taken = set()
    stop = threading.Event()

    def work():
        while not stop.is_set():
            try:
                name = jobs.get(timeout=0.2)
            except queue.Empty:
                continue
            path = os.path.join(d, "queue", name)
            try:
                with open(path, encoding="utf-8") as f:
                    req = json.load(f)
                os.remove(path)
                code, output, how = pool.run(req["args"], req["env"], req["cwd"], req.get("timeout", TIMEOUT))
            except Exception as e:  # a broken request: answer it rather than leave its client waiting
                code, output, how = 1, f"warm_ui: {e}\n", "error"
            tmp = os.path.join(d, "done", name + ".tmp")
            with open(tmp, "w", encoding="utf-8") as f:
                json.dump({"code": code, "output": output, "how": how}, f)
            os.replace(tmp, os.path.join(d, "done", name))

    workers = [threading.Thread(target=work, daemon=True) for _ in pool.servers]
    for w in workers:
        w.start()
    last = time.time()
    while not os.path.exists(os.path.join(d, "stop")) and time.time() - last < IDLE_EXIT:
        names = sorted(n for n in os.listdir(os.path.join(d, "queue")) if n.endswith(".json") and n not in taken)
        for n in names:
            taken.add(n)
            jobs.put(n)
            last = time.time()
        time.sleep(0.01)
    stop.set()
    for w in workers:
        w.join(timeout=TIMEOUT)
    pool.stop()
    try:
        os.remove(os.path.join(d, "pool.pid"))
    except OSError:
        pass
    print(f"warm UI pool stopped; {pool.cold_reruns} cold reruns")
    return 0


def cmd_client(a):
    args = a.args[1:] if a.args[:1] == ["--"] else a.args
    d = os.path.abspath(a.dir)
    stalls_beside(d)
    if wants_cold(args) or not pool_alive(d):
        code, output = run_cold(a.app, args, dict(os.environ), os.getcwd())
        sys.stdout.write(output)
        return code
    name = f"{time.time():.6f}-{os.getpid()}-{uuid.uuid4().hex[:6]}.json"
    tmp = os.path.join(d, "queue", name + ".tmp")
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump({"args": args, "env": dict(os.environ), "cwd": os.getcwd(), "timeout": TIMEOUT}, f)
    os.replace(tmp, os.path.join(d, "queue", name))
    done = os.path.join(d, "done", name)
    checked = time.time()
    while not os.path.exists(done):
        time.sleep(0.02)
        if time.time() - checked > 5:  # the pool died with our request: run it ourselves
            checked = time.time()
            if not pool_alive(d) and not os.path.exists(done):
                code, output = run_cold(a.app, args, dict(os.environ), os.getcwd())
                sys.stdout.write("warm_ui: the pool stopped; ran cold\n" + output)
                return code
    with open(done, encoding="utf-8") as f:
        res = json.load(f)
    os.remove(done)
    sys.stdout.write(res["output"])
    if res["how"] == "rerun":
        sys.stdout.write("warm_ui: [rerun cold]\n")
    return res["code"]


def cmd_stop(a, quiet=False):
    d = os.path.abspath(a.dir)
    if not os.path.isdir(d):
        return 0
    open(os.path.join(d, "stop"), "w").close()
    for _ in range(600):
        if not pool_alive(d):
            break
        time.sleep(0.05)
    if not quiet:
        try:
            with open(os.path.join(d, "pool.log"), encoding="utf-8", errors="replace") as f:
                sys.stdout.write(f.read())
        except OSError:
            pass
    return 0


# --- the whole UI suite, for comparing warm with cold ---------------------------------------------------------------

def ui_tests(build, label_regex):
    out = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1", "-L", label_regex],
                         capture_output=True, text=True, check=True).stdout
    tests = []
    for t in json.loads(out)["tests"]:
        props = {p["name"]: p["value"] for p in t.get("properties", [])}
        if props.get("DISABLED") or "command" not in t:
            continue
        cmd = t["command"]
        if "client" in cmd and "--" in cmd:  # a warm client: the app and its arguments
            cmd = [cmd[cmd.index("--app") + 1]] + cmd[cmd.index("--") + 1:]
        env = dict(os.environ)
        for kv in props.get("ENVIRONMENT", []):
            k, _, v = kv.partition("=")
            env[k] = v
        tests.append({"name": t["name"], "app": cmd[0], "args": cmd[1:], "env": env,
                      "cwd": props.get("WORKING_DIRECTORY", build)})
    return tests


def shot_hashes(folder):
    hashes = {}
    for root, _, files in os.walk(folder):
        for n in files:
            if n.endswith(".png"):
                p = os.path.join(root, n)
                with open(p, "rb") as f:
                    hashes[os.path.relpath(p, folder)] = hashlib.sha256(f.read()).hexdigest()[:16]
    return hashes


def cmd_suite(a):
    build = os.path.abspath(a.build)
    tests = [t for t in ui_tests(build, a.label) if script_of(t["args"])]
    if a.regex:
        tests = [t for t in tests if re.search(a.regex, t["name"])]
    shots = os.path.abspath(a.shots or os.path.join(build, "ui-shots-" + ("cold" if a.cold else "warm")))
    for t in tests:  # each run's screenshots in a folder of its own
        i = t["args"].index("--ui-out") + 1 if "--ui-out" in t["args"] else None
        if i:
            t["args"][i] = os.path.join(shots, os.path.basename(t["args"][i]))
    n = a.servers or servers_wanted()
    pool = None
    if not a.cold:
        pool = Pool(tests[0]["app"], os.path.join(build, "ui-warm-suite"), n)
        t0 = time.time()
        pool.warm_up()
        print(f"{n} servers ready in {time.time() - t0:.1f} s")
    results = {}
    for rep in range(a.repeat):
        order = list(tests)
        if a.shuffle:
            random.Random(a.seed + rep).shuffle(order)
        shutil.rmtree(shots, ignore_errors=True)
        work = queue.Queue()
        for t in order:
            work.put(t)
        lock = threading.Lock()
        rep_results = {}

        def go():
            while True:
                try:
                    t = work.get_nowait()
                except queue.Empty:
                    return
                s = time.time()
                if pool:
                    code, out, how = pool.run(t["args"], t["env"], t["cwd"])
                else:
                    code, out = run_cold(t["app"], t["args"], t["env"], t["cwd"])
                    how = "cold"
                with lock:
                    rep_results[t["name"]] = {"code": code, "seconds": round(time.time() - s, 2), "how": how,
                                              "fail": [l for l in out.splitlines() if l.startswith("FAIL")][:5]}
                    if code != 0:
                        rep_results[t["name"]]["tail"] = out.splitlines()[-12:]
                        if a.verbose:
                            print(f"--- {t['name']} ({how}) exit {code}:\n" + "\n".join(out.splitlines()[-12:]))

        t0 = time.time()
        threads = [threading.Thread(target=go) for _ in range(a.jobs or n)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        wall = time.time() - t0
        failed = sorted(k for k, r in rep_results.items() if r["code"] != 0)
        print(f"run {rep + 1}: {len(order)} tests in {wall:.1f} s, {len(failed)} failed"
              + (f": {' '.join(failed)}" if failed else ""))
        results[f"run{rep + 1}"] = {"wall": round(wall, 1), "tests": rep_results, "shots": shot_hashes(shots),
                                    "failed": failed}
    if pool:
        print(f"cold reruns: {pool.cold_reruns}")
        pool.stop()
    if a.json:
        with open(a.json, "w") as f:
            json.dump(results, f, indent=1, sort_keys=True)
    return 0 if all(not r["failed"] for r in results.values()) else 1


def cmd_leak_check(a):
    """A server must not keep what its scripts used: after N scripts (the first N of tests/ui that run warm) its resident
    memory is under --max-mb. Software Mesa (the Actions runner) keeps textures in RAM: ~700-760 MB after 40 (12-02, runner measured on two mains), 2180 MB when Renderer::shutdown left its capture targets behind. Hardware GPU: ~130."""
    if not os.path.exists("/proc/self/status"):
        print("leak-check: no /proc here; skipped")
        return 0
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    scripts = [p for p in sorted(os.listdir(os.path.join(root, "tests", "ui"))) if p.endswith(".sfui")]
    scripts = [os.path.join(root, "tests", "ui", p) for p in scripts]
    scripts = [p for p in scripts if not wants_cold(["--ui-test", p])][:a.runs]
    global MAX_RUNS, MAX_MB
    MAX_RUNS, MAX_MB = 10**9, 10**9  # (the backstop would hide the growth)
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        srv = Server(a.app, d, 0, 2)
        if not srv.start_retrying():
            print("leak-check: the server did not start")
            return 1
        peak = start = rss_mb(srv.proc.pid)
        for i, script in enumerate(scripts):
            name = os.path.basename(script)[:-len(".sfui")]
            if srv.run(["--ui-test", script, "--ui-out", os.path.join(d, "shots", name)], {}, d,
                       os.path.join(d, "log"), TIMEOUT) is None:
                print(f"leak-check: the server failed on {name} (script {i + 1})")
                return 1
            peak = max(peak, rss_mb(srv.proc.pid))
        end = rss_mb(srv.proc.pid)
        srv.stop()
    print(f"leak-check: {len(scripts)} scripts, resident {start} MB at start, {end} MB at the end, {peak} MB at most (limit {a.max_mb})")
    if end > a.max_mb:
        print(f"FAIL: a server holds {end} MB after {len(scripts)} scripts: something is kept from script to script")
        return 1
    return 0


def cmd_clipboard_check(a):
    """One server must not take the clipboard while another's script holds it: A copies, B runs a script that never
    touches the clipboard, then A pastes. Under CI's xvfb-run both share one X clipboard; offscreen (no display) each has
    its own and this passes whatever the server does: so where xvfb-run is there, it runs itself again on a display of its own."""
    import shutil
    import tempfile
    if sys.platform.startswith("linux") and not os.environ.pop("SF_CLIPBOARD_DISPLAY", ""):
        if shutil.which("xvfb-run"):
            env = dict(os.environ, SF_CLIPBOARD_DISPLAY="1", SDL_VIDEO_DRIVER="x11")
            return subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 1920x1080x24", sys.executable, os.path.abspath(__file__), "clipboard-check", "--app", a.app], env=env).returncode
        if os.environ.get("CI"):  # (a green that proves nothing is worse than a red)
            print("FAIL: clipboard-check needs xvfb-run in CI: without a shared display it proves nothing")
            return 1
        print("clipboard-check: no xvfb-run here: without a shared display this proves nothing about the clipboard")
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    with open(os.path.join(root, "tests", "ui", "brush_lab_touch_keyboard.sfui"), encoding="utf-8") as f:
        real = f.read().split("\n")
    copies = [i for i, l in enumerate(real) if l.startswith("clipboard ")]
    pasted = [i for i, l in enumerate(real) if l.startswith("expect_value brushlab_prompt_len == 23")]
    if len(copies) != 1 or len(pasted) != 1 or copies[0] > pasted[0]:
        print("FAIL: clipboard-check no longer finds the copy and the Paste in brush_lab_touch_keyboard.sfui")
        return 1
    with tempfile.TemporaryDirectory() as d:
        # The Paste test up to its check, held between its copy and its Paste until the file `go` is there. (A script's
        # "wait" is frame time, over in a moment; this waits for the other server's script, however long it takes.)
        def script(name, lines):
            path = os.path.join(d, name + ".sfui")
            with open(path, "w", encoding="utf-8") as f:
                f.write("\n".join(lines) + "\n")
            return ["--ui-test", path, "--ui-out", os.path.join(d, "shots", name), "--size", "2064x2752"]

        def text(path):
            try:
                with open(path, errors="replace") as f:
                    return f.read()
            except OSError:
                return ""

        def paste(name, between):
            """Exit code of the Paste script, with between() run while it holds the copied text."""
            args = script(name, real[:copies[0] + 1] + ["print brushlab_prompt_len", f"wait_file {name}.go 100"] + real[copies[0] + 1:pasted[0] + 1])
            log, code = os.path.join(d, name + ".log"), []
            t = threading.Thread(target=lambda: code.append(first.run(args, {}, d, log, TIMEOUT)))
            t.start()
            while t.is_alive() and "brushlab_prompt_len = 0" not in text(log):
                time.sleep(0.01)
            held = t.is_alive()
            ok = between() if held else False
            open(os.path.join(d, name + ".go"), "w").close()
            t.join()
            if code != [0] or not ok:
                print(text(log)[-1500:])
            return code[0] if held and ok else None

        first, second = Server(a.app, d, 0, 2), Server(a.app, d, 1, 2)
        if not first.start_retrying() or not second.start_retrying():
            print("FAIL: clipboard-check: a server did not start")
            return 1
        other = script("other", ["wait 0.1"])
        alone = paste("alone", lambda: True)
        beside = paste("beside", lambda: second.run(other, {}, d, os.path.join(d, "other.log"), TIMEOUT) == 0)
        first.stop()
        second.stop()
        print(f"clipboard-check: Paste after a copy: exit {alone} alone, exit {beside} with another server's script in between")
        if alone != 0:
            print("FAIL: clipboard-check: the Paste fails without a neighbour too, or a script did not run")
            return 1
        if beside != 0:
            print("FAIL: another server's script took the clipboard between a script's copy and its Paste")
            return 1
    return 0


def cmd_compare(a):
    """The first file's runs are the reference (cold ones, say): a verdict or screenshot counts only where they
    all agree, since some screenshots differ from run to run anyway (GPU timing). Each run of the other files is
    checked against that."""
    def runs_of(path):
        with open(path) as f:
            return [(f"{os.path.basename(path)}:{k}", r) for k, r in sorted(json.load(f).items())]
    ref = runs_of(a.files[0])
    others = [r for path in a.files[1:] for r in runs_of(path)] or ref[1:]
    ref_runs = [r for _, r in ref]
    ok = lambda r, t: r["tests"].get(t, {}).get("code") == 0
    tests = set().union(*(r["tests"] for _, r in ref))
    stable_verdict = {t: ok(ref_runs[0], t) for t in tests if len({ok(r, t) for r in ref_runs}) == 1}
    shots = set().union(*(r["shots"] for r in ref_runs))
    stable_shot = {s: ref_runs[0]["shots"].get(s) for s in shots if len({r["shots"].get(s) for r in ref_runs}) == 1}
    print(f"reference {a.files[0]}: {len(ref)} runs ({', '.join(str(r['wall']) + ' s' for r in ref_runs)}); "
          f"{len(stable_verdict)} of {len(tests)} verdicts and {len(stable_shot)} of {len(shots)} screenshots the same in each")
    differ = 0
    for name, r in others:
        verdicts = sorted(t for t, v in stable_verdict.items() if ok(r, t) != v)
        diff_shots = sorted(s for s, h in stable_shot.items() if r["shots"].get(s) != h)
        differ += len(verdicts) + len(diff_shots)
        print(f"{name} ({r['wall']} s): {len(verdicts)} verdicts and {len(diff_shots)} stable screenshots differ")
        for t in verdicts:
            print(f"  verdict {t}: {r['tests'].get(t, {}).get('code')} {r['tests'].get(t, {}).get('fail')}")
        for s in diff_shots:
            print(f"  shot {s}")
    return 1 if differ else 0


def cmd_selftest(_):
    """A server is replaced after MAX_RUNS scripts or above MAX_MB, not kept until the machine runs out of memory."""
    import tempfile
    global MAX_RUNS, MAX_MB
    if os.name == "nt":
        return 0
    with tempfile.TemporaryDirectory() as d:
        app = os.path.join(d, "fake-app")
        starts = os.path.join(d, "starts")
        with open(app, "w") as f:  # speaks the --ui-serve protocol: ready, then done<TAB>code per run, quit
            f.write(f"#!{sys.executable}\nimport sys\nopen({starts!r}, 'a').write('x')\nprint('ready', flush=True)\n"
                    "for line in sys.stdin:\n    if line.startswith('quit'):\n        break\n"
                    "    print('done\\t0\\t0', flush=True)\n")
        os.chmod(app, 0o755)
        n = lambda: len(open(starts).read())

        def run(count):
            srv = Server(app, d, 0, 2)
            codes = [srv.run(["--ui-test", "x.sfui"], {}, d, os.path.join(d, "log"), 20) for _ in range(count)]
            srv.stop()
            return codes

        MAX_RUNS, MAX_MB = 3, 10**6
        assert run(7) == [0] * 7 and n() == 3, (n(), "a server runs MAX_RUNS scripts, then a new one starts")
        os.remove(starts)
        MAX_RUNS, MAX_MB = 10**6, -1  # every process holds more than -1 MB, where /proc says (Linux)
        assert run(4) == [0] * 4
        assert n() == 4, (n(), "above MAX_MB a new server starts for every script")
        assert rss_mb(os.getpid()) > 0 or not os.path.exists("/proc/self/status")

        # A server that dies in a script: red and named, though the cold run passes. One that hangs, or ends for the network guard: as before.
        MAX_RUNS, MAX_MB = 10**6, 10**6
        with open(app, "w") as f:  # (the script's name says how the server ends; a cold run of it passes)
            f.write(f"#!{sys.executable}\nimport os, sys, time\nif '--ui-serve' not in sys.argv:\n"
                    "    print('cold run'); sys.stdout.flush(); 'colddies' in sys.argv[2] and os.kill(os.getpid(), 9); sys.exit(0)\n"
                    "print('ready', flush=True)\nfor line in sys.stdin:\n    if line.startswith('quit'):\n        break\n"
                    "    'dies' in line and os.kill(os.getpid(), 9)\n    'leaves' in line and os._exit(3)\n"
                    "    'guard' in line and os._exit(86)\n    'hangs' in line and time.sleep(60)\n    print('done\\t0\\t0', flush=True)\n")
        pool = Pool(app, os.path.join(d, "pool"), 1)
        got = {}
        for s in ("fine", "dies", "leaves", "guard", "hangs"):
            script = os.path.join(d, s + ".sfui")
            open(script, "w").close()  # (one that isn't there runs cold)
            got[s] = pool.run(["--ui-test", script], dict(os.environ), d, 2)
        pool.stop()
        assert got["fine"][::2] == (0, "warm"), got["fine"]
        assert got["dies"][::2] == (1, "rerun") and f"warm_ui: crashed: the warm server ended by signal 9 (SIGKILL), in {os.path.join(d, 'dies.sfui')}" in got["dies"][1], got["dies"]
        assert "cold run" in got["dies"][1], "the cold run's log is there too"
        assert got["leaves"][0] == 1 and "crashed: the warm server ended by exit 3 without an answer" in got["leaves"][1], got["leaves"]
        for s in ("guard", "hangs"):
            assert got[s][0] == 0 and "crashed" not in got[s][1] and "rerun cold" in got[s][1], got[s]
        code, out = run_cold(app, ["--ui-test", "colddies.sfui"], dict(os.environ), d)
        assert code == 137 and "warm_ui: crashed: the app ended by signal 9 (SIGKILL)" in out, (code, out)

        # A cold app that hangs in its start: the step it had reached is in the log, and it was sampled while it hung (a stand-in for
        # macOS' `sample`), at most three times; one that talks is not sampled; one whose child keeps the pipe is a timeout, not a hang here.
        global SAMPLE, STALLS, STALL_S
        kept = SAMPLE, STALLS, STALL_S
        SAMPLE, STALLS, STALL_S = os.path.join(d, "fake-sample"), os.path.join(d, "ui-stalls"), 1.0
        with open(SAMPLE, "w") as f:
            f.write(f"#!{sys.executable}\nimport os, sys\nprint('stack of', sys.argv[1], os.path.expanduser('~') + '/x')\n")
        os.chmod(SAMPLE, 0o755)
        with open(app, "w") as f:
            f.write(f"#!{sys.executable}\nimport os, subprocess, sys, time\nprint('startup 1.0 ms: GL context' if os.environ.get('SF_STARTUP_TIMES') else 'unnamed', flush=True)\n"
                    "if 'hangs' in sys.argv[2]: time.sleep(60)\nif 'slow' in sys.argv[2]: time.sleep(30)\nif 'talks' in sys.argv[2]:\n    for _ in range(8): time.sleep(0.25); print('.', flush=True)\n"
                    "if 'child' in sys.argv[2]: subprocess.Popen(['sleep', '8'])\n")
        ran = {}
        ways = {"hangs": 9.5, "talks": 20, "child": 2}
        threads = [threading.Thread(target=lambda s=s, t=t: ran.__setitem__(s, run_cold(app, ["--ui-test", s + ".sfui", "--ui-out", "shots/" + s], dict(os.environ), d, t)))
                   for s, t in ways.items()]
        for t in threads: t.start()
        for t in threads: t.join()
        code, out = ran["hangs"]
        assert code == 124 and "GL context" in out and "timed out after 9.5 s" in out and "ui-stalls/hangs-1.txt" in out, (code, out)
        texts = [open(os.path.join(STALLS, n)).read() for n in sorted(os.listdir(STALLS)) if n.startswith("hangs-")]
        assert len(texts) in (2, 3) and all("last line: startup 1.0 ms: GL context" in t and "stack of" in t for t in texts), texts
        assert not any(os.path.expanduser("~") in t for t in texts), "no home folder in a public artifact"
        assert ran["talks"][0] == 0 and "said nothing" not in ran["talks"][1], ran["talks"]
        assert ran["child"][0] == 124, ran["child"]
        SAMPLE, STALLS, STALL_S = kept
        if SAMPLE and os.environ.get("GITHUB_ACTIONS"):  # the real one, on CI's Mac: it must bring stacks, not a refusal
            STALLS, STALL_S = os.path.join(d, "real-stalls"), 1.0
            run_cold(app, ["--ui-test", "slow.sfui"], dict(os.environ), d, 60)
            text = open(os.path.join(STALLS, "slow.sfui-1.txt")).read()
            SAMPLE, STALLS, STALL_S = kept
            assert "Call graph" in text, text[:2000]
    assert ending(-11) == ending(139) == "signal 11 (SIGSEGV)" and ending(0) == ending(1) == ending(124) == ending(255) == ""
    assert ending(0xC0000005) == "exception 0xc0000005"
    print("warm_ui.py self-test passed")
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    for name in ("start", "serve", "client", "stop"):
        s = sub.add_parser(name)
        s.add_argument("--dir", required=True)
        if name != "stop":
            s.add_argument("--app", required=name != "stop")
        if name == "client":
            s.add_argument("args", nargs=argparse.REMAINDER)
    s = sub.add_parser("suite")
    s.add_argument("--build", required=True)
    s.add_argument("--label", default="^ui$")
    s.add_argument("--regex", help="only the tests whose name matches")
    s.add_argument("--cold", action="store_true", help="every test in a process of its own")
    s.add_argument("--servers", type=int, help="warm servers (default SF_UI_SERVERS or half the CPU threads)")
    s.add_argument("--jobs", type=int, help="tests at once (default: as many as servers)")
    s.add_argument("--repeat", type=int, default=1)
    s.add_argument("--shuffle", action="store_true")
    s.add_argument("--seed", type=int, default=1)
    s.add_argument("--shots", help="screenshot folder (default BUILD/ui-shots-warm or -cold)")
    s.add_argument("--json", help="write every run's results and screenshot hashes here")
    s.add_argument("--verbose", action="store_true", help="print the end of each failed test's output")
    s = sub.add_parser("compare")
    s.add_argument("files", nargs="+")
    s = sub.add_parser("leak-check")
    s.add_argument("--app", required=True)
    s.add_argument("--runs", type=int, default=40)
    s.add_argument("--max-mb", type=int, default=700)
    s = sub.add_parser("clipboard-check")
    s.add_argument("--app", required=True)
    sub.add_parser("self-test")
    a = p.parse_args()
    if os.name != "nt":
        signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))
    return {"start": cmd_start, "serve": cmd_serve, "client": cmd_client, "stop": cmd_stop,
            "suite": cmd_suite, "leak-check": cmd_leak_check, "clipboard-check": cmd_clipboard_check, "compare": cmd_compare, "self-test": cmd_selftest}[a.cmd](a)


if __name__ == "__main__":
    sys.exit(main())
