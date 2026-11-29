---
security: **File reading**: a damaged USDZ or project file whose last archive entry has an empty name is now read safely (found by the new nightly file-reader fuzz).
---
src/io/Zip.cpp readStoredZipIndex indexed one past the end of the central directory buffer (no byte was read; undefined behaviour that _GLIBCXX_ASSERTIONS stops on). Audit of the file: every other &tail[]/&z[] index is bounded by a check that leaves at least 2-8 bytes.
