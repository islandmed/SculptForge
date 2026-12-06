---
changed: Nothing a user sees: the build configure fails when a UI test script that names a fixed ui-shots/ folder runs as several ctest entries (size variants) without being listed for a shared lock (SF_UI_SHARED_DIR_SCRIPTS), so two variants can no longer share a capture folder unnoticed.
---
Test-only. Stacked on fix/splat-train-flake (its lock is the first entry in the list).
