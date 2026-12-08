---
changed: Repo tooling only: an iPad TestFlight run waiting for approval no longer holds up other iPad CI runs. No app change.
---
Reviewers: .github/workflows/ios.yml concurrency group gets a `-tf` / `-ci` suffix (`github.event_name == 'workflow_dispatch' && inputs.testflight`), so a dispatch parked on the testflight environment approval blocks only other TestFlight dispatches. Dispatches stay uncancelled (retro 93). tools/release/check_workflows.py check_dispatch_cancel now requires every input in the env-gated job's `if:` to be in the group; self-test case added.
