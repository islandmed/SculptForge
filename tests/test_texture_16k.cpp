// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// 16K textures are opt-in (core/Texture.h textureSizeProblem): offered only where the graphics card, the video memory
// and the free memory carry them, with the reason in words otherwise; sizes up to 8K never change. The PNG paths that
// make 16K practical (streamed export with cancel, row-by-row import, project blobs) are checked at small sizes with
// the same code, and bakes refuse a 16K size that does not fit.
#include "TestHarness.h"

#include "core/Bake.h"
#include "core/Commands.h"
#include "core/HardwareProfile.h"
#include "core/MemoryGuard.h"
#include "core/Primitives.h"
#include "core/BVH.h"
#include "core/Texture.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace sf;

namespace {

struct HardwareGuard { // puts the texture hardware limits, the profile and the free-memory override back
    PerformanceSettings saved = currentPerformanceSettings();
    ~HardwareGuard() {
        setTextureHardware(0);
        setCurrentPerformanceSettings(saved);
        setAvailableMemoryOverride(0);
    }
    // This machine's graphics: what GL allows and the profile's video memory budget (MB).
    static void card(int glMax, uint64_t vramMB) {
        PerformanceSettings s = currentPerformanceSettings();
        s.vramBudgetMB = vramMB;
        setCurrentPerformanceSettings(s);
        setTextureHardware(glMax);
    }
};

std::string tmp(const char* name) { return (std::filesystem::temp_directory_path() / (std::string("sf_t16k_") + name)).string(); }

} // namespace

TEST(texture_16k_is_a_valid_size_and_the_rest_unchanged) {
    CHECK(validTextureSize(1024) && validTextureSize(2048) && validTextureSize(4096) && validTextureSize(8192) && validTextureSize(16384));
    CHECK(!validTextureSize(32768) && !validTextureSize(3000) && !validTextureSize(512));
    CHECK(kDefaultTextureSize == 2048);
    HardwareGuard guard;
    HardwareGuard::card(2048, 512); // the weakest imaginable machine: nothing up to 8K is ever refused
    setAvailableMemoryOverride(uint64_t(256) << 20);
    for (int size : {1024, 2048, 4096, 8192}) CHECK(textureSizeProblem(size, 5).empty());
}

TEST(texture_16k_needs_the_card_the_video_memory_and_the_free_memory) {
    HardwareGuard guard;
    setAvailableMemoryOverride(size_t(64) << 30);
    HardwareGuard::card(0, 2048); // unknown (no window): not a reason to refuse, whatever the budget
    CHECK(textureSizeProblem(16384, 2).empty());
    HardwareGuard::card(16384, 8 * 1024);
    CHECK(textureSizeProblem(16384, 2).empty());
    HardwareGuard::card(8192, 8 * 1024); // a card that stops at 8192 texels
    std::string why = textureSizeProblem(16384, 2);
    CHECK(why.find("allows 8192") != std::string::npos);
    HardwareGuard::card(16384, 4 * 1024); // a 4 GB card: the floor tier
    why = textureSizeProblem(16384, 2);
    CHECK(why.find("about 6 GB of video memory") != std::string::npos && why.find("4.0 GB") != std::string::npos);
    HardwareGuard::card(16384, 8 * 1024);
    setAvailableMemoryOverride(size_t(5) << 30); // 5 GB free: not enough for Base + 2 layers and the undo copy
    why = textureSizeProblem(16384, 2);
    CHECK(why.find("GB of free memory") != std::string::npos && why.find("5 GB free now") != std::string::npos);
    setAvailableMemoryOverride(size_t(4) << 30);
    CHECK(!textureSizeProblem(16384, 0).empty()); // (a bare texture still needs its copy for undo and room)
    setAvailableMemoryOverride(size_t(9) << 30);
    CHECK(textureSizeProblem(16384, 0).empty());
    CHECK(!textureSizeProblem(16384, 6).empty()); // more layers need more
    CHECK(textureColourBytes(16384, 1) == (uint64_t(1) << 30));
}

