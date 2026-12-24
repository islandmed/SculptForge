// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > ArtCraft (ai/ArtCraft.h): the folder listing never follows a link and keeps to its caps; a picked file is
// checked (well-formed GLB, no external file references, a text OBJ) and imported from a private copy; hostile GLBs
// (truncated, a huge accessor, an external URI, NaN positions) are refused or imported without harm.
#include "TestHarness.h"

#include "ai/ArtCraft.h"
#include "core/Commands.h"
#include "core/Utf8Path.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>

using namespace sf;
namespace ac = sf::ai::artcraft;
namespace fs = std::filesystem;

namespace {

void put32(std::string& s, uint32_t v) {
    for (int i = 0; i < 4; ++i) s += char((v >> (8 * i)) & 0xFF);
}

std::string pad4(std::string s, char c) {
    while (s.size() % 4) s += c;
    return s;
}

// A GLB with one triangle (three positions in the BIN chunk) and the given JSON (the default one when empty).
std::string triangleGlb(std::string json = {}, float firstX = 0.0f) {
    if (json.empty())
        json = R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
               R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],)"
               R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
    json = pad4(json, ' ');
    std::string bin;
    const float v[9] = {firstX, 0, 0, 1, 0, 0, 0, 1, 0};
    bin.append(reinterpret_cast<const char*>(v), sizeof v);
    std::string out = "glTF";
    put32(out, 2);
    put32(out, uint32_t(12 + 8 + json.size() + 8 + bin.size()));
    put32(out, uint32_t(json.size()));
    put32(out, 0x4E4F534Au);
    out += json;
    put32(out, uint32_t(bin.size()));
    put32(out, 0x004E4942u);
    out += bin;
    return out;
}

void writeFile(const fs::path& p, const std::string& bytes) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    f.write(bytes.data(), std::streamsize(bytes.size()));
}

fs::path freshFolder(const std::u8string& name) {
    const fs::path root = fs::temp_directory_path() / fs::path(name);
    fs::remove_all(root);
    fs::create_directories(root);
    return root;
}

void age(const fs::path& p, int secondsAgo) {
    fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::seconds(secondsAgo));
}

bool opens(const std::string& path, size_t* triangles = nullptr) {
    Document doc;
    CommandRegistry commands;
    const CommandResult r = commands.execute(doc, "open", {{"path", path}});
    if (triangles) *triangles = doc.mesh.triangleCount();
    return r.ok;
}

} // namespace

TEST(artcraft_kinds_and_caps) {
    ac::Kind k;
    CHECK(ac::kindOfName("a.GLB", k) && k == ac::Kind::Glb);
    CHECK(ac::kindOfName("a.gltf", k) && k == ac::Kind::Gltf);
    CHECK(ac::kindOfName("a.Obj", k) && k == ac::Kind::Obj);
    CHECK(!ac::kindOfName("a.fbx", k) && !ac::kindOfName("glb", k) && !ac::kindOfName("a.glb.txt", k));
    CHECK(ac::sizeCap(ac::Kind::Glb) == (uint64_t(200) << 20));
    CHECK(!ac::suggestedFolder().empty() == (std::getenv("HOME") != nullptr || std::getenv("USERPROFILE") != nullptr));
}

