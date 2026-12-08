---
changed: Internal: a streaming reader and writer for very large PNGs (BigImage), the base for 16K textures.
---
Reviewers: src/core/BigImage.{h,cpp} is a parser of untrusted files (own inflate, row at a time, limits before allocation); tests/test_big_image.cpp covers it with bit-flipped and truncated files. Shared with the UV displacement branch (EXR / TIFF readers plug in as subclasses).
