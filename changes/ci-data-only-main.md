---
changed: Build checks: a website or docs change on top of an unfinished or failed check no longer counts as passed, the missing tests run with it; the hourly statistics start no check of their own. Nothing changes in the app.
---
.github/workflows/ci.yml (step diff), tools/ci/full_reuse.py `--last-green`.
