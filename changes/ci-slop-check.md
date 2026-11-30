---
changed: **Test flow**: T0 now runs a report-only "slop check" on the lines a branch adds (a function grown past 150 lines, a copied 10-line block, a duplicate helper, a TODO without an issue, a new file no test names, a new switch nothing reads); it fails nothing yet. `[t0 full]` is also honoured when a branch is tested merged with its base.
---
Tooling only; nothing users see. tools/ci/slop_check.py, its fixtures (the `slop_check` test) and docs/testing-flow.md.