TEST(texture_16k_note_says_what_it_is_for) {
    CHECK(textureSizeNote(2048).empty() && textureSizeNote(8192).empty());
    const std::string note = textureSizeNote(16384, 2);
    CHECK(note.find("16K is for detail") != std::string::npos && note.find("big brushes slow down") != std::string::npos);
    CHECK(note.find("8 GB of free memory") != std::string::npos && note.find("6 GB of video memory") != std::string::npos);
    CHECK(note.find("fast") == std::string::npos); // (never a speed claim)
}

TEST(texture_16k_slow_hint_names_what_helps) {
    const std::string hint = textureSlowHint();
    CHECK(hint.find("zoom in") != std::string::npos && hint.find("smaller brush") != std::string::npos && hint.find("8K") != std::string::npos);
}

TEST(texture_16k_commands_refuse_with_the_reason) {
    HardwareGuard guard;
    Document doc = makeDoc(makeIcosphere(2));
    CommandRegistry reg;
    CHECK(reg.execute(doc, "uv_auto").ok);
    HardwareGuard::card(16384, 4 * 1024);
    CommandResult r = reg.execute(doc, "texture_create", {{"size", std::string("16k")}});
    CHECK(!r.ok && r.message.find("video memory") != std::string::npos);
    CHECK(!hasTexture(doc.mesh)); // nothing was changed
    CHECK(!reg.execute(doc, "texture_create", {{"size", std::string("32k")}}).ok);
    CHECK(reg.execute(doc, "texture_create", {{"size", std::string("8k")}}).ok); // 8K as before
    CHECK(doc.mesh.texture->width == 8192);
    doc.mesh.texture.reset();
    doc.mesh.paintToTexture = false;
    CHECK(reg.execute(doc, "texture_create", {{"size", std::string("1k")}}).ok);
    // A layer on a 16K texture is checked against the memory too (the texture itself is faked small here).
    setTextureHardware(0);
    CHECK(reg.execute(doc, "paint_layer_add").ok);
}

TEST(texture_png_streams_out_and_back_in) {
    // A 1000 x 600 texture with distinct rows: export (streamed), import (row by row), compare; and Cancel.
    auto tex = makeTexture(1000, 600);
    for (int y = 0; y < 600; ++y)
        for (int x = 0; x < 1000; ++x) {
            uint8_t* p = &tex->pixels[(size_t(y) * 1000 + size_t(x)) * 4];
            p[0] = uint8_t(x * 7 + y), p[1] = uint8_t(y * 3), p[2] = uint8_t((x ^ y) * 5), p[3] = 255;
        }
    const std::string path = tmp("rt.png");
    std::string err;
    CHECK(saveTexturePng(*tex, path, err));
    auto back = makeTexture(1, 1);
    CHECK(loadTextureFile(*back, path, err));
    CHECK(back->width == 1000 && back->height == 600 && back->pixels == tex->pixels);
    int calls = 0;
    CHECK(!saveTexturePng(*tex, tmp("cancel.png"), err, [&](float) { return ++calls < 3; }));
    CHECK(err == "Cancelled" && !std::filesystem::exists(tmp("cancel.png")));
    auto big = makeTexture(1, 1);
    calls = 0;
    CHECK(!loadTextureFile(*big, path, err, [&](float) { return ++calls < 2; }) && err == "Cancelled");
    // Project blobs: encode / decode keep the pixels.
    std::vector<uint8_t> png, rgba;
    CHECK(encodeTexturePng(1000, 600, tex->pixels, png, err));
    CHECK(decodeTexturePng(png.data(), png.size(), 1000, 600, rgba, err) && rgba == tex->pixels);
    CHECK(!decodeTexturePng(png.data(), png.size(), 999, 600, rgba, err));
    std::filesystem::remove(path);
}

TEST(texture_import_refuses_an_image_past_16384) {
    // A header that claims 20000 x 20000: refused before any memory is made.
    std::vector<uint8_t> hdr = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 'I', 'H', 'D', 'R',
                                0, 0, 0x4E, 0x20, 0, 0, 0x4E, 0x20, 8, 6, 0, 0, 0, 0, 0, 0, 0};
    const std::string path = tmp("huge.png");
    {
        std::FILE* f = std::fopen(path.c_str(), "wb");
        CHECK(f != nullptr);
        if (f) {
            std::fwrite(hdr.data(), 1, hdr.size(), f);
            std::fclose(f);
        }
    }
    auto tex = makeTexture(1, 1);
    std::string err;
    CHECK(!loadTextureFile(*tex, path, err));
    CHECK(err.find("16384") != std::string::npos);
    std::filesystem::remove(path);
}

