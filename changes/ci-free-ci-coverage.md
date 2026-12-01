---
changed: **Developer tooling**: more automatic checks on every change and every night: the macOS build now runs a set of interface tests and keeps their screenshots, the Mac updater's replace, rollback and quarantine steps are tested with the real system tools, and each night every file reader is tried against thousands of damaged files under memory-error checkers.
---
Tooling only; nothing users see. Jobs and limits: docs/testing-flow.md ("T3 nightly") and .github/WORKFLOWS.md.