TEST(artcraft_listing_is_newest_first_and_never_follows_links) {
    // A non-ASCII folder name (Windows paths, UTF-8 everywhere).
    const fs::path root = freshFolder(u8"sf_artcraft_list_モデル_é");
    writeFile(root / "old.glb", triangleGlb());
    writeFile(root / "new.GLB", triangleGlb());
    writeFile(root / "mesh.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    writeFile(root / "notes.txt", "x");
    writeFile(root / "empty.glb", "");
    writeFile(root / "sub" / "inner.glb", triangleGlb());
    writeFile(root / "sub" / "deeper" / "too_deep.glb", triangleGlb());
    age(root / "old.glb", 300);
    age(root / "mesh.obj", 100);
    age(root / "sub" / "inner.glb", 200);
    age(root / "new.GLB", 10);
    // A link to a file outside the folder, and one to a folder: neither is followed or listed.
    const fs::path outside = freshFolder(u8"sf_artcraft_outside");
    writeFile(outside / "secret.glb", triangleGlb());
    std::error_code ec;
    fs::create_symlink(outside / "secret.glb", root / "link.glb", ec);
    const bool linked = !ec;
    fs::create_directory_symlink(outside, root / "linkdir", ec);

    ac::Listing l;
    std::string err;
    CHECK(ac::list(pathToUtf8(root), l, err));
    std::vector<std::string> names;
    for (const auto& f : l.files) names.push_back(f.name);
    CHECK(names == std::vector<std::string>({"new.GLB", "mesh.obj", "sub/inner.glb", "old.glb"}));
    if (linked) CHECK(l.refused >= 1);
    CHECK(!l.truncated);
    CHECK(!ac::list(pathToUtf8(root / "nope"), l, err) && !err.empty());
    CHECK(!ac::list("", l, err));
    fs::remove_all(root);
    fs::remove_all(outside);
}

TEST(artcraft_listing_caps_the_count) {
    const fs::path root = freshFolder(u8"sf_artcraft_many");
    for (size_t i = 0; i < ac::kMaxListed + 20; ++i) writeFile(root / ("m" + std::to_string(i) + ".obj"), "v 0 0 0\n");
    ac::Listing l;
    std::string err;
    CHECK(ac::list(pathToUtf8(root), l, err));
    CHECK(l.files.size() == ac::kMaxListed && l.truncated);
    fs::remove_all(root);
}

TEST(artcraft_stage_imports_from_a_private_copy) {
    const fs::path root = freshFolder(u8"sf_artcraft_stage_é");
    writeFile(root / "robot head.glb", triangleGlb());
    ac::Staged s = ac::stage(pathToUtf8(root / "robot head.glb"));
    CHECK(s.ok && s.error.empty());
    CHECK(s.path != pathToUtf8(root / "robot head.glb"));
    CHECK(fileNameUtf8(s.path) == "robot head.glb"); // the Part keeps the name the user saw
    size_t tris = 0;
    CHECK(opens(s.path, &tris) && tris == 1);
    // The original changing after the check does not matter: the copy is what is read.
    writeFile(root / "robot head.glb", "garbage");
    CHECK(opens(s.path, &tris) && tris == 1);
    const std::string dir = s.privateDir;
    CHECK(fs::exists(pathFromUtf8(dir)));
    ac::discard(s);
    CHECK(!fs::exists(pathFromUtf8(dir)) && s.privateDir.empty());
    // discard() deletes only a folder stage() made.
    ac::Staged fake;
    fake.privateDir = pathToUtf8(root);
    ac::discard(fake);
    CHECK(fs::exists(root));
    fs::remove_all(root);
}

TEST(artcraft_stage_refuses_hostile_files) {
    const fs::path root = freshFolder(u8"sf_artcraft_hostile");
    auto refuses = [&](const std::string& name, const std::string& bytes, const char* why) {
        writeFile(root / name, bytes);
        const ac::Staged s = ac::stage(pathToUtf8(root / name));
        if (s.ok) std::fprintf(stderr, "artcraft test: accepted %s (%s)\n", name.c_str(), why);
        CHECK(!s.ok && !s.error.empty() && s.privateDir.empty());
    };
    const std::string good = triangleGlb();
    refuses("truncated.glb", good.substr(0, good.size() - 7), "truncated");
    refuses("short.glb", "glTF", "header only");
    refuses("text.glb", "this is not a model at all, just text", "not a GLB");
    refuses("zero.glb", std::string(64, '\0'), "zeros");
    std::string badLength = good;
    badLength[8] = char(badLength[8] + 4); // (the length field disagrees with the file)
    refuses("length.glb", badLength, "length mismatch");
    refuses("exturi.glb", triangleGlb(R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":36,"uri":"../../etc/passwd"}],)"
                                      R"("bufferViews":[{"buffer":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],)"
                                      R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}]})"),
            "external buffer");
    refuses("extimg.glb", triangleGlb(R"({"asset":{"version":"2.0"},"images":[{"uri":"C:/Windows/win.ini"}],"scenes":[{"nodes":[]}]})"),
            "external image");
    refuses("ext.gltf", R"({"asset":{"version":"2.0"},"buffers":[{"uri":"other.bin","byteLength":4}]})", "external gltf buffer");
    refuses("notjson.gltf", "<html>", "not json");
    refuses("binary.obj", std::string("v 0 0 0\n\0\0\0\0\xff\xfe", 14), "binary obj");
    refuses("note.txt", "v 0 0 0", "wrong extension");
    CHECK(!ac::stage(pathToUtf8(root / "missing.glb")).ok);
    CHECK(!ac::stage(pathToUtf8(root)).ok); // a folder
    // A data: URI is embedded, not external.
    std::string err;
    CHECK(ac::checkModelBytes(ac::Kind::Gltf,
                              R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":3,"uri":"data:application/octet-stream;base64,AAAA"}]})", err));
    // A link is refused even when its target is a good model.
    const fs::path outside = freshFolder(u8"sf_artcraft_target");
    writeFile(outside / "ok.glb", good);
    std::error_code ec;
    fs::create_symlink(outside / "ok.glb", root / "link.glb", ec);
    if (!ec) CHECK(!ac::stage(pathToUtf8(root / "link.glb")).ok);
    fs::remove_all(root);
    fs::remove_all(outside);
}

TEST(artcraft_hostile_accessors_cannot_hurt_the_importer) {
    const fs::path root = freshFolder(u8"sf_artcraft_accessors");
    // A huge accessor count over a tiny buffer: the file passes the structural checks, the importer refuses it.
    const std::string huge = triangleGlb(
        R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":4000000000,"type":"VEC3"}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})");
    writeFile(root / "huge.glb", huge);
    ac::Staged s = ac::stage(pathToUtf8(root / "huge.glb"));
    CHECK(s.ok);
    CHECK(!opens(s.path));
    ac::discard(s);
    // NaN, infinite and absurd positions: the importer refuses the file (nothing non-finite reaches a Part).
    for (float bad : {std::nanf(""), std::numeric_limits<float>::infinity(), 3.0e30f}) {
        writeFile(root / "bad.glb", triangleGlb({}, bad));
        s = ac::stage(pathToUtf8(root / "bad.glb"));
        CHECK(s.ok);
        CHECK(!opens(s.path));
        ac::discard(s);
    }
    writeFile(root / "fine.glb", triangleGlb({}, 12.5f));
    s = ac::stage(pathToUtf8(root / "fine.glb"));
    CHECK(s.ok && opens(s.path));
    ac::discard(s);
    fs::remove_all(root);
}