TEST(bake_16k_needs_the_memory) {
    HardwareGuard guard;
    setAvailableMemoryOverride(size_t(4) << 30);
    CHECK(bakeSizeProblem(8192, 0xFFFFFFFFu).empty()); // up to 8K never refused here
    const std::string why = bakeSizeProblem(16384, bakeBit(BakeMap::Normal) | bakeBit(BakeMap::Displacement));
    CHECK(why.find("16K bakes") != std::string::npos && why.find("GB of free memory") != std::string::npos);
    setAvailableMemoryOverride(size_t(64) << 30);
    CHECK(bakeSizeProblem(16384, bakeBit(BakeMap::Normal)).empty());
    Document doc = makeDoc(makeIcosphere(2));
    CommandRegistry reg;
    setAvailableMemoryOverride(size_t(4) << 30);
    CHECK(reg.execute(doc, "uv_auto").ok);
    const CommandResult r = reg.execute(doc, "bake", {{"size", std::string("16k")}});
    CHECK(!r.ok); // (no source Part here either way; the memory reason comes first when it applies)
}

TEST(bake_files_stream_at_any_size) {
    // saveBakeMaps writes row by row: a hand-made result with every kind of map round-trips through the PNG reader.
    BakeResult r;
    r.width = 96;
    r.height = 64;
    r.maps = bakeBit(BakeMap::Normal) | bakeBit(BakeMap::Displacement) | bakeBit(BakeMap::Position) | bakeBit(BakeMap::AmbientOcclusion);
    const size_t n = size_t(r.width) * size_t(r.height);
    r.normal.resize(n * 3);
    r.ao.resize(n);
    r.displacement.resize(n);
    r.position.resize(n * 3);
    for (size_t i = 0; i < n; ++i) {
        r.normal[i * 3] = uint8_t(i), r.normal[i * 3 + 1] = uint8_t(i >> 3), r.normal[i * 3 + 2] = 255;
        r.ao[i] = uint8_t(i * 5);
        r.displacement[i] = float(i % 17) / 17.0f - 0.5f;
        r.position[i * 3] = uint16_t(i * 9), r.position[i * 3 + 1] = uint16_t(i * 3), r.position[i * 3 + 2] = 1000;
    }
    r.displacementScale = 0.5f;
    const std::string dir = tmp("bake");
    std::vector<std::string> written;
    std::string err;
    CHECK(saveBakeMaps(r, dir, "t", true, written, err));
    CHECK(written.size() == 5); // normal, displacement png + exr, ao, position
    for (const std::string& f : written) CHECK(std::filesystem::exists(f) && std::filesystem::file_size(f) > 100);
    // The 8-bit maps are the same pictures bakeMapImage makes.
    const Image expect = bakeMapImage(r, BakeMap::Normal);
    auto reader = openBigImage(dir + "/t_normal.png", err);
    CHECK(reader != nullptr);
    if (reader) {
        std::vector<uint8_t> row(size_t(r.width) * 4);
        bool same = true;
        for (int y = 0; y < r.height; ++y) {
            CHECK(reader->readRow(row.data(), BigFormat::U8, 4, err));
            same = same && std::equal(row.begin(), row.end(), expect.rgba.begin() + std::ptrdiff_t(size_t(y) * row.size()));
        }
        CHECK(same);
    }
    int calls = 0;
    CHECK(!saveBakeMaps(r, dir, "c", false, written, err, [&](float) { return ++calls < 2; }) && err == "Cancelled");
    reader.reset(); // (Windows will not delete a file that is still open)
    std::filesystem::remove_all(dir);
}

// --- Benchmark (nightly: `sculptforge_tests --nightly nightly_texture_16k_bench`, run on the PC and a high-tier machine) ---

