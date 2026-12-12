---
fixed: A project's copy of a brush you already have now keeps its "NAME (project)" label whole when the name is long or
  uses non-English letters (it no longer cuts a letter in half), and opening the same project again no longer adds
  another "(project)" copy of a brush that is already there.
testers:
  - Any OS: tune a custom brush, open an older project that carries a different copy of it; the project's copy is "NAME (project)" and yours stays active. Open the same project again: no second copy appears.
  - Any OS: a brush with a 64-letter name ending in an accented letter: its "(project)" copy shows a clean name.
---
Follow-up to fix/brush-save-roundtrip (cto p3s), rides 0.16.9.
