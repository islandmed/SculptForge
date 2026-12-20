# Translations

The interface is in English plus ten languages (`src/app/I18n.h`). The English text is the key; a label without an
entry stays English, so a missing line never breaks the interface.

## Where the strings are

Each language's table is a folder of fragments, `src/app/i18n/<lang>/*.inc` (`es`, `zh-TW`, `zh-CN`, `ja`, `it`,
`pt-BR`, `fr`, `de`, `ru`, `ko`), one per feature or area. A fragment holds table entries and comments only:

```cpp
    // --- Tube (Tool > Tube, PanelTube.cpp) ---
    {"Sharp corner", "Angle vif"},
```

At configure time CMake writes `i18n_<lang>.inc`, an `#include` of every fragment sorted by file name, and
`src/app/I18n<Language>.cpp` includes it inside its array. A new or removed fragment is picked up by the next build.
The conventions of each language (vocabulary, tone, the glyphs the font has) are in the header of its `I18n<Language>.cpp`.

## Adding strings

- **A new feature or panel gets a new fragment**, named after it, with the same name in every language
  (`fr/turntable-video.inc`, `de/turntable-video.inc`, ...). Two branches then add different files and don't conflict.
- A small fix to strings that already have a home: edit that fragment.
- The numbered fragments (`000-...` on) are the tables as they were when they were split (0.16.18). New fragments don't
  need a number: the order never changes a lookup.
- One entry per English text across all of a language's fragments. `tools/i18n/coverage.py --check` (test
  `i18n_coverage`) lists missing strings and names the fragment and line of a key defined twice;
  `i18n_tables_are_well_formed` checks printf conversions and spacing.
- New CJK characters: run `tools/i18n/subset_cjk_font.py` (it reads the fragments); `i18n_cjk_table_fits_the_font`
  names any character a font lacks.

## A branch from before the split

A branch started before 0.16.18 adds its strings to the old full tables in `src/app/I18n<Language>.cpp`, and every one
of those files conflicts when it meets main. The merge queue resolves this by itself when it can (below). By hand:

```sh
git merge origin/main                            # conflicts in src/app/I18n*.cpp
git checkout --theirs src/app/I18n[A-Z]*.cpp      # main's version: the array includes the fragments
tools/i18n/to_fragments.py --name <feature>       # your base..HEAD table edits, into src/app/i18n/<lang>/<feature>.inc
tools/i18n/coverage.py --check
git add -A src/app && git commit
```

`to_fragments.py` appends the lines your branch added to `<feature>.inc` in each language, takes the lines it removed or
changed out of the fragment that holds them now, and skips entries main already has word for word. It writes nothing if
a removed line can't be found exactly once; edit the fragments by hand then. Changes to the header comments of the old
files are not carried over (it says so). To replay a range onto a new branch instead, give `--base` (the old branch's
fork point) and `--tip` (the old branch).

## In the merge queue

When two branches conflict only in translation fragments, the queue merges them mechanically if each side only adds
lines (both sides' entries are kept) and no English key ends up twice. A branch from before the split that conflicts in
`I18n<Language>.cpp` is migrated the same way as above, into `src/app/i18n/<lang>/<branch>.inc`. A conflict it can't
resolve this way (a changed line, a duplicate key) drops the branch: merge `origin/main` with the recipe above and queue
it again.
