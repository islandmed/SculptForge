---
changed: Build checks: a full platform run no longer loses green tests to a slow picture upload, and its longest part is shorter. Nothing changes in the app.
---
- ci.yml: pictures only of failed tests (plus FAIL-*.png and replays), 14 days, in steps that can't change the job's verdict. Until now every
  job sent its whole folder, about 41 GB per matrix; nothing read it.
  Pictures of green tests: a filter T0 with SF_T0_SHOTS=1 (READY pictures come from there), or the PC's build/ui-shots.
- Linux x86_64 in three parts instead of two (longest part's tests about 33 instead of 46 min on the slow runners of run 51638253081). The
  75 minute limit is unchanged.
