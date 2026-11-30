// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The local patch in the vendored stb_image (third_party/stb/SOURCE.txt): a PNG whose first IDAT chunk is empty decodes
// without memcpy(NULL, src, 0) (undefined behaviour; the nightly file-reader fuzz found it, 11-29). The patch line must
// survive an stb update: the second test fails when it is gone.
#include "TestHarness.h"

#include "core/BakeImage.h"
#include "core/Image.h"
#include "io/Zip.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace sf;

namespace {

void put32be(std::vector<uint8_t>& b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.insert(b.begin() + std::ptrdiff_t(at + size_t(i)), uint8_t(v >> (24 - 8 * i)));
}

} // namespace

TEST(stb_png_with_an_empty_first_idat_decodes) {
    Image img;
    img.width = img.height = 4;
    img.rgba.assign(4 * 4 * 4, 200);
    std::vector<uint8_t> png;
    CHECK(img.encodePng(png));
    // An empty IDAT (length 0, type, CRC of the type alone) just before the first real one.
    size_t at = 8;
    while (at + 8 <= png.size() && std::string(png.begin() + std::ptrdiff_t(at + 4), png.begin() + std::ptrdiff_t(at + 8)) != "IDAT") {
        const uint32_t len = uint32_t(png[at]) << 24 | uint32_t(png[at + 1]) << 16 | uint32_t(png[at + 2]) << 8 | png[at + 3];
        at += 12 + len;
    }
    CHECK(at + 8 <= png.size());
    const uint8_t type[4] = {'I', 'D', 'A', 'T'};
    put32be(png, at, crc32(type, 4)); // (inserted in reverse: CRC, type, length end up in order)
    png.insert(png.begin() + std::ptrdiff_t(at), type, type + 4);
    put32be(png, at, 0);
    Image back;
    std::string err;
    CHECK(Image::decode(png.data(), png.size(), back, err));
    CHECK(back.width == 4 && back.height == 4 && back.rgba == img.rgba);
    int w = 0, h = 0, c = 0;
    std::vector<uint16_t> px;
    CHECK(decodePng16(png.data(), png.size(), w, h, c, px, err) && w == 4 && h == 4);
}

TEST(stb_local_patch_is_still_there) {
    const std::filesystem::path header =
        std::filesystem::path(SF_TEST_DATA_DIR) / ".." / ".." / "third_party" / "stb" / "stb_image.h";
    std::ifstream f(header, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::erase(text, '\r'); // (a Windows checkout has CRLF line ends; the patch is the same)
    CHECK(!text.empty());
    const std::string head = "static int stbi__getn(stbi__context *s, stbi_uc *buffer, int n)\n{\n", patch = "   if (n == 0) return 1;";
    const size_t fn = text.find(head);
    CHECK(fn != std::string::npos);
    const bool kept = fn != std::string::npos && text.compare(fn + head.size(), patch.size(), patch) == 0;
    if (!kept) std::fprintf(stderr, "stb_image.h lost its local patch (third_party/stb/SOURCE.txt): put it back\n");
    CHECK(kept);
}
