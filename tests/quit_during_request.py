#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Quit while the update check waits on the network (ai/HttpWorkers.h), RUNS times.

A local server on 127.0.0.1 takes the update check's request and never finishes it: "stall" never answers, "drip"
sends a byte every 30 ms (the worker is busy in its callbacks while the app quits), "tls" holds the TCP connection
for a random moment and then starts a TLS handshake (the worker is inside the TLS library while the app quits; the
crash this guards against). The server writes "accepted" beside the script when the request arrives; the script waits
for it (on a slow runner the connection can take seconds after the click), then quits 0.4 s later. Runs alternate
stall and drip (plus tls with --tls, needs the openssl command). No real site is contacted: SF_NETWORK_GUARD=1 ends
the run if anything else is asked for.

Each run must exit 0, print no sanitizer report or crash, and take at most --max-shutdown-ms to shut down
(SF_STARTUP_TIMES; the network wait is capped at 2 s). The 50-run check under ASan: --runs 50 --tls.
"""
import argparse
import os
import random
import re
import shutil
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time

SCRIPT = """run ui_look look=classic layout=classic
run new_sphere subdivisions=1
click "Help##palette.help"
click "Check for updates##help.check_updates"
wait_file accepted 30
wait_real 0.4
"""


class Server:
    def __init__(self, mode, cert=None, flag=None):
        self.mode, self.cert, self.flag = mode, cert, flag
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(16)
        self.port = self.sock.getsockname()[1]
        self.accepted = 0
        self.first = None  # (when the first request arrived, time.monotonic())
        self.stop = False
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while not self.stop:
            try:
                conn, _ = self.sock.accept()
            except OSError:
                return
            self.accepted += 1
            self.first = self.first or time.monotonic()
            if self.flag:
                open(self.flag, "w").close()  # (the script's wait_file: the request is here)
            threading.Thread(target=self.handle, args=(conn,), daemon=True).start()

    def handle(self, conn):
        try:
            if self.mode == "tls":
                time.sleep(random.uniform(0.2, 1.2))  # (around the moment the app quits)
                ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
                ctx.load_cert_chain(*self.cert)
                conn = ctx.wrap_socket(conn, server_side=True)  # the client refuses the certificate: fine
            conn.recv(65536)
            if self.mode == "drip":
                conn.sendall(b"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 100000\r\n\r\n")
                while not self.stop:
                    conn.sendall(b" ")
                    time.sleep(0.03)
            else:
                while not self.stop and conn.recv(65536):
                    pass
        except (OSError, ssl.SSLError):
            pass
        finally:
            try:
                conn.close()
            except OSError:
                pass

    def close(self):
        self.stop = True
        self.sock.close()


BAD = re.compile(r"AddressSanitizer|ThreadSanitizer|runtime error:|Segmentation fault|SculptForge crashed|SF_NETWORK_GUARD")


def make_cert(folder):
    if not shutil.which("openssl"):
        return None
    key, crt = os.path.join(folder, "key.pem"), os.path.join(folder, "cert.pem")
    r = subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", key, "-out", crt, "-days", "1",
                        "-subj", "/CN=127.0.0.1"], capture_output=True)
    return (crt, key) if r.returncode == 0 else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--app", required=True)
    ap.add_argument("--runs", type=int, default=10)
    ap.add_argument("--out", default="")
    ap.add_argument("--tls", action="store_true")
    ap.add_argument("--max-shutdown-ms", type=float, default=3000.0)
    a = ap.parse_args()
    work = tempfile.mkdtemp(prefix="sf-quit-request-")
    out = a.out or work
    os.makedirs(out, exist_ok=True)
    script = os.path.join(work, "quit_during_request.sfui")
    with open(script, "w") as f:
        f.write(SCRIPT)
    modes = ["stall", "drip"]
    cert = None
    if a.tls:
        cert = make_cert(work)
        if cert:
            modes.append("tls")
        else:
            print("no openssl command: tls runs skipped")
    failures, worst = 0, 0.0
    for i in range(a.runs):
        mode = modes[i % len(modes)]
        flag = os.path.join(work, "accepted")
        if os.path.exists(flag):
            os.remove(flag)
        server = Server(mode, cert, flag)
        scheme = "https" if mode == "tls" else "http"
        env = dict(os.environ, SF_UPDATE_FEED=f"{scheme}://127.0.0.1:{server.port}/latest.json", SF_NETWORK_GUARD="1",
                   SF_STARTUP_TIMES="1")
        if os.name != "nt":  # (Windows: the window driver, like every other UI test there; offscreen needs EGL, which the CI runner lacks)
            env.setdefault("SDL_VIDEO_DRIVER", "offscreen")
        start = time.monotonic()
        try:
            p = subprocess.run([a.app, "--ui-test", script, "--size", "1440x900", "--ui-out", os.path.join(out, f"run{i}")], env=env,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
            code, text = p.returncode, p.stdout.decode("utf-8", "replace")
        except subprocess.TimeoutExpired as e:
            code, text = "timeout", (e.stdout or b"").decode("utf-8", "replace")
        wall = time.monotonic() - start
        accepted = server.accepted
        server.close()
        m = re.search(r"shutdown ([0-9.]+) ms", text)
        shutdown = float(m.group(1)) if m else -1.0
        worst = max(worst, shutdown)
        problems = []
        if code != 0:
            problems.append(f"exit {code}")
        if BAD.search(text):
            problems.append("crash or sanitizer report")
        if accepted < 1:
            problems.append("the request never reached the server")
        if shutdown < 0 or shutdown > a.max_shutdown_ms:
            problems.append(f"shutdown {shutdown:.0f} ms")
        came = f", request at {server.first - start:.1f} s" if server.first else ""
        print(f"run {i + 1}/{a.runs} {mode}: exit {code}, shutdown {shutdown:.0f} ms, {wall:.1f} s{came}"
              + (": " + ", ".join(problems) if problems else ""))
        if problems:
            failures += 1
            with open(os.path.join(out, f"run{i}.log"), "w") as f:
                f.write(text)
            print("\n".join(text.splitlines()[-40:]))
    print(f"{a.runs - failures}/{a.runs} clean; slowest shutdown {worst:.0f} ms")
    shutil.rmtree(work, ignore_errors=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
