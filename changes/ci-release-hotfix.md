---
tour: none (release tooling only, nothing users see)
changed: Repo tooling only: a patch release of already-landed shell, UI, strings or docs fixes can be cut as a hotfix from the last tag (scripts/release.sh --hotfix), with every gate except the PC suite, and is merged into main afterwards. No app change.
---
Eligibility is mechanical (tools/release/hotfix_eligible.py); anything outside its allowlist takes the full train.
