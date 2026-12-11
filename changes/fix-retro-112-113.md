---
tour: none (CI only)
changed: Development checks: a failing guard in the automatic pre-merge test run now reports which check failed, and code changes are checked on Windows and macOS before they are accepted.
---
CI only, nothing users see. A red guard in the T0 build job (for example test_timing_guard) now ends with a t0-result that names the check
(the verdict job found no plan.json when only one artifact matched its download pattern); t0-ci.sh also falls back to the build job's own
verdict. ~/Work/.sf/winci.sh (ready.sh) now asks for a green Windows + macOS CI run on the sha for any src/ or tests/ change.
