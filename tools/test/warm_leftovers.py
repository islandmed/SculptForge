#!/usr/bin/env python3
"""Nothing a UI script leaves behind reaches the next script of a warm server (src/app/UiServe.h).

The test runner hands scripts to whichever server is free, so what one leaves behind (a search box's text, a callback
into the app that has quit) turns another red only now and then, and the rerun passes. Here the order is fixed: each
pair runs in one server.

  warm_leftovers.py --app APP --scripts tests/ui
"""
import argparse
import os
import sys
import tempfile

from warm_ui import Server

PAIRS = [  # each script, window size
    (("alpha_library", "1440x900"), ("alpha_library", "1440x900")),  # a second app in one process runs at all
    (("alpha_search_focus", "1440x900"), ("alpha_library", "1440x900")),  # the Alpha lists' search box
    (("alpha_search_focus", "1440x900"), ("picker_choice_closes", "1668x2388")),
    # Search help's Show me: its flash pulled the Tool tray back to one button in every script after it.
    (("help_search_shots", "1440x900"), ("levels_freeze", "1440x900")),
    (("help_search_shots", "1440x900"), ("levels_rebuild", "1440x900")),
    (("help_search_shots", "1440x900"), ("geometry_groups", "1440x900")),
    # The touch hints' own clocks: the next script saw the second bubble at once and never noted it as said.
    (("sculpt_hint_phone", "1080x2400"), ("sculpt_hint_phone", "1080x2400")),
]


def tail(path):
    if not os.path.exists(path):
        return ""
    with open(path, encoding="utf-8", errors="replace") as f:
        return "".join(f.readlines()[-30:])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--app", required=True)
    ap.add_argument("--scripts", required=True)
    a = ap.parse_args()
    bad = 0
    with tempfile.TemporaryDirectory(prefix="sf-leftovers-") as work:
        for i, pair in enumerate(PAIRS):
            server = Server(a.app, work, i, max(2, os.cpu_count() or 2))
            for k, (name, size) in enumerate(pair):
                log = os.path.join(work, f"{i}-{k}.log")
                args = ["--ui-test", os.path.join(os.path.abspath(a.scripts), name + ".sfui"),
                        "--ui-out", os.path.join(work, f"out-{i}-{k}"), "--size", size]
                if not server.proc and not server.start_retrying():
                    print("FAIL: the server did not start")
                    return 1
                proc = server.proc
                code = server.run(args, {"SF_NETWORK_GUARD": "1"}, work, log, 290)
                what = f"{name} ({size})" + (f" after {pair[0][0]}" if k else "")
                print(f"{'ok  ' if code == 0 else 'FAIL'} {what}: exit {code}", flush=True)
                if code != 0:
                    bad += 1
                    if code is None:  # no answer: how the server ended, and what it said itself
                        print(f"the server's exit status: {proc.poll()}")
                        print(tail(server.errlog))
                    print(tail(log))
                    break
            server.stop()
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
