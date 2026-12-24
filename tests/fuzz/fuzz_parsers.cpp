// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sf_fuzz_parsers: a time-boxed mutation fuzz of every file reader a user can hand a file from elsewhere (project, PNG,
// EXR, glTF/GLB, OBJ, PLY, STL, FBX, USD (usda, usdz; UsdSkel rigs), stored ZIP, the store build's billing snapshot, Forge Notes forge-notes.json,
// a shared Bench .sfbench and ui.json's Benches through the layout reader). Each reader gets a good file written by our own writer as the
// seed, then thousands of damaged copies (bit flips, hostile integers, cut and spliced bytes, absurd numbers in text):
// every one must be read or refused, never crash, hang or allocate wildly. Built with the tests; the
// nightly Sanitizers job (.github/workflows/nightly.yml) builds it with ASan + UBSan + _GLIBCXX_ASSERTIONS, where a
// bad read stops the run. The in-tree fuzz tests (tests/test_malformed_files.cpp and others) keep the known cases.
//
//   sf_fuzz_parsers [--seconds N] [--seed S] [--out DIR] [--only NAME]   N seconds over all readers (default 60)
//   sf_fuzz_parsers --replay FILE --only NAME                             one input again, e.g. a saved crash
//
// Before each input is read it is written to DIR/current-<reader>.<ext> (and removed after the run), so a crash or a
// sanitizer report leaves the input that caused it behind for the job's artifact. A reader that takes over 30 s on
// one input is reported as a hang (exit 3). The member key reader joins the list when it lands.
#include "app/Benches.h"
#include "core/BakeImage.h"
#include "core/BigImage.h"
#include "core/BigImageFormats.h"
#include "core/Document.h"
#include "core/HidProbe.h"
#include "core/Image.h"
#include "core/PaintLayer.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/ReviewPack.h"
#include "core/Splats.h"
#include "core/Texture.h"
#include "core/BrushAlpha.h"
#include "core/LitSphere.h"
#include "core/Vdm.h"
#include "ai/RenderBridge.h"
#include "../TinyexrSeed.h"
#include "tinyexr.h"
#include "core/StoreMembership.h"
#include "core/MemberToken.h"
#include "../member_token_fixtures.h"
#include "ai/ArtCraft.h"
#include "io/FbxIO.h"
#include "io/GltfIO.h"
#include "io/ObjIO.h"
#include "io/PlyIO.h"
#include "io/StlIO.h"
#include "io/UsdIO.h"
#include "core/Skeleton.h"
#include "core/Undo.h"
#include "io/Zip.h"

#include <atomic>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace sf;
namespace fs = std::filesystem;

