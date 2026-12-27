# Flaky tests

Written by tools/test/run.py (docs/testing-flow.md): a test that failed, then passed on its one automatic rerun.
A test here twice gets the `flaky` label in CMakeLists.txt (it then never blocks a release) and an owner who fixes or
deletes it; remove its lines once fixed.

| date | test | machine | commit |
|---|---|---|---|
| 2026-11-04 | sculptforge_tests_9of16 | PC (WSL, RTX 3060), ctest -j10 | 76e4be24 |
| 2026-11-06 | ui_idle_redraw (failed its rerun too) | CI Windows (2/4), software OpenGL, runs 42231997469 + 42243212500 | 8c070932, 3959b469 |
| 2026-11-06 | sculptforge_tests_10of16 (discord_bursts_send_the_latest) | CI macOS Packages, run 42246054273: attempt 1 failed, attempt 2 passed | fa66499d |
| 2026-11-06 | ui_stroke_background | laptop (heavy.sh, -j3) | ed1b0099 |
| 2026-11-06 | ui_stroke_background_preview | laptop (heavy.sh, -j3) | ed1b0099 |
| 2026-11-06 | ui_stroke_persistent_upload | laptop (heavy.sh, -j3) | ed1b0099 |
| 2026-11-06 | ui_idle_redraw | Linux aarch64, -j3 | bf383ffe |
| 2026-11-11 | ui_monkey_many seed 1064 (passes alone on main and the branch: latent cross-seed leak, quarantined to 11-18 in tests/quarantine.txt, task fix/monkey-cross-seed-leak) | CI (quick-panel branch) | - |

## Owned

- **ui_idle_redraw**, CI Windows (fix/ci-site-lane): not a spin. Both failing batches changed only the site (the app
  was byte-identical to green main f4a05960); every failure drew 1-2 frames and woke 16 times in 4 s, as idle should.
  The CPU check counted every thread over the whole window, and one software-OpenGL frame (llvmpipe's threads) costs
  ~0.4 s of processor time on that runner: 2 frames = 10-16% "idle CPU" over the 10% cap. `--measure-idle` now
  checks the CPU between frames and prints the frames' share apart. Remove these lines after a week of green Windows.
- **discord_bursts_send_the_latest**, CI macOS (owner sfmonitor, Discord presence): a timing check
  (tests/test_discord_presence.cpp:537, `got.size() <= 2`) failed once on the macOS runner; the re-run passed.
| 2026-11-07 | ui_hardware_profile | PC (WSL, RTX 3060) | 52ce3531 |
| 2026-12-11 | ui_shelf_chips_slim_2880 | PC (WSL, RTX 3060) | 7175ed9e6 |
| 2026-12-16 | ui_still_render_2880 | PC (WSL, RTX 3060) | 075e5a992 |
| 2026-12-19 | ui_picker_choice_closes_2880 | PC (WSL, RTX 3060) | 61b432810 |
| 2026-12-19 | ui_still_render_2880 | PC (WSL, RTX 3060) | 61b432810 |
| 2026-12-19 | ui_nav_bindings_2880 | PC (WSL, RTX 3060) | 61b432810 |
| 2026-12-26 | ui_levels_confirm (line 12: the second of two quick clicks on Rebuild Lower Levels did not count; a second time = look for the cause) | CI Linux (T0 tests 7), run 52054652489 | 0fc1ef722 |
| 2026-12-26 | ui_picker_choice_closes (line 15: the picker was open, Square not in it within 10 s) | CI Linux (T0 tests 5), run 52057271468 | 49d3133b4 |
| 2026-12-26 | ui_picker_choice_closes_1440 | PC (WSL, RTX 3060) | 2feeff200 |
