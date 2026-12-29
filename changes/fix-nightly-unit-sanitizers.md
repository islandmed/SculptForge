---
changed: Tests: every unit test can run under the address and undefined-behaviour sanitizers in the nightly workflow, started by hand for now. A
  report ends only its own test, so one run names every finding with its stack. Nothing changes in the app.
---
A test that read past the end of a vector stood on main unseen; the sanitizer build only fed the file readers.
