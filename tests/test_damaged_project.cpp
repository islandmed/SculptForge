// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
// A damaged file opens and saves. Every file here is made in code.
#include "TestHarness.h"
#include "core/BVH.h"
#include "core/BakeImage.h"
#include "core/BrushAlpha.h"
#include "core/LoadedValues.h"
#include "core/PaintLayer.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Splats.h"
#include "core/Symmetry.h"
#include "core/Texture.h"
#include "core/ThreadPool.h"
#include "core/Undo.h"
#include "io/BlenderBridge.h"
#include "io/BridgeIO.h"
#include "io/FbxIO.h"
#include "io/GltfIO.h"
#include "io/ObjIO.h"
#include "io/PlyIO.h"
#include "io/StlIO.h"
#include "io/UsdIO.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <thread>

using namespace sf;

namespace {

constexpr float kMark = 123.5f;

Mesh markedBox() {
    Mesh m = makeCube(2);
    m.positions[0].x = kMark;
    m.recomputeAllNormals();
    return m;
}

bool replaceAll(std::string& data, const std::string& from, const std::string& to) {
    bool any = false;
    for (size_t at = data.find(from); at != std::string::npos; at = data.find(from, at + to.size()), any = true)
        data.replace(at, from.size(), to);
    return any;
}

template <class T> std::string bytesOf(T v) { return std::string(reinterpret_cast<const char*>(&v), sizeof v); }

bool damage(const std::string& path, const char* word) {
    std::ifstream in(path, std::ios::binary);
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    const bool binary = replaceAll(data, bytesOf(kMark), bytesOf(std::numeric_limits<float>::quiet_NaN())) |
                        replaceAll(data, bytesOf(double(kMark)), bytesOf(std::numeric_limits<double>::quiet_NaN()));
    if (!binary && !replaceAll(data, "123.5", word)) return false;
    std::ofstream(path, std::ios::binary | std::ios::trunc).write(data.data(), std::streamsize(data.size()));
    return true;
}

bool whole(const Mesh& m) {
    for (const auto* list : {&m.positions, &m.normals, &m.colors})
        for (const glm::vec3& v : *list)
            if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) return false;
    return !m.positions.empty();
}

} // namespace

TEST(damaged_project_opens_obj) {
    const std::string path = tempPath("sf_damaged.obj");
    std::string err;
    CHECK(saveObj(path, markedBox(), err));
    CHECK(damage(path, "nan"));
    Mesh m;
    CHECK(loadObj(path, m, err));
    CHECK(whole(m));
    CHECK(saveObj(path, m, err));
}

TEST(damaged_project_opens_ply) {
    const std::string path = tempPath("sf_damaged.ply");
    std::string err;
    CHECK(savePlyMesh(path, markedBox(), err));
    CHECK(damage(path, "nan"));
    Mesh m;
    SplatCloud s;
    PlyContent content;
    CHECK(loadPly(path, m, s, content, err));
    CHECK(whole(m));
    CHECK(savePlyMesh(path, m, err));
}

TEST(damaged_project_opens_stl) {
    const std::string path = tempPath("sf_damaged.stl");
    std::string data(80, ' ');
    data += bytesOf(uint32_t(2));
    const float inf = std::numeric_limits<float>::infinity();
    for (const float x : {inf, 1.0f}) {
        const float y = x == 1.0f ? 1.0f : 0.0f;
        for (const float v : {0.0f, 0.0f, 1.0f, x, y, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f})
            data += bytesOf(v);
        data += bytesOf(uint16_t(0));
    }
    std::ofstream(path, std::ios::binary | std::ios::trunc).write(data.data(), std::streamsize(data.size()));
    std::string err;
    Mesh m;
    CHECK(loadStl(path, m, err, 1.0));
    CHECK(whole(m));
    CHECK(m.triangleCount() == 2);
    CHECK(saveStl(path, m, err));
}

TEST(damaged_project_opens_glb) {
    const std::string path = tempPath("sf_damaged.glb");
    std::string err;
    CHECK(saveGlb(path, markedBox(), "box", err));
    CHECK(damage(path, "nan"));
    Mesh m;
    CHECK(!loadGltf(path, m, err));
    CHECK(!err.empty());
}

