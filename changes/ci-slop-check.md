---
---
Repo tooling only: T0 runs tools/ci/slop_check.py on the branch's added lines (long function, copied block, duplicate helper, TODO without an issue, untested file, dead switch). Report-only for now, with fixtures in ctest (`slop_check`). `[t0 full]` is also honoured when t0-ci tests a branch merged with its base, and then runs every unit case. No app change.
