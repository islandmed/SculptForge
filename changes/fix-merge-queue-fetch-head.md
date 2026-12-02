---
changed: **Developer tooling**: the merge queue's batch run now merges exactly the commit each pull request's checks ran on, drops a pull request whose head moved, and always cleans up its temporary worktree; a new test runs a whole batch against a local origin.
---
Tooling only; nothing users see. scripts/merge-queue.sh run_batch, tests/merge_queue_test.sh.
