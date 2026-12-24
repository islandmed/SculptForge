---
changed: Build checks: the test jobs are planned with fresh times, and by the parts of the app a change touches, so a long set of tests no longer runs into the time limit of one job. Nothing changes in the app.
---
tools/ci/shard.py --areas, tools/ci/test_costs.json (eight green full runs of 12-23).
