// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// app/PickedFile: what a file picked in Android's own file list is opened as. The list's "Recent" and "Downloads" hand over an
// address with no name in it, and every such file was taken for a project ("16.sfproj"): a GLB didn't open (12-31).
#include "TestHarness.h"

#include "app/PickedFile.h"
#include "io/BridgeProtocol.h"
#include "io/Zip.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace sf;
using dialogs::pickedFile;

namespace {

const std::string kModels = "sfproj;sfdetail;obj;fbx;glb;gltf;ply;stl;" SF_BRIDGE_MESH_EXTS ";splat;usda;usd;usdz;*";
const std::string kImages = "png;jpg;jpeg;bmp;tga;psd;gif;*";

using Bytes = std::vector<uint8_t>;
Bytes bytes(const std::string& s) { return Bytes(s.begin(), s.end()); }

Bytes zipOf(const std::string& first, const std::string& content) {
    const auto path = std::filesystem::temp_directory_path() / ("sf_picked_" + std::to_string(std::hash<std::string>{}(first + content)) + ".zip");
    std::string error;
    CHECK(writeStoredZip(path.string(), {ZipEntry{first, bytes(content)}, ZipEntry{"parts/0/positions.bin", Bytes(64, 1)}}, 64, error));
    std::ifstream f(path, std::ios::binary);
    Bytes b{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    f.close();
    std::filesystem::remove(path);
    return b;
}

Bytes binaryStl(uint8_t triangles, const std::string& header) {
    Bytes b(84 + size_t(triangles) * 50, 0);
    std::memcpy(b.data(), header.data(), std::min<size_t>(header.size(), 80));
    b[80] = triangles;
    return b;
}

struct Sample {
    std::string ext;
    Bytes data;
};

std::vector<Sample> samples() {
    return {
        {"sfproj", zipOf("manifest.json", "{\n  \"format\": \"SculptForge project\",\n  \"version\": 3\n}")},
        {"usdz", zipOf("model.usda", "#usda 1.0\n")},
        {"sfdetail", bytes("SFDETAIL\1\0\0\0")},
        {"glb", bytes(std::string("glTF\2\0\0\0\x40\0\0\0", 12))},
        {"gltf", bytes("{\n  \"asset\": {\"version\": \"2.0\"},\n  \"scenes\": []\n}")},
        {"fbx", bytes(std::string("Kaydara FBX Binary  \0\x1a\0", 23))},
        {"ply", bytes("ply\nformat ascii 1.0\nelement vertex 3\n")},
        {"stl", binaryStl(2, "made elsewhere")},
        {"stl", binaryStl(1, "solid but binary")},
        {"stl", bytes("solid cube\n facet normal 0 0 1\n  outer loop\n   vertex 0 0 0\n")},
        {"obj", bytes("# made elsewhere\r\nmtllib a.mtl\r\no Cube\r\nv 1.0 -2 3e-1\r\nv 0 1 0\r\nf 1 2 3\r\n")},
        {"obj", bytes("bevel off\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 \\\n  3\n")},
        {std::string(bridgefile::kExtLower).substr(1), bytes(bridgefile::kHeader)},
        {"usda", bytes("#usda 1.0\n(\n)\n")},
        {"usd", bytes("PXR-USDC\0\0")},
    };
}

} // namespace

TEST(picked_file_without_a_name_is_known_by_its_bytes) {
    for (const Sample& s : samples()) {
        const auto p = pickedFile("16", s.data, s.data.size(), kModels);
        CHECK(!p.refusal);
        CHECK(p.name == "16." + s.ext);
        const auto q = pickedFile("", s.data, s.data.size(), kModels); // (no name at all)
        CHECK(!q.refusal);
        CHECK(q.name == "picked." + s.ext);
    }
}

TEST(picked_file_keeps_its_right_name) {
    for (const Sample& s : samples()) {
        const std::string name = "My lion v2." + s.ext;
        const auto p = pickedFile(name, s.data, s.data.size(), kModels);
        CHECK(!p.refusal && p.name == name);
    }
    const Bytes glb = bytes(std::string("glTF\2\0\0\0", 8));
    CHECK(pickedFile("LION.GLB", glb, 8, kModels).name == "LION.GLB");
    CHECK(pickedFile("lion.v2", glb, 8, kModels).name == "lion.v2.glb"); // (a dot in the name is no ending)
    CHECK(pickedFile("\xe7\x8d\x85\xe5\xad\x90.glb", glb, 8, kModels).name == "\xe7\x8d\x85\xe5\xad\x90.glb");
    // A named file whose first bytes say nothing goes to its own loader, which says what is wrong with it.
    CHECK(pickedFile("cloud.splat", Bytes(64, 7), 64, kModels).name == "cloud.splat");
    CHECK(pickedFile("odd.obj", bytes("hello"), 5, kModels).name == "odd.obj");
}

TEST(picked_file_with_a_wrong_ending_opens_as_what_it_is) {
    const Bytes glb = bytes(std::string("glTF\2\0\0\0", 8));
    CHECK(pickedFile("lion.sfproj", glb, 8, kModels).name == "lion.glb");
    CHECK(pickedFile("lion.obj", glb, 8, kModels).name == "lion.glb");
    CHECK(pickedFile("lion.gltf", glb, 8, kModels).name == "lion.gltf"); // (one loader reads both)
    const Bytes ply = bytes("ply\nformat ascii 1.0\n");
    CHECK(pickedFile("scan.stl", ply, ply.size(), kModels).name == "scan.ply");
    const Bytes project = zipOf("manifest.json", "{\"format\": \"SculptForge project\"}");
    CHECK(pickedFile("bust.usdz", project, project.size(), kModels).name == "bust.sfproj");
}

TEST(picked_file_empty_or_unknown_is_refused_in_plain_words) {
    for (const char* name : {"16", "", "lion.glb", "bust.sfproj"}) {
        const auto p = pickedFile(name, {}, 0, kModels);
        CHECK(p.refusal == dialogs::kPickedEmpty && p.name.empty());
    }
    const auto unknown = [](const std::string& name, const Bytes& b) {
        const auto p = pickedFile(name, b, b.size(), kModels);
        return p.refusal == dialogs::kPickedUnknown && p.name.empty();
    };
    CHECK(unknown("16", Bytes(320, 0)));                           // (a splat has no first bytes of its own: needs its name)
    CHECK(unknown("16", bytes("%PDF-1.7\n")));
    CHECK(unknown("notes.txt", bytes("vase, lion\nv for victory\n")));
    CHECK(unknown("photo.png", bytes("\x89PNG\r\n\x1a\n")));
    CHECK(unknown("16", zipOf("word/document.xml", "<a/>")));       // any other ZIP is no project
    CHECK(unknown("16", zipOf("manifest.json", "{\"name\": \"some web app\"}")));
    CHECK(unknown("16", bytes("{\"name\": \"json\"}")));
    CHECK(unknown("16", bytes("PK\3\4")));                          // cut off
    CHECK(unknown("16", binaryStl(0, "no triangles")));
}

TEST(picked_file_other_dialogs) {
    const Bytes png = bytes("\x89PNG\r\n\x1a\n");
    CHECK(pickedFile("16", png, 8, kImages).name == "16.png");
    CHECK(pickedFile("16", bytes("\xff\xd8\xff\xe0"), 4, kImages).name == "16.jpg");
    CHECK(pickedFile("photo.jpeg", png, 8, kImages).name == "photo.jpeg"); // (images are read by their bytes)
    CHECK(pickedFile("photo.webp", bytes("RIFF"), 4, kImages).name == "photo.webp"); // as before: its loader answers
    CHECK(pickedFile("16", bytes("{}"), 2, "json").name == "16.json");      // a dialog for one kind only
    CHECK(pickedFile("16", bytes("??"), 2, "sfproj;*").refusal == dialogs::kPickedUnknown); // never a project by default
    CHECK(pickedFile("tool", bytes("??"), 2, "").name == "tool");           // no filter: any file
}

TEST(picked_file_name_from_another_app_stays_in_our_folder) {
    const Bytes glb = bytes(std::string("glTF\2\0\0\0", 8));
    const auto named = [&](const std::string& n) { return pickedFile(n, glb, 8, kModels).name; };
    CHECK(named("../../autosave.sfproj") == "autosave.glb");
    CHECK(named("..") == "picked.glb");
    CHECK(named("a/b/") == "picked.glb");
    CHECK(named(".hidden.glb") == "hidden.glb");
    CHECK(named("a\\b:c\n.glb") == "a_b_c_.glb");
    CHECK(named(std::string("a\0b.glb", 7)) == "a_b.glb");
    CHECK(named(".glb") == "glb.glb");
    std::string longName;
    for (int i = 0; i < 200; ++i) longName += "\xe7\x8d\x85";
    const std::string cut = named(longName + ".glb");
    CHECK(named("a." + std::string(400, 'b')).size() <= 120); // (an endless ending is none)
    CHECK(cut.size() <= 124 && cut.ends_with("\xe7\x8d\x85.glb")); // whole characters, the ending kept
}

namespace {

namespace fs = std::filesystem;

struct Folder { // the app's own folder of picked files, empty
    fs::path dir = fs::temp_directory_path() / "sf_keep_picked";
    Folder() {
        fs::remove_all(dir);
        fs::create_directories(dir);
    }
    ~Folder() { fs::remove_all(dir); }
    static void write(const fs::path& p, const std::string& text) { std::ofstream(p, std::ios::binary) << text; }
    static std::string read(const fs::path& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    }
    dialogs::KeptFile pick(const std::string& content, const std::string& name, const std::vector<std::string>& taken = {}) {
        write(dir / "incoming.part", content);
        auto kept = dialogs::keepPicked(dir / "incoming.part", dir, name, taken);
        CHECK(!fs::exists(dir / "incoming.part"));
        return kept;
    }
    size_t files() const { return size_t(std::distance(fs::directory_iterator(dir), fs::directory_iterator{})); }
};

} // namespace

TEST(picked_keep_choice) {
    using dialogs::Keep;
    for (const bool work : {false, true})
        for (const bool now : {false, true}) CHECK(dialogs::keepChoice(true, work, now) == Keep::Same);
    CHECK(dialogs::keepChoice(false, true, false) == Keep::Number);  // a project may hold work
    CHECK(dialogs::keepChoice(false, true, true) == Keep::Number);
    CHECK(dialogs::keepChoice(false, false, true) == Keep::Number);  // two of one pick: both are wanted
    CHECK(dialogs::keepChoice(false, false, false) == Keep::Replace); // a model is never saved to: no pile of copies
    CHECK(dialogs::saveWritesBack("bust.sfproj") && dialogs::saveWritesBack("BUST.SFPROJ") && dialogs::saveWritesBack("a.sfdetail"));
    CHECK(!dialogs::saveWritesBack("bust.obj") && !dialogs::saveWritesBack("sfproj") && !dialogs::saveWritesBack("bust.sfproj.glb"));
}

TEST(picked_project_again_never_replaces_the_saved_work) {
    Folder f;
    const std::string original(200000, 'o');
    std::string saved = original;
    saved.back() = 's'; // (as long as the original, different only at its end)

    const auto first = f.pick(original, "bust.sfproj");
    CHECK(fs::path(first.path).filename() == "bust.sfproj" && !first.note);
    const auto same = f.pick(original, "bust.sfproj"); // nothing saved since: the same copy, nothing to say
    CHECK(same.path == first.path && !same.note && f.files() == 1);

    f.write(first.path, saved); // the person changed it and pressed Save...
    const auto again = f.pick(original, "bust.sfproj"); // ...and picks the original again
    CHECK(fs::path(again.path).filename() == "2 bust.sfproj" && f.read(again.path) == original);
    CHECK(again.note == dialogs::kPickedKeptSaved);
    CHECK(f.read(first.path) == saved);

    const auto once = f.pick(original, "bust.sfproj"); // and once more: the untouched copy is used, no third one
    CHECK(once.path == again.path && once.note == dialogs::kPickedKeptSaved && f.files() == 2);
    CHECK(f.read(first.path) == saved);

    std::string savedToo = original;
    savedToo.front() = 't';
    f.write(again.path, savedToo); // "2 bust" got work of its own: neither is touched
    const auto third = f.pick(original, "bust.sfproj");
    CHECK(fs::path(third.path).filename() == "3 bust.sfproj" && third.note);
    CHECK(f.read(first.path) == saved && f.read(again.path) == savedToo);
}

TEST(picked_two_projects_of_one_name) {
    Folder f;
    const auto a = f.pick("project A", "bust.sfproj");
    const auto b = f.pick("project B", "bust.sfproj"); // from another folder, or changed outside the app
    CHECK(a.path != b.path && b.note);
    CHECK(f.read(a.path) == "project A" && f.read(b.path) == "project B");
}

TEST(picked_two_at_once) {
    Folder f;
    std::vector<std::string> taken{f.pick("A", "ref.png").path};
    const auto b = f.pick("B", "ref.png", taken);
    CHECK(fs::path(b.path).filename() == "2 ref.png" && !b.note && f.read(taken[0]) == "A" && f.read(b.path) == "B");
    CHECK(f.pick("A", "ref.png", taken).path == taken[0]); // the same picture twice
}

TEST(picked_model_again_takes_the_place_of_its_old_copy) {
    Folder f;
    const auto a = f.pick("old", "lion.glb");
    const auto b = f.pick("new", "lion.glb");
    CHECK(a.path == b.path && !b.note && f.read(b.path) == "new" && f.files() == 1);
    const auto c = f.pick("x", "\xe7\x8d\x85.obj"); // (a name in any script)
    CHECK(!c.path.empty() && f.files() == 2);
    CHECK(dialogs::keepPicked(f.dir / "nothing", f.dir, "gone.obj").path.empty());
}
