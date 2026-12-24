// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Big images (core/BigImage.h): the streaming PNG reader decodes what stb and our own writer produce (every colour
// type and depth, all five row filters), the writer's files decode with stb, rows convert to the format and channel
// count asked for, TiledChannel keeps 16-bit and float data exactly and samples bilinearly, and damaged or hostile
// files are errors, never crashes.
#include "TestHarness.h"

#include "core/BigImage.h"
#include "core/Image.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>

using namespace sf;

namespace {

std::string tmpPath(const char* name) {
    return (std::filesystem::temp_directory_path() / (std::string("sf_bigimage_") + name)).string();
}

std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// A smooth-and-noisy test picture (compresses a little, has edges for the filters).
uint8_t pat(int x, int y, int c) { return uint8_t((x * 3 + y * 5 + c * 40 + ((x ^ y) & 7) * 9) & 255); }

bool writeBig(const std::string& path, int w, int h, int ch, int bits, std::string& err, const std::vector<uint8_t>* src8 = nullptr) {
    BigPngWriter wr;
    if (!wr.open(path, w, h, ch, bits, err)) return false;
    std::vector<uint8_t> r8(size_t(w) * size_t(ch));
    std::vector<uint16_t> r16(size_t(w) * size_t(ch));
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < ch; ++c) {
                const uint8_t v = src8 ? (*src8)[(size_t(y) * size_t(w) + size_t(x)) * size_t(ch) + size_t(c)] : pat(x, y, c);
                r8[size_t(x) * size_t(ch) + size_t(c)] = v;
                r16[size_t(x) * size_t(ch) + size_t(c)] = uint16_t(v * 257 + (x & 1));
            }
        if (!wr.writeRow(bits == 16 ? static_cast<const void*>(r16.data()) : r8.data(), err)) return false;
    }
    return wr.finish(err);
}

} // namespace

TEST(big_image_writer_files_decode_with_stb) {
    for (int ch = 1; ch <= 4; ++ch) {
        const std::string p = tmpPath("w.png");
        std::string err;
        CHECK(writeBig(p, 301, 97, ch, 8, err));
        Image img;
        CHECK(Image::load(p, img, err));
        CHECK(img.width == 301 && img.height == 97);
        bool same = true;
        for (int y = 0; y < 97 && same; ++y)
            for (int x = 0; x < 301 && same; ++x) {
                const uint8_t* px = &img.rgba[(size_t(y) * 301 + size_t(x)) * 4];
                if (ch >= 3) same = px[0] == pat(x, y, 0) && px[1] == pat(x, y, 1) && px[2] == pat(x, y, 2);
                else same = px[0] == pat(x, y, 0);
                if (ch == 4) same = same && px[3] == pat(x, y, 3);
            }
        CHECK(same);
        std::filesystem::remove(p);
    }
}

TEST(big_image_reader_round_trips_8_and_16_bit) {
    for (int bits : {8, 16})
        for (int ch = 1; ch <= 4; ++ch) {
            const std::string p = tmpPath("rt.png");
            std::string err;
            CHECK(writeBig(p, 517, 131, ch, bits, err));
            auto r = openBigImage(p, err);
            CHECK(r != nullptr);
            if (!r) continue;
            CHECK(r->width() == 517 && r->height() == 131 && r->channels() == ch && r->bitsPerChannel() == bits);
            bool same = true;
            std::vector<uint16_t> row(517 * size_t(ch));
            std::vector<uint8_t> row8(517 * size_t(ch));
            for (int y = 0; y < 131; ++y) {
                if (bits == 16) {
                    CHECK(r->readRow(row.data(), BigFormat::U16, 0, err));
                    for (int x = 0; x < 517; ++x)
                        for (int c = 0; c < ch; ++c) same = same && row[size_t(x) * size_t(ch) + size_t(c)] == uint16_t(pat(x, y, c) * 257 + (x & 1));
                } else {
                    CHECK(r->readRow(row8.data(), BigFormat::U8, 0, err));
                    for (int x = 0; x < 517; ++x)
                        for (int c = 0; c < ch; ++c) same = same && row8[size_t(x) * size_t(ch) + size_t(c)] == pat(x, y, c);
                }
            }
            CHECK(same);
            CHECK(r->done());
            CHECK(!r->readRow(row.data(), BigFormat::U16, 0, err));
            r.reset(); // (Windows will not delete a file that is still open)
            std::filesystem::remove(p);
        }
}

