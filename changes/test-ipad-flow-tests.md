---
tour: none (test harness only, nothing users see)
changed: Repo tooling only: a scripted iPad flow suite (taps, typing, keyboard-sized windows, asserting state), a UI-test check that no dialog comes up under a modal, and the iPad-simulator test project. No app change.
---
Reviewers: the app code touched is test-only (UiTest steps and values, Demo's top-layer scan, a real_input flag the UI-test loop reads); nothing runs outside --ui-test.
