---
changed: Test selection (tools/test/impacted.py): a changed website/ file now runs every test whose source names it
  (tests/*.cpp, tests/ui/*.sfui, the scripts a test runs), including a path built at run time from a header's URL, and the unit cases
  of those tests' areas (a site-area change used to run only the site cases), plus the public-email check. Nothing a user sees changes.
---
CI tooling only; the app is unchanged.