TEST(big_image_reader_reads_stb_files_every_filter) {
    // stb writes PNGs with all five filters in play (its heuristic picks per row); a noisy picture exercises them.
    std::mt19937 rng(7);
    const int w = 333, h = 200;
    Image img;
    img.width = w, img.height = h, img.rgba.resize(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < 4; ++c)
                img.rgba[(size_t(y) * w + size_t(x)) * 4 + size_t(c)] = uint8_t(y % 5 == 0 ? rng() : x * (c + 1) + y * (y % 4 + 1));
    const std::string p = tmpPath("stb.png");
    std::string err;
    CHECK(img.savePng(p, err));
    auto r = openBigImage(p, err);
    CHECK(r != nullptr);
    if (r) {
        CHECK(r->channels() == 4);
        std::vector<uint8_t> row(size_t(w) * 4);
        bool same = true;
        for (int y = 0; y < h; ++y) {
            CHECK(r->readRow(row.data(), BigFormat::U8, 4, err));
            same = same && std::memcmp(row.data(), &img.rgba[size_t(y) * w * 4], row.size()) == 0;
        }
        CHECK(same);
    }
    r.reset(); // (Windows will not delete a file that is still open)
    std::filesystem::remove(p);
}

TEST(big_image_row_conversions) {
    const std::string p = tmpPath("conv.png");
    std::string err;
    CHECK(writeBig(p, 64, 4, 3, 8, err));
    auto r = openBigImage(p, err);
    CHECK(r != nullptr);
    if (!r) return;
    std::vector<uint8_t> rgba(64 * 4);
    CHECK(r->readRow(rgba.data(), BigFormat::U8, 4, err));
    CHECK(rgba[3] == 255 && rgba[0] == pat(0, 0, 0));
    std::vector<float> g(64);
    CHECK(r->readRow(g.data(), BigFormat::F32, 1, err));
    const float luma = (pat(5, 1, 0) * 0.2126f + pat(5, 1, 1) * 0.7152f + pat(5, 1, 2) * 0.0722f) / 255.0f;
    CHECK(std::fabs(g[5] - luma) < 0.002f);
    std::vector<uint16_t> w16(64 * 3);
    CHECK(r->readRow(w16.data(), BigFormat::U16, 3, err));
    CHECK(w16[0] == pat(0, 2, 0) * 257);
    r.reset(); // (Windows will not delete a file that is still open)
    std::filesystem::remove(p);
}

TEST(big_image_large_sparse_png_streams) {
    // A 16384 x 2048 PNG written and read row by row: memory stays a few rows (no whole-image vector exists here).
    const std::string p = tmpPath("wide.png");
    std::string err;
    BigPngWriter wr;
    CHECK(wr.open(p, 16384, 2048, 4, 8, err));
    std::vector<uint8_t> row(16384 * 4);
    for (int y = 0; y < 2048; ++y) {
        for (int x = 0; x < 16384; ++x) {
            row[size_t(x) * 4] = uint8_t((x >> 6) + y);
            row[size_t(x) * 4 + 1] = uint8_t(y >> 3);
            row[size_t(x) * 4 + 2] = 40;
            row[size_t(x) * 4 + 3] = 255;
        }
        CHECK(wr.writeRow(row.data(), err));
    }
    CHECK(wr.finish(err));
    CHECK(std::filesystem::file_size(p) < 16384ull * 2048 * 4 / 4); // it compresses
    auto r = openBigImage(p, err);
    CHECK(r != nullptr && r->width() == 16384);
    if (r) {
        int rows = 0;
        bool same = true;
        CHECK(forEachRow(*r, BigFormat::U8, 4, [&](int y, const void* rp) {
            const uint8_t* q = static_cast<const uint8_t*>(rp);
            same = same && q[16383 * 4] == uint8_t((16383 >> 6) + y) && q[1] == uint8_t(y >> 3);
            ++rows;
            return true;
        }, err));
        CHECK(rows == 2048 && same);
    }
    r.reset(); // (Windows will not delete a file that is still open)
    std::filesystem::remove(p);
}

TEST(big_image_writer_to_memory) {
    std::vector<uint8_t> png;
    std::string err;
    BigPngWriter wr;
    CHECK(wr.openMemory(png, 77, 40, 3, 8, err));
    std::vector<uint8_t> row(77 * 3);
    for (int y = 0; y < 40; ++y) {
        for (int x = 0; x < 77; ++x)
            for (int c = 0; c < 3; ++c) row[size_t(x) * 3 + size_t(c)] = pat(x, y, c);
        CHECK(wr.writeRow(row.data(), err));
    }
    CHECK(wr.finish(err));
    Image img;
    CHECK(Image::decode(png.data(), png.size(), img, err));
    CHECK(img.width == 77 && img.height == 40 && img.rgba[(size_t(5) * 77 + 9) * 4 + 1] == pat(9, 5, 1));
    BigPngWriter aborted;
    std::vector<uint8_t> none;
    CHECK(aborted.openMemory(none, 4, 4, 1, 8, err));
    aborted.abort();
    CHECK(none.empty());
}

