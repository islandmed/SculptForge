---
security: **Image files**: a damaged PNG whose first image-data chunk is empty is now read safely (found by the new nightly file-reader fuzz).
---
One local patch in the vendored stb_image 2.30 (third_party/stb/SOURCE.txt): stbi__getn returns early for n == 0, so memcpy(NULL, src, 0) never runs. tests/test_stb_patch.cpp decodes such a PNG and fails if an stb update drops the line. DEPS: cto CODEOWNERS.
