# Scripted flows: drive the app, assert its state

The iPad's first test found seven bugs our screenshot tests had missed (Welcome behind the members gate with dead buttons, no
Paste in Brush Lab, panels flipping on every typed letter, an alpha menu that stayed open, a finger's eyedropper...). A flow is a
`.sfui` script that does what a person does (finger taps, pen taps, typed letters, a window that shrinks under the keyboard)
and then asserts what the app says about itself (`expect_value welcome_open == 0`), never what a picture looks like. No model
runs it, so it costs no credits: it is a program the machine runs by itself.

- `ipad.tsv`: the manifest, one row per flow: id, script, sizes, env, and the bug it guards ('-' = a plain guard).
  Flows live where their feature lives (`tests/ui/*.sfui`, `tests/ui/store/`); new cross-cutting ones in `tests/ui/flows/`.
- `tools/flows/run.py`: runs the manifest against a built app. `--mode suite` (all must pass), `--mode baseline` (every flow with a
  bug must FAIL on an old binary: the proof that it would have caught the bug). `--self-test` for the script itself.
- The app is the store stand-in build (`-DSCULPTFORGE_STORE_BILLING=ON -DSCULPTFORGE_EXTERNAL_PAYMENT_LINKS=OFF`): the
  members-only gate the iPad has, on Linux, offscreen.

Adding a flow for a bug: write the script so it FAILS without your fix, add one manifest row naming the bug, run
`tools/flows/run.py --binary <old build> --mode baseline --only <id>` (must report no bad) and `--mode suite` on the fix.
The top-layer rule (craft.md 1) runs on every step of every flow (`SF_UI_TOPLAYER=1`, set by `run.py` and the `flow` ctest entries): a dialog that
comes up with or under a modal is visible and dead (the Welcome under the members-only gate), so it fails the step. Set it on any
script to find more; once the whole suite is clean on it, it can be the default.
`tools/flows/sim/`: the same flows with REAL taps, keyboard and rotation in the iPad simulator (XCUITest; the script's `real_input on` lets
the device's events in, `state_log FILE ...` lets the test read the app's state). Run on the Mac by `run-on-mac.sh`. **Open (12-12):** the project, the runner, the state channel and the XCUITest run all work in the
simulator (a real tap opened a link in What's New), but while the app runs a --ui-test script no touch reaches it (`real_events` stays 0, with the window
shown, focused and the same accessibility tree as the normal loop), so the two flows skip and the run is red ("nothing asserted") until that is found;
`SF_FLOW_SIM_TOUCH=1` retries, `SF_FLOW_SIM_DIAG=1` runs the diagnostics. Next: an SDL-level trace of the iOS touch path in --ui-test mode.
The schedule (daily, before every store submit), the simulator runs and driving a session with an agent: `~/Work/.sf/ipad-flows/README.md`.

Verbs a flow uses for the touch screen: `touch_display W H PCT`, `touch_tap "Label"`, `touch_tap_at X Y`, `touch_drag_at`,
`pen_tap`, `finger_nav`, `safe_area`, `window_size W H` (the keyboard coming and going), `key` + `type_here` (a key press and its
text, as iPadOS sends them), `clipboard "text"`, `state_log`, `real_input`; see `reference-uitest-steps` and the comment block at the top of
`src/app/UiTest.cpp`.