TEST(big_image_writer_cancel_removes_the_file) {
    const std::string p = tmpPath("cancel.png");
    std::string err;
    BigPngWriter wr;
    CHECK(wr.open(p, 8, 8, 1, 8, err));
    CHECK(std::filesystem::exists(p));
    wr.abort();
    CHECK(!std::filesystem::exists(p));
}

TEST(big_image_tiled_channel_keeps_precision_and_samples) {
    std::string err;
    TiledChannel t;
    CHECK(t.allocate(700, 300, TiledChannel::Depth::U16, 0, err));
    for (int y = 0; y < 300; ++y)
        for (int x = 0; x < 700; ++x) t.set(x, y, float((x * 7 + y * 13) % 65536) / 65535.0f);
    bool exact = true;
    for (int y = 0; y < 300; y += 7)
        for (int x = 0; x < 700; x += 5) exact = exact && std::fabs(t.texel(x, y) - float((x * 7 + y * 13) % 65536) / 65535.0f) < 1e-5f;
    CHECK(exact);
    CHECK(std::fabs(t.sample(0.5f / 700.0f, 0.5f / 300.0f) - t.texel(0, 0)) < 1e-6f); // a texel centre
    const float mid = t.sample(1.0f / 700.0f, 0.5f / 300.0f); // between texel 0 and 1 of row 0
    CHECK(std::fabs(mid - 0.5f * (t.texel(0, 0) + t.texel(1, 0))) < 1e-5f);
    CHECK(std::fabs(t.sample(-1.0f, -1.0f) - t.texel(0, 0)) < 1e-6f); // clamps
    CHECK(t.sample(std::nanf(""), 0.5f) == 0.0f && t.sample(0.5f, INFINITY) == 0.0f); // degenerate UVs: no undefined cast
    TiledChannel f;
    CHECK(f.allocate(300, 300, TiledChannel::Depth::F32, 0, err));
    f.set(299, 299, 12.5f);
    CHECK(f.texel(299, 299) == 12.5f && f.texel(1000, 1000) == 12.5f);
    TiledChannel big;
    CHECK(!big.allocate(32768, 32768, TiledChannel::Depth::F32, 1ull << 30, err)); // refused before allocating
    CHECK(err.find("memory") != std::string::npos);
}

TEST(big_image_tiled_channel_loads_a_png_channel) {
    const std::string p = tmpPath("tiled.png");
    std::string err;
    CHECK(writeBig(p, 600, 280, 3, 16, err));
    TiledChannel t;
    CHECK(t.loadFile(p, 1, 0, err));
    CHECK(t.width() == 600 && t.height() == 280 && t.depth() == TiledChannel::Depth::U16);
    bool same = true;
    for (int y = 0; y < 280; y += 3)
        for (int x = 0; x < 600; x += 2) same = same && std::fabs(t.texel(x, y) - float(pat(x, y, 1) * 257 + (x & 1)) / 65535.0f) < 1e-5f;
    CHECK(same);
    std::filesystem::remove(p);
}

TEST(big_image_hostile_files_are_errors) {
    std::string err;
    CHECK(!openBigImageMemory(reinterpret_cast<const uint8_t*>("not a png at all"), 16, err));
    // Valid files, then truncated and bit-flipped copies: reading ends with an error or the full image, never a crash.
    const std::string p = tmpPath("hostile.png");
    CHECK(writeBig(p, 200, 150, 4, 8, err));
    const std::vector<uint8_t> good = readFile(p);
    std::filesystem::remove(p);
    std::mt19937 rng(11);
    int errors = 0;
    for (int trial = 0; trial < 300; ++trial) {
        std::vector<uint8_t> bad = good;
        if (trial % 3 == 0) bad.resize(rng() % bad.size());
        else
            for (int k = 0; k < 1 + int(rng() % 6); ++k) bad[rng() % bad.size()] ^= uint8_t(1u << (rng() % 8));
        std::string e;
        auto r = openBigImageMemory(bad.data(), bad.size(), e);
        if (!r) {
            ++errors;
            continue;
        }
        std::vector<uint8_t> row(size_t(r->width()) * 4);
        while (!r->done())
            if (!r->readRow(row.data(), BigFormat::U8, 4, e)) {
                ++errors;
                break;
            }
    }
    CHECK(errors > 50);
    // A header that claims a huge image is refused before any memory is made.
    std::vector<uint8_t> huge = good;
    huge[16] = 0x7F, huge[17] = 0xFF, huge[18] = 0xFF, huge[19] = 0xFF; // width
    std::string e;
    CHECK(!openBigImageMemory(huge.data(), huge.size(), e));
    CHECK(e.find("too large") != std::string::npos);
}
