---
changed: Build checks: the Windows packages of a branch can be built alone, to try them on a PC. Nothing changes in the app.
---
packages.yml input `only`; release.yml refuses such a run (tests/release_promote_run_test.sh).
