---
changed: The interface translations live in one file per feature or area (`src/app/i18n/<lang>/`), assembled at build
  time, so translation fixes and new features no longer collide in one big table per language. No text changes.
no test: zero string changes (fragments byte-identical to the old tables); the i18n ctests and coverage.py cover the tables
---
New features add a fragment (docs/translations.md); branches from before the split resolve their table conflicts
with tools/i18n/to_fragments.py.
