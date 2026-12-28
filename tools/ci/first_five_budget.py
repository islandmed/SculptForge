#!/usr/bin/env python3 -I
"""The first-five-minutes budget (tests/ui/first_five*.sfui).

A script's STEPS are the lines that drive the app like a person (click, key, stroke, orbit, wheel, touch_*, pen_*, action ...);
`wait`, `shot`, `expect*`, `print`, `remember`, `env` and comments are not. Marker comments cut the script:
  # @steps_before   the steps above it are what a stranger does BEFORE the first stroke only because the app asked (cards to answer)
  # @first_stroke   the first sculpt gesture comes next
  # @auto           the next line only brings up what the app shows by itself on a first start (the welcome): not a step
  # @end            the end of the flow
Fails when the steps before the first stroke, the steps in all, or the script seconds (the `wait`s: the floor of a person's time)
pass tools/ci/first_five_budget.json. The numbers there only go DOWN without review: raising one is a product call (a card, a click
or a setup choice was added to the first session), so say why in the commit. `--table` prints the numbers for a report.
"""
import json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
NOT_STEPS = {"wait", "wait_real", "wait_idle", "shot", "print", "remember", "env", "expect", "expect_not", "expect_text", "expect_no_text",
             "expect_value", "expect_status", "run", "touch_display", "ui_scale", "safe_area", "tier_card", "support_card", "camera", "hold",
             "hover", "hover_window", "mouse_leave", "window_focus", "hide_ui", "interactive_strokes", "picture_frames", "input_style", "key_nav_speed"}

def measure(path):
    steps = clicks = 0
    before = None
    seconds = 0.0
    auto = False
    for raw in path.read_text().splitlines():
        line = raw.strip()
        if line.startswith("#"):
            if "@first_stroke" in line:
                before = steps
            if "@auto" in line:
                auto = True
            continue
        if not line:
            continue
        verb = line.split()[0]
        if verb in ("wait", "wait_real"):
            m = re.match(r"\S+\s+([0-9.]+)", line)
            seconds += float(m.group(1)) if m else 0.0
            continue
        if verb in NOT_STEPS or auto:
            auto = False
            continue
        steps += 1
        if verb in ("click", "double_click", "right_click", "jump_click", "touch_tap", "touch_tap_at", "pen_tap", "axis_click"):
            clicks += 1
    return {"steps": steps, "clicks": clicks, "steps_before_first_stroke": before if before is not None else steps, "script_seconds": round(seconds, 1)}

def main():
    budget = json.loads((ROOT / "tools/ci/first_five_budget.json").read_text())
    table, bad = [], []
    for name, limits in budget.items():
        got = measure(ROOT / "tests/ui" / name)
        table.append((name, got, limits))
        for key, lim in limits.items():
            if got[key] > lim:
                bad.append(f"{name}: {key} is {got[key]}, the budget is {lim}")
    if "--table" in sys.argv:
        print("| flow | steps | clicks | steps before the first stroke | script seconds |\n|---|---|---|---|---|")
        for name, got, limits in table:
            print(f"| {name} | {got['steps']} (budget {limits['steps']}) | {got['clicks']} | {got['steps_before_first_stroke']} (budget {limits['steps_before_first_stroke']}) | {got['script_seconds']} (budget {limits['script_seconds']}) |")
    for b in bad:
        print("FAIL " + b)
    if bad:
        print("The first session got longer. If that is on purpose (a card, a click or a choice added before the first stroke), raise the number in "
              "tools/ci/first_five_budget.json and say why in the commit.")
        return 1
    print("first-five budget ok: " + ", ".join(f"{n}: {g['steps']} steps, {g['steps_before_first_stroke']} before the first stroke, {g['script_seconds']} s" for n, g, _ in table))
    return 0

if __name__ == "__main__":
    sys.exit(main())