namespace {

using Bytes = std::string;

struct Reader {
    const char* name;
    const char* ext;
    bool text; // also gets the number mutations
    std::function<bool(const std::string& path, Bytes& seed)> makeSeed;
    std::function<void(const std::string& path)> read;
};

Bytes readAll(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

void writeAll(const std::string& path, const Bytes& b) {
    std::ofstream(path, std::ios::binary).write(b.data(), std::streamsize(b.size()));
}

// A seed from a writer: it writes `path`, the bytes are read back.
bool seedFrom(const std::string& path, Bytes& seed, const std::function<bool(std::string&)>& write) {
    std::string err;
    if (!write(err)) {
        std::fprintf(stderr, "seed %s: %s\n", path.c_str(), err.c_str());
        return false;
    }
    seed = readAll(path);
    return !seed.empty();
}

// A small mesh with vertex paint and two paint layers, so the GLB / USD / PLY seeds carry the layer attributes their readers parse.
Mesh seedMesh() {
    Mesh m = makeIcosphere(2);
    m.colors.assign(m.vertexCount(), glm::vec3(0.5f));
    addPaintLayer(m, "Dirt");
    addPaintLayer(m, "Tint");
    for (size_t k = 0; k < m.paintLayers.size(); ++k)
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            m.paintLayers[k].color[v] = glm::vec3(float(v % 7) / 7.0f, float(k) * 0.5f, 0.25f);
            m.paintLayers[k].alpha[v] = float(v % 3) * 0.5f;
        }
    m.paintLayers[1].blend = BlendMode::Multiply;
    compositePaintAll(m);
    return m;
}

// A sphere with UVs and a small colour texture: its GLB embeds the PNG that the glTF base colour reader decodes.
Mesh texturedSeedMesh() {
    Mesh m = makeIcosphere(1);
    for (uint32_t t = 0; t < m.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c) {
            const glm::vec3& p = m.positions[m.triangles[t][c]];
            m.uvs.push_back(glm::vec2(p.x * 0.4f + 0.5f, p.y * 0.4f + 0.5f));
        }
    m.texture = makeTexture(8, 8);
    for (size_t i = 0; i < m.texture->pixels.size(); i += 4) m.texture->pixels[i] = uint8_t(i);
    return m;
}


// The decode that keeps half channels half (a reader that wants the raw 16-bit samples, like the displacement texture reader).
void decodeKeepingHalf(const Bytes& b) {
    const auto* data = reinterpret_cast<const unsigned char*>(b.data());
    EXRVersion version;
    EXRHeader header;
    InitEXRHeader(&header);
    EXRImage image;
    InitEXRImage(&image);
    const char* err = nullptr;
    if (ParseEXRVersionFromMemory(&version, data, b.size()) == TINYEXR_SUCCESS && !version.multipart && !version.tiled &&
        ParseEXRHeaderFromMemory(&header, &version, data, b.size(), &err) == TINYEXR_SUCCESS) {
        const int64_t w = int64_t(header.data_window.max_x) - header.data_window.min_x + 1;
        const int64_t h = int64_t(header.data_window.max_y) - header.data_window.min_y + 1;
        if (w > 0 && h > 0 && w * h <= (int64_t(1) << 22)) {
            // (HALF stays HALF; FLOAT stays FLOAT: the requested type is the stored one)
            if (LoadEXRImageFromMemory(&image, &header, data, b.size(), &err) == TINYEXR_SUCCESS) FreeEXRImage(&image);
            else if (image.images) FreeEXRImage(&image);
        }
    }
    if (err) FreeEXRErrorMessage(err);
    FreeEXRHeader(&header);
}

// Every shipping caller of tinyexr on one file (a user-chosen .exr alpha, Lit Sphere image, VDM or render still).
void readTinyexr(const std::string& path) {
    std::string e;
    BrushAlpha alpha;
    BrushAlpha::fromFile(path, "fuzz", false, alpha, e);
    const Bytes b = readAll(path);
    CustomLitSphere sphere;
    decodeLitSphereImage(reinterpret_cast<const unsigned char*>(b.data()), b.size(), sphere, e);
    VectorDisplacement vdm;
    decodeVdmExr(reinterpret_cast<const unsigned char*>(b.data()), b.size(), vdm, e);
    Image img;
    sf::renderbridge::loadImage(path, img, e);
    decodeKeepingHalf(b);
}

std::vector<Reader> readers() {
    std::vector<Reader> r;
    r.push_back({"project", "sfproj", false,
                 [](const std::string& p, Bytes& s) {
                     Document d;
                     d.setMesh(seedMesh());
                     return seedFrom(p, s, [&](std::string& e) { return saveProject(p, d, e); });
                 },
                 [](const std::string& p) {
                     Document d;
                     std::string e;
                     loadProject(p, d, e);
                     Image thumb;
                     loadProjectThumbnail(p, thumb, e);
                 }});
    r.push_back({"zip", "zip", false,
                 [](const std::string& p, Bytes& s) {
                     std::vector<ZipEntry> entries(2);
                     entries[0].name = "a.json";
                     entries[0].data.assign(40, uint8_t('{'));
                     entries[1].name = "b.bin";
                     entries[1].data.assign(300, uint8_t(7));
                     return seedFrom(p, s, [&](std::string& e) { return writeStoredZip(p, entries, 64, e); });
                 },
                 [](const std::string& p) {
                     std::vector<ZipEntry> entries;
                     std::vector<ZipFileEntry> index;
                     std::string e;
                     readStoredZip(p, entries, e);
                     readStoredZipIndex(p, index, e);
                 }});
    r.push_back({"png", "png", false,
                 [](const std::string& p, Bytes& s) {
                     Image img;
                     img.width = img.height = 8;
                     img.rgba.resize(8 * 8 * 4);
                     for (size_t i = 0; i < img.rgba.size(); ++i) img.rgba[i] = uint8_t(i * 13);
                     return seedFrom(p, s, [&](std::string& e) { return img.savePng(p, e); });
                 },
                 [](const std::string& p) {
                     const Bytes b = readAll(p);
                     Image img;
                     std::string e;
                     Image::decode(reinterpret_cast<const unsigned char*>(b.data()), b.size(), img, e);
                     int w = 0, h = 0, c = 0;
                     Image::dimensions(reinterpret_cast<const unsigned char*>(b.data()), b.size(), w, h);
                     std::vector<uint16_t> px;
                     decodePng16(reinterpret_cast<const uint8_t*>(b.data()), b.size(), w, h, c, px, e);
                 }});
    // The streaming PNG reader of big images (core/BigImage.h): the seed is a 16-bit RGB file of our own writer, the
    // reader decodes every row it can and the tiled store takes a channel; limits keep each input quick.
    r.push_back({"bigpng", "png", false,
                 [](const std::string& p, Bytes& s) {
                     return seedFrom(p, s, [&](std::string& e) {
                         BigPngWriter w;
                         if (!w.open(p, 33, 21, 3, 16, e)) return false;
                         std::vector<uint16_t> row(33 * 3);
                         for (int y = 0; y < 21; ++y) {
                             for (size_t i = 0; i < row.size(); ++i) row[i] = uint16_t(i * 977 + size_t(y) * 31);
                             if (!w.writeRow(row.data(), e)) return false;
                         }
                         return w.finish(e);
                     });
                 },
                 [](const std::string& p) {
                     const Bytes b = readAll(p);
                     std::string e;
                     BigImageLimits lim;
                     lim.maxSide = 4096;
                     lim.maxPixels = uint64_t(1) << 22;
                     if (auto r = openBigImageMemory(reinterpret_cast<const uint8_t*>(b.data()), b.size(), e, lim)) {
                         TiledChannel t;
                         t.load(*r, 0, uint64_t(1) << 26, e);
                     }
                     if (auto r = openBigImageMemory(reinterpret_cast<const uint8_t*>(b.data()), b.size(), e, lim))
                         forEachRow(*r, BigFormat::F32, 4, [](int, const void*) { return true; }, e);
                 }});
    r.push_back({"exr", "exr", false,
                 [](const std::string& p, Bytes& s) {
                     std::vector<float> px(4 * 4 * 3, 0.25f);
                     return seedFrom(p, s, [&](std::string& e) { return saveExr(p, 4, 4, 3, px, e); });
                 },
                 [](const std::string& p) {
                     int w = 0, h = 0, c = 0;
                     std::vector<float> px;
                     std::string e;
                     probeExr(p, w, h, e);
                     loadExr(p, w, h, c, px, e, int64_t(1) << 22);
                 }});
    // The big-image readers for EXR and TIFF (core/BigImageExr.cpp, BigImageTiff.cpp) through openBigImage: every row they
    // give, and the tiled store takes a channel; limits keep each input quick. The TIFF seed is a 16-bit grey PackBits file.
    auto bigRead = [](const std::string& p) {
        std::string e;
        BigImageLimits lim;
        lim.maxSide = 4096;
        lim.maxPixels = uint64_t(1) << 22;
        if (auto r = openBigImage(p, e, lim)) {
            TiledChannel t;
            t.load(*r, 0, uint64_t(1) << 26, e);
        }
        if (auto r = openBigImage(p, e, lim)) forEachRow(*r, BigFormat::F32, 4, [](int, const void*) { return true; }, e);
    };
    r.push_back({"bigexr", "exr", false,
                 [](const std::string& p, Bytes& s) {
                     std::vector<float> px(9 * 7 * 3);
                     for (size_t i = 0; i < px.size(); ++i) px[i] = float(i % 11) * 0.1f - 0.3f;
                     return seedFrom(p, s, [&](std::string& e) { return saveExr(p, 9, 7, 3, px, e); });
                 },
                 bigRead});
    r.push_back({"bigtiff", "tif", false,
                 [](const std::string& p, Bytes& s) {
                     const int w = 16, h = 8;
                     auto le16 = [](Bytes& b, uint16_t v) { b.push_back(char(v & 255)); b.push_back(char(v >> 8)); };
                     auto le32 = [&](Bytes& b, uint32_t v) { le16(b, uint16_t(v & 65535)); le16(b, uint16_t(v >> 16)); };
                     Bytes data; // two strips of four rows, PackBits literal runs
                     std::vector<uint32_t> off, cnt;
                     for (int strip = 0; strip < 2; ++strip) {
                         off.push_back(uint32_t(8 + data.size()));
                         for (int row = 0; row < 4; ++row) {
                             data.push_back(char(w * 2 - 1)); // a literal run of one row (32 bytes)
                             for (int x = 0; x < w; ++x) le16(data, uint16_t((x * 4001 + (strip * 4 + row) * 977) & 65535));
                         }
                         cnt.push_back(uint32_t(8 + data.size()) - off.back());
                     }
                     if (data.size() & 1) data.push_back(0);
                     Bytes b = {'I', 'I', 42, 0};
                     const uint32_t ifd = uint32_t(8 + data.size());
                     le32(b, ifd);
                     b.insert(b.end(), data.begin(), data.end());
                     const uint32_t arrays = ifd + 2 + 12 * 10 + 4; // strip offsets and counts follow the IFD
                     auto entry = [&](uint16_t tag, uint16_t type, uint32_t n, uint32_t v) {
                         le16(b, tag), le16(b, type), le32(b, n), le32(b, v);
                     };
                     le16(b, 10);
                     entry(256, 4, 1, uint32_t(w));
                     entry(257, 4, 1, uint32_t(h));
                     entry(258, 3, 1, 16);
                     entry(259, 3, 1, 32773);
                     entry(262, 3, 1, 1);
                     entry(273, 4, 2, arrays);
                     entry(277, 3, 1, 1);
                     entry(278, 4, 1, 4);
                     entry(279, 4, 2, arrays + 8);
                     entry(284, 3, 1, 1);
                     le32(b, 0);
                     le32(b, off[0]), le32(b, off[1]), le32(b, cnt[0]), le32(b, cnt[1]);
                     return seedFrom(p, s, [&](std::string& e) {
                         std::ofstream f(p, std::ios::binary);
                         f.write(b.data(), std::streamsize(b.size()));
                         if (!f) e = "write failed";
                         return bool(f);
                     });
                 },
                 bigRead});
    // The same four callers over the compressions and sample types tinyexr decodes (none = the uncompressed chunk copies).
    static const struct { const char* name; int channels, compression, pixelType; } kTinyexr[] = {
        {"tinyexr_none_float", 3, TINYEXR_COMPRESSIONTYPE_NONE, TINYEXR_PIXELTYPE_FLOAT},
        {"tinyexr_none_half", 3, TINYEXR_COMPRESSIONTYPE_NONE, TINYEXR_PIXELTYPE_HALF},
        {"tinyexr_none_grey", 1, TINYEXR_COMPRESSIONTYPE_NONE, TINYEXR_PIXELTYPE_HALF},
        {"tinyexr_none_rgba", 4, TINYEXR_COMPRESSIONTYPE_NONE, TINYEXR_PIXELTYPE_FLOAT},
        {"tinyexr_rle", 3, TINYEXR_COMPRESSIONTYPE_RLE, TINYEXR_PIXELTYPE_HALF},
        {"tinyexr_zips", 3, TINYEXR_COMPRESSIONTYPE_ZIPS, TINYEXR_PIXELTYPE_FLOAT},
        {"tinyexr_zip", 4, TINYEXR_COMPRESSIONTYPE_ZIP, TINYEXR_PIXELTYPE_HALF},
        {"tinyexr_piz", 3, TINYEXR_COMPRESSIONTYPE_PIZ, TINYEXR_PIXELTYPE_HALF},
        {"tinyexr_pxr24", 3, TINYEXR_COMPRESSIONTYPE_PXR24, TINYEXR_PIXELTYPE_HALF},
    };
    for (const auto& t : kTinyexr)
        r.push_back({t.name, "exr", false,
                     [t](const std::string& p, Bytes& s) {
                         s = sf::test::tinyexrSeed(t.channels, t.compression, t.pixelType);
                         return !s.empty();
                     },
                     readTinyexr});
    r.push_back({"glb", "glb", true,
                 [](const std::string& p, Bytes& s) {
                     return seedFrom(p, s, [&](std::string& e) { return saveGlb(p, seedMesh(), "Seed", e); });
                 },
                 [](const std::string& p) {
                     Mesh m;
                     SplatCloud splats;
                     std::string e;
                     loadGltf(p, m, e, &splats);
                 }});
    r.push_back({"glb_textured", "glb", true,
                 [](const std::string& p, Bytes& s) {
                     return seedFrom(p, s, [&](std::string& e) { return saveGlb(p, texturedSeedMesh(), "Seed", e); });
                 },
                 [](const std::string& p) {
                     Mesh m;
                     std::string e;
                     loadGltf(p, m, e, nullptr);
                 }});
    // File > ArtCraft's checks and private copy (ai/ArtCraft.h): the same damaged GLBs through stage(), then the importer.
    r.push_back({"artcraft_glb", "glb", true,
                 [](const std::string& p, Bytes& s) {
                     return seedFrom(p, s, [&](std::string& e) { return saveGlb(p, texturedSeedMesh(), "Seed", e); });
                 },
                 [](const std::string& p) {
                     ai::artcraft::Staged st = ai::artcraft::stage(p);
                     if (st.ok) {
                         Mesh m;
                         std::string e;
                         loadGltf(st.path, m, e, nullptr);
                     }
                     ai::artcraft::discard(st);
                 }});
    r.push_back({"obj", "obj", true,
                 [](const std::string& p, Bytes& s) {
                     return seedFrom(p, s, [&](std::string& e) { return saveObj(p, seedMesh(), e); });
                 },
                 [](const std::string& p) {
                     std::vector<MeshObject> objects;
                     std::string e;
                     loadObj(p, objects, e);
                 }});
    r.push_back({"ply", "ply", true,
                 [](const std::string& p, Bytes& s) {
                     return seedFrom(p, s, [&](std::string& e) { return savePlyMesh(p, seedMesh(), e); });
                 },
                 [](const std::string& p) {
                     Mesh m;
                     SplatCloud splats;
                     PlyContent content;
                     std::string e;
                     loadPly(p, m, splats, content, e);
                 }});
    r.push_back({"splat_ply", "ply", false,
                 [](const std::string& p, Bytes& s) {
                     SplatCloud c;
                     c.resize(16, 1);
                     for (size_t i = 0; i < c.size(); ++i) c.positions[i] = glm::vec3(float(i), 0.0f, 1.0f);
                     return seedFrom(p, s, [&](std::string& e) { return saveSplatPly(p, c, e); });
                 },
                 [](const std::string& p) {
                     Mesh m;
                     SplatCloud splats;
                     PlyContent content;
                     std::string e;
                     loadPly(p, m, splats, content, e);
                 }});
    r.push_back({"stl", "stl", false,
                 [](const std::string& p, Bytes& s) {
                     return seedFrom(p, s, [&](std::string& e) { return saveStl(p, seedMesh(), e); });
                 },
                 [](const std::string& p) {
                     Mesh m;
                     std::string e;
                     loadStl(p, m, e);
                 }});
    r.push_back({"forge_notes", "json", true,
                 [](const std::string& p, Bytes& s) {
                     // A seed with every kind of item: pins with a thread, each mark kind, a view.
                     ReviewFeedback fb;
                     fb.pack = "seed";
                     fb.reviewer = "Seed";
                     ReviewPin pin;
                     pin.id = "p1";
                     pin.position = {0.1f, 0.2f, 0.3f};
                     pin.thread = {{"A", "2026-12-06T10:00:00Z", "Comment"}, {"B", "2026-12-06T11:00:00Z", "Reply"}};
                     fb.pins.push_back(pin);
                     for (const auto kind : {ReviewMark::Kind::Stroke, ReviewMark::Kind::Arrow, ReviewMark::Kind::Circle, ReviewMark::Kind::Text}) {
                         ReviewMark m;
                         m.id = "m" + std::to_string(fb.marks.size() + 1);
                         m.kind = kind;
                         m.points = {{0, 0, 0}, {0.5f, 0.5f, 0}, {1, 0, 0}};
                         m.radius = 0.2f;
                         m.text = "Note";
                         fb.marks.push_back(m);
                     }
                     ReviewView v;
                     v.id = "v1";
                     v.name = "Front";
                     v.marks = {"m1", "m2"};
                     v.pins = {"p1"};
                     fb.views.push_back(v);
                     return seedFrom(p, s, [&](std::string& e) { return saveReviewFeedback(p, fb, e); });
                 },
                 [](const std::string& p) {
                     ReviewFeedback fb;
                     std::string e;
                     size_t skipped = 0;
                     if (loadReviewFeedback(p, fb, e, &skipped)) (void)reviewFeedbackJson(fb); // what was read writes back
                     for (const auto& pin : fb.pins)
                         for (const auto& c : pin.thread) (void)reviewLabel(c.author, 40);
                 }});
    // A shared Bench (app/Benches.h readBenchFile): its layout reaches the layout reader (UiLayout fromJson), which until
    // Benches only read our own ui.json. The same bytes also go through ui.json's "benches" block and back.
    r.push_back({"sfbench", "sfbench", true,
                 [](const std::string& p, Bytes& s) {
                     UiLayout l = builtinBenchLayout("paint", 1, standardLayout(1));
                     l.myPanel = {"action:ui.bench.paint", "section:tool.masking"};
                     Bench b;
                     b.name = "Seed";
                     b.mode = "paint";
                     b.layout = toAutosaveJson(l);
                     s = benchFileJson(b, b.name).dump();
                     writeAll(p, s);
                     return true;
                 },
                 [](const std::string& p) {
                     for (int shell : {0, 1}) {
                         Bench b;
                         std::string e;
                         if (!readBenchFile(p, shell, b, e)) continue;
                         UiLayout l;
                         if (fromJson(b.layout, l, e, shell)) (void)toAutosaveJson(l).dump(); // read back what was kept
                         keepPersonalLayout(l, standardLayout(shell));
                     }
                     Json j;
                     std::string e;
                     if (Json::parse(readAll(p), j, e)) {
                         Json block = Json::object();
                         Json list = Json::array();
                         list.push(j);
                         block.set("list", list);
                         block.set("active", j["name"]);
                         (void)benchesToJson(benchesFromJson(block)).dump();
                         (void)benchesToJson(benchesFromJson(j)).dump();
                     }
                 }});
    r.push_back({"fbx", "fbx", false,
                 [](const std::string& p, Bytes& s) {
                     const Mesh m = seedMesh();
                     return seedFrom(p, s, [&](std::string& e) { return saveFbx(p, "Seed", {&m}, FbxExportOptions{}, e); });
                 },
                 [](const std::string& p) {
                     std::vector<MeshObject> objects;
                     std::string e;
                     loadFbx(p, objects, e);
                 }});
    for (const char* ext : {"usda", "usdz"})
        r.push_back({ext, ext, std::strcmp(ext, "usda") == 0,
                     [](const std::string& p, Bytes& s) {
                         const Mesh m = seedMesh();
                         return seedFrom(p, s, [&](std::string& e) { return saveUsd(p, &m, nullptr, "Seed", e); });
                     },
                     [](const std::string& p) {
                         std::vector<MeshObject> objects;
                         SplatCloud splats;
                         std::string e, warnings;
                         loadUsd(p, objects, splats, e, &warnings);
                     }});
    // UsdSkel (core/Skeleton.h, io/UsdIO.cpp): a small rig (tests/data/usdskel_minimal.usda) and variants with no joints,
    // a parent after its child, a joint index out of range and NaN weights. Whatever skin comes through stays in bounds
    // and poses without a non-finite point.
    static const char* kSkel = R"(#usda 1.0
def SkelRoot "Arm"
{
    def Skeleton "Skeleton"
    {
        uniform token[] joints = ["Root", "Root/Elbow", "Root/Elbow/Hand"]
        uniform matrix4d[] bindTransforms = [((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)), ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (1, 0, 0, 1)), ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (2, 0, 0, 1))]
        uniform matrix4d[] restTransforms = [((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)), ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (1, 0, 0, 1)), ((0, 1, 0, 0), (-1, 0, 0, 0), (0, 0, 1, 0), (1, 0, 0, 1))]
    }
    def Mesh "Ribbon" (
        prepend apiSchemas = ["SkelBindingAPI"]
    )
    {
        int[] faceVertexCounts = [4, 4, 4]
        int[] faceVertexIndices = [0, 1, 5, 4, 1, 2, 6, 5, 2, 3, 7, 6]
        point3f[] points = [(0, -0.1, 0), (1, -0.1, 0), (2, -0.1, 0), (3, -0.1, 0), (0, 0.1, 0), (1, 0.1, 0), (2, 0.1, 0), (3, 0.1, 0)]
        int[] primvars:skel:jointIndices = [0, 1, 0, 1, 1, 2, 2, 0, 0, 1, 0, 1, 1, 2, 2, 0] (
            elementSize = 2
            interpolation = "vertex"
        )
        float[] primvars:skel:jointWeights = [1, 0, 0.5, 0.5, 0.25, 0.75, 1, 0, 1, 0, 0.5, 0.5, 0.25, 0.75, 1, 0] (
            elementSize = 2
            interpolation = "vertex"
        )
        matrix4d primvars:skel:geomBindTransform = ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))
        rel skel:skeleton = </Arm/Skeleton>
    }
}
)";
    auto variant = [](const std::string& from, const std::string& to) {
        std::string t = kSkel;
        if (const size_t at = t.find(from); at != std::string::npos) t.replace(at, from.size(), to);
        return t;
    };
    static const std::vector<std::pair<const char*, std::string>> skelSeeds = {
        {"usdskel", kSkel},
        {"usdskel_nojoints", variant("[\"Root\", \"Root/Elbow\", \"Root/Elbow/Hand\"]", "[]")},
        {"usdskel_cycle", variant("[\"Root\", \"Root/Elbow\", \"Root/Elbow/Hand\"]", "[\"Root/Elbow/Hand\", \"Root/Elbow\", \"Root\"]")},
        {"usdskel_range", variant("[0, 1, 0, 1, 1, 2,", "[0, 1, 0, 1, 1, 9,")},
        {"usdskel_nan", variant("[1, 0, 0.5, 0.5,", "[nan, inf, -1, 0.5,")},
    };
    for (const auto& [name, text] : skelSeeds)
        r.push_back({name, "usda", true,
                     [text = text](const std::string& p, Bytes& s) {
                         s = text;
                         writeAll(p, s);
                         return true;
                     },
                     [](const std::string& p) {
                         std::vector<MeshObject> objects;
                         SplatCloud splats;
                         std::string e, warnings;
                         if (!loadUsd(p, objects, splats, e, &warnings)) return;
                         for (MeshObject& o : objects) {
                             const Mesh& m = o.mesh;
                             if (!m.skin) continue;
                             if (!skinFits(m)) std::abort(); // (a skin that doesn't fit its mesh: the sanitizer job keeps it)
                             const size_t joints = m.skin->skeleton->joints.size();
                             for (size_t v = 0; v < m.vertexCount(); ++v)
                                 for (int k = 0; k < 4; ++k)
                                     if (m.skin->weights->joints[v][k] >= joints || !std::isfinite(m.skin->weights->weights[v][k]))
                                         std::abort();
                             Document d;
                             d.setMesh(std::move(o.mesh));
                             PoseSession session;
                             if (!session.begin(d.mesh)) std::abort();
                             std::vector<glm::quat> pose(joints, glm::angleAxis(0.7f, glm::vec3(0.36f, 0.48f, 0.8f)));
                             session.apply(d.mesh, pose);
                             UndoRecord rec = session.finish(d.mesh, d.bvh, "Pose");
                             (void)rec;
                         }
                     }});
    // A posed rig in a project: the skeleton, weights and rest shape read back in bounds or are left out.
    r.push_back({"project_skeleton", "sfproj", false,
                 [](const std::string& p, Bytes& s) {
                     const std::string usda = p + ".seed.usda";
                     writeAll(usda, kSkel);
                     std::vector<MeshObject> objects;
                     SplatCloud splats;
                     std::string e;
                     const bool ok = loadUsd(usda, objects, splats, e) && !objects.empty();
                     fs::remove(usda);
                     if (!ok) return false;
                     Document d;
                     d.setMesh(std::move(objects[0].mesh));
                     std::vector<glm::quat> pose(d.mesh.skin->pose.size(), glm::angleAxis(0.5f, glm::vec3(0, 0, 1)));
                     std::string msg;
                     setSkeletonPose(d, pose, "Pose", msg);
                     return seedFrom(p, s, [&](std::string& err) { return saveProject(p, d, err); });
                 },
                 [](const std::string& p) {
                     Document d;
                     std::string e;
                     if (!loadProject(p, d, e)) return;
                     for (int i = 0; i < d.partCount(); ++i) {
                         const Mesh& m = d.partMesh(i);
                         if (!m.skin) continue;
                         if (m.skin->weights && m.skin->weights->joints.size() == m.vertexCount() && !skinFits(m)) std::abort();
                     }
                     if (skinFits(d.mesh)) {
                         std::vector<glm::quat> pose(d.mesh.skin->pose.size(), glm::quat(1, 0, 0, 0));
                         std::string msg;
                         setSkeletonPose(d, pose, "Reset", msg);
                     }
                 }});
    // The store build's billing snapshot (core/StoreMembership.h): text the Play glue hands the app; read, refused or
    // partly skipped, and whatever comes through stays inside its bounds.
    r.push_back({"store_snapshot", "txt", true,
                 [](const std::string& p, Bytes& s) {
                     s = std::string("sfstore 1\nbilling=ready\npurchases=ok\nmember=1\nproduct=") + store::kProductYearly +
                         "\nrenewing=1\nprice.monthly=US$4.99\nprice.yearly=US$47.99\ntrial.monthly=P7D\nflow=done\nerror=\n";
                     writeAll(p, s);
                     return true;
                 },
                 [](const std::string& p) {
                     store::Snapshot s;
                     if (!store::parseSnapshot(readAll(p), s).empty()) return;
                     if (s.priceMonthly.size() > store::kValueMax || s.priceYearly.size() > store::kValueMax ||
                         s.error.size() > store::kValueMax || (s.member && !store::isMemberProduct(s.product)))
                         std::abort(); // (out of bounds: the sanitizer job keeps the input)
                     store::Cache c;
                     store::observe(c, s, 1800000000);
                     (void)store::isMember(c, s, 1800000000);
                 }});
    // The member sign-in service's answer (core/MemberToken.h): the body as the network handed it. Anything but the genuine
    // token is refused and changes nothing; the genuine one is kept byte for byte.
    r.push_back({"member_token", "txt", true,
                 [](const std::string& p, Bytes& s) {
                     s = member_token_fixtures::kOwn;
                     writeAll(p, s);
                     return true;
                 },
                 [](const std::string& p) {
                     namespace mt = membertoken;
                     mt::Keys keys;
                     if (!mt::keysFromHex(member_token_fixtures::kCurrentKey, member_token_fixtures::kNextKey, keys)) std::abort();
                     uint8_t install[32];
                     mt::installHash(member_token_fixtures::kInstall, install);
                     const std::string body = readAll(p);
                     namespace fx = member_token_fixtures;
                     mt::State s;
                     const mt::Answer a = mt::accept(s, body, keys, install, 1800000000);
                     if (a == mt::Answer::Granted && s.token != fx::kGrant) std::abort();
                     if (a == mt::Answer::Offline && (!s.token.empty() || !s.own.empty() || s.revoked || s.highestSeen != 0)) std::abort();
                     mt::State stored;
                     stored.token = body.size() <= mt::kAnswerMax ? body : std::string();
                     mt::restore(stored, keys, install);
                     if (!stored.token.empty() && stored.token != fx::kGrant) std::abort();
                     (void)mt::status(stored, 1800000000);
                     // Against a held membership and a held ownership: only a genuine answer changes either, and a kind 3 is
                     // never a membership. As the stored own: kept only when it is genuine and says so.
                     for (const char* held : {fx::kGrantOwned, fx::kOwn}) {
                         mt::State h;
                         (void)mt::accept(h, held, keys, install, 1800000000);
                         const mt::State before = h;
                         const mt::Answer b = mt::accept(h, body, keys, install, 1800000000);
                         if ((b == mt::Answer::Offline || b == mt::Answer::Stale) && (h.token != before.token || h.own != before.own))
                             std::abort();
                         if (b == mt::Answer::Owned && (mt::entitled(h, 1800000000) || !h.token.empty())) std::abort();
                     }
                     mt::State owned;
                     owned.own = body.size() <= mt::kAnswerMax ? body : std::string();
                     mt::restore(owned, keys, install);
                     if (mt::entitled(owned, 1800000000)) std::abort();
                     if (mt::appOwned(owned, 1800000000 + 91 * mt::kDay)) std::abort(); // (whatever is stored, 90 days at most)
                     if (!owned.own.empty() && owned.own != fx::kOwn && owned.own != fx::kGrantOwned) std::abort();
                 }});
    // `sculptforge --hid-probe` (core/HidProbe.h): raw SpaceMouse input reports as a device hands them. The file is a run of
    // [id][length][length bytes] records (a length past the end of the file is cut to it); every record reaches
    // HidProbeLog::add in a buffer of exactly its length (a heap block, so a read past the end is the sanitizer's), and the
    // report reader also gets every id and every prefix of the whole file. The text built from the log stays inside its cap.
    r.push_back({"hid_probe", "bin", false,
                 [](const std::string& p, Bytes& s) {
                     s.clear();
                     for (int id : {1, 2, 3, 4, 26}) {
                         const std::vector<uint8_t> body = id <= 2 ? std::vector<uint8_t>{0x10, 0, 0xf0, 0xff, 0x7f, 0x80}
                                                                   : std::vector<uint8_t>{0x05, 0, 0};
                         s += char(id);
                         s += char(body.size());
                         s.append(reinterpret_cast<const char*>(body.data()), body.size());
                     }
                     writeAll(p, s);
                     return true;
                 },
                 [](const std::string& p) {
                     const Bytes b = readAll(p);
                     HidProbeResult res;
                     res.version = b.substr(0, 40);
                     res.os = b.substr(0, 8);
                     HidProbeDevice d;
                     d.name = b.substr(0, 300);
                     res.devices.push_back(d);
                     HidProbeSdl sd;
                     sd.name = b.substr(0, 300);
                     sd.error = b;
                     res.sdl.push_back(sd);
                     size_t i = 0;
                     while (i + 2 <= b.size()) {
                         const uint8_t id = uint8_t(b[i]);
                         const size_t len = std::min<size_t>(uint8_t(b[i + 1]), b.size() - i - 2);
                         const std::vector<uint8_t> report(b.begin() + long(i + 2), b.begin() + long(i + 2 + len));
                         res.log.add(id, report.data(), report.size());
                         i += 2 + len;
                     }
                     for (size_t n = 0; n <= std::min<size_t>(b.size(), 16); ++n) {
                         const std::vector<uint8_t> prefix(b.begin(), b.begin() + long(n));
                         for (uint8_t id = 0; id < 5; ++id) (void)parseSpaceMouseReport(id, prefix.data(), prefix.size());
                     }
                     (void)parseSpaceMouseReport(1, nullptr, 0);
                     if (formatHidProbe(res).size() > kHidProbeMaxChars) std::abort();
                 }});
    return r;
}

