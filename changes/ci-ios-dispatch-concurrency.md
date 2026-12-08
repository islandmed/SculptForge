---
changed: Repo tooling only: a push to main no longer cancels a running iPad TestFlight dispatch (two dispatches queue), and the workflow check enforces it. No app change.
---
Reviewers: ios.yml's concurrency group now includes the event name and only non-dispatch runs cancel; tools/release/check_workflows.py fails a dispatch-only environment job that a push could cancel, with self-test cases.
Also: the iPad simulator build (SF_IOS) gets no wall-clock limit from tests/TestHarness.h timeLimit() (two timing tests failed its job and skipped the upload, 12-07); eight hard-coded limits now go through timeLimit(). SF_BENCH_LIMITS=1 stays strict.
