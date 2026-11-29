---
fixed: **Benchmark** (`--benchmark standard-1b` and the `core-<N>m` scenes with `SF_HW_SIMULATE=floor`): the first run
  of a new install now uses the floor tier's 4 brush threads, like every run after it. It used every thread and read about
  2x faster, so a first run and a later run could not be compared.
---
Start-up times (`SF_STARTUP_TIMES=1`) now show SDL video, joystick and gamepad init as their own steps. On the Windows PC,
gamepad init takes 0.0 ms (n=12), so it starts as before. Findings for the clang-cl 25 px lag row and the Windows micro-dab
gap are in docs/design/perf-scoreboard.md (Method).