// --- Mutations ---

const int64_t kInts[] = {0, 1, -1, 2, 255, 256, 65535, 65536, INT_MAX, INT_MIN, int64_t(UINT_MAX), int64_t(1) << 31,
                         int64_t(1) << 32, INT64_MAX, INT64_MIN, 0x7fffffffffffLL};
const char* kNumbers[] = {"-1", "0", "4294967295", "4294967296", "2147483648", "-2147483649", "99999999999999999999",
                          "1e308", "-1e308", "1e-320", "nan", "inf", "-0", "0x10", "1e9999", "3.4e38", "18446744073709551616"};

void mutateOnce(Bytes& b, std::mt19937_64& rng, bool text) {
    auto pick = [&](size_t n) { return n ? size_t(rng() % n) : size_t(0); };
    const int kinds = text ? 9 : 8;
    switch (int(rng() % uint64_t(kinds))) {
    case 0: // a bit
        if (!b.empty()) b[pick(b.size())] ^= char(1u << (rng() % 8));
        break;
    case 1: // a byte
        if (!b.empty()) b[pick(b.size())] = char(rng() % 256);
        break;
    case 2: { // a hostile integer, 1, 2, 4 or 8 bytes, little or big endian
        if (b.empty()) break;
        const int64_t v = kInts[pick(std::size(kInts))];
        const size_t width = size_t(1) << (rng() % 4), at = pick(b.size());
        const bool big = rng() & 1;
        for (size_t i = 0; i < width && at + i < b.size(); ++i)
            b[at + i] = char(uint64_t(v) >> (8 * (big ? width - 1 - i : i)));
        break;
    }
    case 3: // cut the end off
        b.resize(pick(b.size() + 1));
        break;
    case 4: { // cut a piece out
        if (b.empty()) break;
        const size_t at = pick(b.size()), n = std::min(b.size() - at, size_t(1 + rng() % 64));
        b.erase(at, n);
        break;
    }
    case 5: { // a piece repeated
        if (b.empty() || b.size() > (size_t(8) << 20)) break;
        const size_t at = pick(b.size()), n = std::min(b.size() - at, size_t(1 + rng() % 256));
        b.insert(pick(b.size() + 1), b.substr(at, n));
        break;
    }
    case 6: { // random bytes in
        Bytes junk(1 + rng() % 32, '\0');
        for (char& c : junk) c = char(rng() % 256);
        b.insert(pick(b.size() + 1), junk);
        break;
    }
    case 7: { // a piece copied over another place
        if (b.size() < 2) break;
        const size_t from = pick(b.size()), to = pick(b.size()), n = std::min({b.size() - from, b.size() - to, size_t(1 + rng() % 64)});
        std::memmove(&b[to], &b[from], n);
        break;
    }
    default: { // text: a number replaced by an absurd one
        size_t at = pick(b.size()), tries = 0;
        while (tries++ < 64 && at < b.size() && !(b[at] >= '0' && b[at] <= '9')) at = pick(b.size());
        if (at >= b.size() || !(b[at] >= '0' && b[at] <= '9')) break;
        size_t start = at, end = at;
        while (start > 0 && ((b[start - 1] >= '0' && b[start - 1] <= '9') || b[start - 1] == '.' || b[start - 1] == '-')) --start;
        while (end < b.size() && ((b[end] >= '0' && b[end] <= '9') || b[end] == '.' || b[end] == 'e')) ++end;
        b.replace(start, end - start, kNumbers[pick(std::size(kNumbers))]);
        break;
    }
    }
}

