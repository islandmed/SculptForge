# Translation table fragments

Each language's table is the fragments in `<lang>/*.inc`, assembled by CMake into `I18n<Language>.cpp`. A new feature
gets a new fragment (same name in every language); a branch from before the split uses `tools/i18n/to_fragments.py`.
How it all works: [docs/translations.md](../../../docs/translations.md).
