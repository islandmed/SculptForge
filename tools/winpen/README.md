# winpen: pen and touch through Windows Ink, on CI's Windows runner

The UI-test harness (`src/app/UiTest.cpp`) plays SDL events into the app, so it never exercises the path a real tablet takes: the
Windows pointer stack, `WM_POINTER`, SDL's pen and touch code. `sf_winpen` does. It starts the real app with a script from
`tests/winpen/` and drives its window through `InjectSyntheticPointerInput` (a synthetic pen or touch screen). The script's own
checks (`expect_value`, `shot`) judge what the app made of it.

Runs only on the throwaway GitHub Windows runner (`ci.yml`, the Windows job's shard 1, label `winpen`, about 10 scenarios). Nothing
is built or run on the PC or any other machine: the target exists only on Windows, and the shard runs leave the tests out (`-LE winpen`).

| Scenario | What it covers |
|---|---|
| `pressure_ramp` | pressure 0.1 to 1.0 over a stroke, read half way and at the end |
| `tilt` | tilt (30, -20) while hovering and drawing |
| `hover` | a pen in range over the model: nothing drawn, the cursor follows it |
| `barrel` | the side button pressed and released |
| `eraser` | the tip, then the eraser end |
| `focus_loss` | the window loses focus mid-stroke; the stroke ends, the next works |
| `hidpi` | a window the app believes is 2x (`pixel_density 200`): the pen lands where it is |
| `touch_pinch` | two real fingers spread: the view zooms |
| `touch_stroke` | one real finger sculpts |
| `abrupt_leave` | a fast stroke, abrupt stop and overshoot, then the pen leaves range without a lift |

## How it works

* `SF_UITEST_REAL_INPUT=1` (with `--ui-test`, `App.cpp`): the test window is shown at 8,8 instead of hidden, and the OS's own events
  go to `App::handleEvent`, the path the window's loop uses. Without the variable nothing changes.
* The helper copies the script to `DIR/work` (`{{W}}`, `{{H}}`, `{{X:f[:d]}}`, `{{Y:f[:d]}}` filled in), starts the app, and waits for
  the script's `shot ready`. Then it injects. At each checkpoint it writes `cp_NAME` and waits for the script's `shot ack_NAME`:
  nothing is timed, because the app is slow on a runner without a GPU. A final `go` file lets the script finish; its exit code is the test's.
* New helper values for scripts: `pen_tilt_x`, `pen_tilt_y`, `pen_in_range`, `pen_touching`, `pen_eraser`, `window_focused`.

## Limits

* The runner's monitor is 100%: `hidpi` fakes the app's density (as the UI tests do), and the helper prints the window's real DPI.
* Palm rejection and the Windows gesture layer's own touch handling are not modelled by a synthetic touch device.
* `continue-on-error` in `ci.yml` until the lane has been green on main for a week.
