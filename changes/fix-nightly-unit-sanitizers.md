---
changed: Tests: every unit test can run under the address and undefined-behaviour sanitizers in the nightly workflow, started by hand for now. A
  report ends only its own test, so one run names every finding with its stack. The app
  behaves the same: one shift by 32 in the tangent code, undefined in C, is written so that it is defined, with the same value.
---
A test that read past the end of a vector stood on main unseen; the sanitizer build only fed the file readers.