TEST(damaged_project_opens_fbx) {
    const std::string path = tempPath("sf_damaged.fbx");
    std::string err;
    const Mesh box = markedBox();
    CHECK(saveFbx(path, "box", {&box}, {}, err));
    CHECK(damage(path, "nan"));
    Mesh m;
    CHECK(loadFbx(path, m, err));
    CHECK(whole(m));
    CHECK(saveFbx(path, "box", {&m}, {}, err));
}

TEST(damaged_project_opens_usd) {
    const std::string path = tempPath("sf_damaged.usda");
    std::string err;
    const Mesh box = markedBox();
    CHECK(saveUsd(path, &box, nullptr, "box", err));
    CHECK(damage(path, "1e999"));
    Mesh m;
    SplatCloud s;
    CHECK(loadUsd(path, m, s, err));
    CHECK(whole(m));
    CHECK(m.triangleCount() == box.triangleCount());
    CHECK(saveUsd(path, &m, nullptr, "box", err));
}

TEST(damaged_project_opens_bridge) {
    const std::string path = tempPath("sf_damaged.sfbridge");
    std::string err;
    CHECK(saveBridge(path, markedBox(), "box", err));
    CHECK(damage(path, "nan"));
    Mesh m;
    CHECK(loadBridge(path, m, err));
    CHECK(whole(m));
    CHECK(saveBridge(path, m, "box", err));
}

TEST(damaged_project_opens_and_saves) {
    const std::string path = tempPath("sf_damaged.sfproj");
    std::string err;
    const float bad = std::numeric_limits<float>::quiet_NaN();
    Document doc = makeDoc(makeCube(2));
    addPaintLayer(doc.mesh, "Layer 1");
    doc.mesh.positions[0].x = bad;
    doc.mesh.mask.assign(doc.mesh.positions.size(), 0.0f);
    doc.mesh.mask[1] = bad;
    doc.mesh.paintLayers[0].color[2].x = bad;
    doc.mesh.paintLayers[0].alpha[2] = 1.0f;
    doc.mesh.colors.clear(); // (made again from the layers on opening)
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(whole(back.mesh));
    for (const float v : back.mesh.mask)
        CHECK(std::isfinite(v));
    CHECK(saveProject(path, back, err));
}

TEST(damaged_project_texture) {
    Mesh m = makeCube(2);
    m.uvs.assign(m.triangles.size() * 3, glm::vec2(0.0f));
    m.uvs[0] = {0.05f, 0.05f}, m.uvs[1] = {0.9f, 0.05f}, m.uvs[2] = {0.05f, 0.9f};
    m.uvs[3] = {0.1f, 0.1f}, m.uvs[4] = {1.0e30f, 0.1f}, m.uvs[5] = {0.1f, 1.0e30f};
    TexelTile tile;
    for (uint32_t t = 0; t < 64; ++t) CHECK(texelTile(m, 512, 512, t, tile));
    m.texture = makeTexture(512, 512);
    BVH bvh;
    bvh.build(m);
    TexturePainter painter;
    m.paintToTexture = true;
    CHECK(painter.begin(m));
    DabParams p;
    p.center = m.positions[m.triangles[1].x];
    p.viewDir = -glm::normalize(p.center);
    p.radius = 3.0f;
    p.strength = 1.0f;
    painter.dab(m, bvh, p, glm::vec3(0.2f), Symmetry{false, false, false});
    UndoRecord record;
    painter.end(record);
}

TEST(damaged_project_paint_ply) {
    const std::string path = tempPath("sf_damaged_paint.ply");
    std::string data = "ply\nformat binary_little_endian 1.0\nelement vertex 3\nproperty float x\nproperty float y\n"
                       "property float z\nproperty float red\nproperty float green\nproperty float blue\n"
                       "element face 1\nproperty list uchar int vertex_indices\nend_header\n";
    const float bad = std::numeric_limits<float>::quiet_NaN();
    for (const float v : {0.0f, 0.0f, 0.0f, bad, 0.5f, 0.5f, 1.0f, 0.0f, 0.0f, 0.5f, 0.5f, 0.5f, 0.0f, 1.0f, 0.0f, 0.5f, 0.5f, 0.5f})
        data += bytesOf(v);
    data += bytesOf(uint8_t(3));
    for (const int32_t i : {0, 1, 2}) data += bytesOf(i);
    std::ofstream(path, std::ios::binary | std::ios::trunc).write(data.data(), std::streamsize(data.size()));
    std::string err;
    Mesh m;
    SplatCloud s;
    PlyContent content;
    CHECK(loadPly(path, m, s, content, err));
    CHECK(whole(m));
    addPaintLayer(m, "Layer 1");
    compositePaintAll(m);
    CHECK(whole(m));
}