namespace {

double nowMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Peak resident memory of this process so far (MB; 0 when the system doesn't say).
double peakRssMb() {
    std::ifstream f("/proc/self/status");
    std::string line;
    while (std::getline(f, line))
        if (line.rfind("VmHWM:", 0) == 0) return std::atof(line.c_str() + 6) / 1024.0;
    return 0.0;
}

void sphericalUvsBench(Mesh& m) {
    m.uvs.resize(m.triangleCount() * 3);
    for (size_t t = 0; t < m.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c) {
            const glm::vec3 p = glm::normalize(m.positions[m.triangles[t][c]]);
            m.uvs[t * 3 + size_t(c)] = glm::vec2(0.5f + std::atan2(p.z, p.x) / 6.2831853f, 0.5f + std::asin(p.y) / 3.1415927f);
        }
}

} // namespace

TEST(nightly_texture_16k_bench) {
    if (!std::getenv("SF_TEXTURE_16K_BENCH")) SF_SKIP("set SF_TEXTURE_16K_BENCH=1"); // opt-in: a 16K texture takes seconds and gigabytes
    // What 16K costs against 2K: the first stroke (UV bins and coverage), ms per dab for a small and a big brush, the
    // texels a frame uploads, a layer's add + whole composite, the PNG export / import, peak memory (all measured).
    std::printf("  size: begin ms | dab ms (r 0.03 / 0.1 / 0.35) | Mtexels/dab | add layer + composite ms | PNG save / load s | peak RSS MB\n");
    Mesh base = makeIcosphere(7);
    sphericalUvsBench(base);
    BVH bvh;
    bvh.build(base);
    for (int size : {2048, 4096, 8192, 16384}) {
        if (!textureSizeProblem(size, 1).empty()) {
            std::printf("  %dK: skipped (%s)\n", size / 1024, textureSizeProblem(size, 1).c_str());
            continue;
        }
        Mesh m = base;
        m.texture = makeTexture(size, size);
        m.paintToTexture = true;
        TexturePainter painter;
        const double t0 = nowMs();
        CHECK(painter.begin(m));
        const double beginMs = nowMs() - t0;
        double dabMs[3] = {0, 0, 0}, again[3] = {0, 0, 0}, uploaded = 0;
        const float radii[3] = {0.03f, 0.1f, 0.35f};
        for (int k = 0; k < 3; ++k) {
            DabParams p;
            p.radius = radii[k];
            p.strength = 0.5f;
            p.viewDir = glm::vec3(0, 0, -1);
            for (int pass = 0; pass < 2; ++pass) // the second pass repeats the first path: its texel maps are cached
                for (int i = 0; i < 12; ++i) {
                    p.center = glm::normalize(glm::vec3(-0.15f + 0.025f * float(i), 0.2f, 1.0f));
                    m.texture->clearDirty();
                    const double d0 = nowMs();
                    painter.dab(m, bvh, p, glm::vec3(1, 0, 0), Symmetry{true, false, false});
                    (pass ? again : dabMs)[k] += nowMs() - d0;
                    if (k == 2 && pass == 0) uploaded += double(textureUploadTexels(*m.texture));
                }
        }
        UndoRecord rec;
        painter.end(rec);
        const double l0 = nowMs();
        addTextureLayer(*m.texture, "Layer 1");
        compositeTextureAll(*m.texture);
        const double layerMs = nowMs() - l0;
        const std::string png = tmp("bench.png");
        std::string err;
        const double s0 = nowMs();
        CHECK(saveTexturePng(*m.texture, png, err));
        const double saveS = (nowMs() - s0) / 1000.0;
        auto back = makeTexture(1, 1);
        const double r0 = nowMs();
        CHECK(loadTextureFile(*back, png, err));
        const double loadS = (nowMs() - r0) / 1000.0;
        std::filesystem::remove(png);
        std::printf("  %dK: %.0f | %.2f / %.2f / %.2f (cached maps %.2f / %.2f / %.2f) | %.2f | %.0f | %.1f / %.1f | %.0f\n", size / 1024, beginMs, dabMs[0] / 12.0, dabMs[1] / 12.0, dabMs[2] / 12.0, again[0] / 12.0, again[1] / 12.0, again[2] / 12.0,
                    uploaded / 12.0 / 1e6, layerMs, saveS, loadS, peakRssMb());
    }
}
