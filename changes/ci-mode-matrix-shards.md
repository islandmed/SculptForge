---
tour: none (test harness only, nothing users see)
changed: Repo tooling only: the mode-matrix UI test clears splats between cases (Sculpt to Splats had left its cloud in
  the document and slowed every later case 3x on software-GL runners) and runs as eight shards instead of four. No app change.
---
Budgets unchanged: every shard now runs 13-25 s on the ARM64 runner (was 14-185 s).