TEST(damaged_project_paint_glb) {
    const std::string path = tempPath("sf_damaged_paint.glb");
    std::string err;
    Mesh box = makeCube(2);
    box.colors.assign(box.positions.size(), glm::vec3(0.5f));
    box.colors[0].x = kMark;
    CHECK(saveGlb(path, box, "box", err));
    CHECK(damage(path, "nan"));
    Mesh m;
    CHECK(loadGltf(path, m, err));
    CHECK(whole(m));
    addPaintLayer(m, "Layer 1");
    compositePaintAll(m);
    CHECK(whole(m));
}

TEST(damaged_project_brush_image) {
    const std::string path = tempPath("sf_damaged_alpha.exr");
    std::string err;
    std::vector<float> pixels(16 * 16, 0.5f);
    pixels[0] = std::numeric_limits<float>::quiet_NaN();
    pixels[1] = std::numeric_limits<float>::infinity();
    CHECK(saveExr(path, 16, 16, 1, pixels, err));
    BrushAlpha alpha;
    CHECK(BrushAlpha::fromFile(path, "alpha", false, alpha, err, 1024));
    CHECK(!alpha.values.empty());
    for (const float v : alpha.values) CHECK(v >= 0.0f && v <= 1.0f);
}

TEST(damaged_project_opens_in_background) {
    const std::string path = tempPath("sf_damaged_thread.ply");
    std::string err;
    Mesh box = makeCube(256); // (large enough for the clean-up to ask for the pool)
    box.positions[0].x = std::numeric_limits<float>::quiet_NaN();
    CHECK(savePlyMesh(path, box, err));
    std::atomic<bool> held{false}, done{false};
    bool opened = false;
    Mesh m;
    std::thread loader([&] {
        while (!held.load()) std::this_thread::yield();
        SplatCloud s;
        PlyContent content;
        std::string why;
        opened = loadPly(path, m, s, content, why);
        done.store(true);
    });
    ThreadPool::shared().run(2, [&](size_t i) {
        if (i != 0) return;
        held.store(true);
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(120);
        while (!done.load() && std::chrono::steady_clock::now() < until) std::this_thread::yield();
    });
    loader.join();
    CHECK(done.load());
    CHECK(opened);
    CHECK(whole(m));
}

TEST(damaged_project_opens_bridge_layers) {
    const float none = std::numeric_limits<float>::quiet_NaN();
    Mesh m = makeCube(2);
    BridgeShape shape;
    shape.name = "one";
    shape.weight = none;
    shape.index = {0};
    shape.offset = {glm::vec3(none)};
    setLayersFromShapes(m, {shape}, glm::dmat3(1.0));
    CHECK(whole(m));
    CHECK(m.layers.size() == 1 && std::isfinite(m.layers[0].weight));
}

TEST(damaged_project_says_so_once) {
    const std::string path = tempPath("sf_damaged_note.sfproj");
    std::string err;
    Document doc = makeDoc(makeCube(2));
    CHECK(saveProject(path, doc, err));
    Document sound;
    CHECK(loadProject(path, sound, err));
    CHECK(sound.notice.find(kRepairedProjectNote) == std::string::npos);
    doc.mesh.positions[0].x = std::numeric_limits<float>::infinity();
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    const size_t at = back.notice.find(kRepairedProjectNote);
    CHECK(at != std::string::npos);
    CHECK(back.notice.find(kRepairedProjectNote, at + 1) == std::string::npos);
    Document again; // what was saved after it is sound
    CHECK(saveProject(path, back, err));
    CHECK(loadProject(path, again, err));
    CHECK(again.notice.find(kRepairedProjectNote) == std::string::npos);
}