// The watchdog: an input that one reader takes over kHangSeconds on is a hang.
constexpr int kHangSeconds = 30;
std::atomic<int64_t> gStartedMs{0};
std::atomic<bool> gDone{false};
const char* gCurrent = "";
std::string gCurrentPath;

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void watchdog() {
    while (!gDone.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        const int64_t started = gStartedMs.load();
        if (started && nowMs() - started > kHangSeconds * 1000) {
            std::fprintf(stderr, "HANG: reader %s spent over %d s on %s (the input is kept)\n", gCurrent, kHangSeconds,
                         gCurrentPath.c_str());
            std::fflush(stderr);
            std::_Exit(3);
        }
    }
}

const char* arg(int argc, char** argv, const char* name, const char* fallback) {
    for (int i = 1; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], name) == 0) return argv[i + 1];
    return fallback;
}

} // namespace

int main(int argc, char** argv) {
    const double seconds = std::atof(arg(argc, argv, "--seconds", "60"));
    const uint64_t seed = std::strtoull(arg(argc, argv, "--seed", "0"), nullptr, 10);
    const std::string only = arg(argc, argv, "--only", "");
    const std::string replay = arg(argc, argv, "--replay", "");
    const fs::path out = arg(argc, argv, "--out", (fs::temp_directory_path() / "sf_fuzz_parsers").string().c_str());
    std::error_code ec;
    fs::create_directories(out, ec);
    std::vector<Reader> list = readers();
    if (!only.empty()) std::erase_if(list, [&](const Reader& r) { return only != r.name; });
    if (list.empty()) {
        std::fprintf(stderr, "no reader named '%s'\n", only.c_str());
        return 2;
    }
    if (!replay.empty()) {
        list[0].read(replay);
        std::printf("replay %s through %s: read or refused, no crash\n", replay.c_str(), list[0].name);
        return 0;
    }
    std::thread dog(watchdog);
    const double share = seconds / double(list.size());
    int bad = 0;
    std::printf("fuzz: %zu readers, %.0f s each, seed %llu\n", list.size(), share, static_cast<unsigned long long>(seed));
    for (const Reader& r : list) {
        const std::string seedPath = (out / (std::string("seed-") + r.name + "." + r.ext)).string();
        Bytes good;
        if (!r.makeSeed(seedPath, good)) {
            std::printf("  %-10s NO SEED (its writer failed)\n", r.name);
            ++bad;
            continue;
        }
        std::mt19937_64 rng(seed ^ std::hash<std::string>{}(r.name));
        gCurrent = r.name;
        gCurrentPath = (out / (std::string("current-") + r.name + "." + r.ext)).string();
        const int64_t end = nowMs() + int64_t(share * 1000.0);
        long cases = 0;
        int64_t slowest = 0;
        r.read(seedPath); // the good file itself first
        while (nowMs() < end) {
            Bytes b = good;
            const int n = 1 + int(rng() % 8);
            for (int i = 0; i < n; ++i) mutateOnce(b, rng, r.text);
            writeAll(gCurrentPath, b);
            const int64_t t0 = nowMs();
            gStartedMs = t0;
            r.read(gCurrentPath);
            gStartedMs = 0;
            slowest = std::max(slowest, nowMs() - t0);
            ++cases;
        }
        fs::remove(gCurrentPath, ec);
        fs::remove(seedPath, ec);
        std::printf("  %-10s %7ld damaged files, slowest %lld ms\n", r.name, cases, static_cast<long long>(slowest));
        std::fflush(stdout);
    }
    gDone = true;
    dog.join();
    std::printf("fuzz: %s\n", bad ? "a seed could not be written" : "every damaged file was read or refused");
    return bad ? 1 : 0;
}
