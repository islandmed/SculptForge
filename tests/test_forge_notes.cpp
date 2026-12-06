// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Forge Notes (core/ReviewPack.h): the offline page a client marks up, and the forge-notes.json it sends back.
// The page must be one self-contained file whose Content Security Policy allows only its own script and style (by
// hash) and no connections; nothing the artist or the scene names can break out of the page's data; the pack
// carries no paths; the notes file is read with hard limits and only ever as data.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/Primitives.h"
#include "core/ReviewPack.h"
#include "core/Sha256.h"
#include "io/GltfIO.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

using namespace sf;
namespace fs = std::filesystem;

namespace {

std::string readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

std::string between(const std::string& s, const std::string& open, const std::string& close, size_t from = 0) {
    const size_t a = s.find(open, from);
    if (a == std::string::npos) return {};
    const size_t b = s.find(close, a + open.size());
    return b == std::string::npos ? std::string() : s.substr(a + open.size(), b - a - open.size());
}

std::string cspSha(const std::string& text) {
    const std::string hex = sha256Hex(text);
    std::string raw;
    for (size_t i = 0; i < 32; ++i) raw += char(std::stoi(hex.substr(i * 2, 2), nullptr, 16));
    static const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < raw.size(); i += 3) {
        const uint32_t v = uint32_t(uint8_t(raw[i])) << 16 | (i + 1 < raw.size() ? uint32_t(uint8_t(raw[i + 1])) << 8 : 0) |
                           (i + 2 < raw.size() ? uint8_t(raw[i + 2]) : 0);
        out += abc[v >> 18];
        out += abc[(v >> 12) & 63];
        out += i + 1 < raw.size() ? abc[(v >> 6) & 63] : '=';
        out += i + 2 < raw.size() ? abc[v & 63] : '=';
    }
    return "'sha256-" + out + "'";
}

// CHECK with a note printed when it fails (which banned word, which file).
#define CHECK_MSG(cond, note)                                                      \
    do {                                                                           \
        const bool ok_ = (cond);                                                   \
        CHECK(ok_);                                                                \
        if (!ok_) std::printf("    (%s)\n", std::string(note).c_str());           \
    } while (0)

fs::path sourceRoot() { return fs::path(SF_TEST_DATA_DIR).parent_path().parent_path(); }

struct Pack {
    fs::path folder;
    Document doc;
    ReviewPackResult result;
    bool ok = false;
    std::string error;
    explicit Pack(const char* name, ReviewPackOptions o = {}) : folder(fs::path(tempPath(name))) {
        fs::remove_all(folder);
        doc.setMesh(makeIcosphere(5), "Bust");
        o.folder = folder.string();
        ok = writeReviewPack(doc, o, result, error);
    }
    ~Pack() { fs::remove_all(folder); }
    std::string page() const { return readFile(folder / "notes.html"); }
};

ReviewFeedback parsed(const std::string& text, bool* ok = nullptr, size_t* skipped = nullptr) {
    ReviewFeedback fb;
    std::string err;
    const bool r = parseReviewFeedback(text, fb, err, skipped);
    if (ok) *ok = r;
    return fb;
}

} // namespace

TEST(forge_notes_pack_files_and_csp) {
    Pack p("sf_forge_notes_files");
    CHECK(p.ok);
    CHECK(fs::is_regular_file(p.folder / "notes.html"));
    CHECK(fs::is_regular_file(p.folder / "model_preview.glb"));
    CHECK(fs::is_regular_file(p.folder / "scene.txt"));
    CHECK(!fs::exists(p.folder / "model_full.glb")); // off unless asked: it ships the full-resolution mesh
    const std::string page = p.page();
    CHECK(p.result.pageBytes == page.size());
    // The policy: nothing but the page's own script and style, by hash; no connections, forms or base URL.
    const std::string csp = reviewPageCsp();
    CHECK(page.find(csp) != std::string::npos);
    CHECK(csp.find("default-src 'none'") != std::string::npos);
    CHECK(csp.find("connect-src 'none'") != std::string::npos);
    CHECK(csp.find("base-uri 'none'") != std::string::npos);
    CHECK(csp.find("form-action 'none'") != std::string::npos);
    CHECK(csp.find("unsafe") == std::string::npos);
    // The hashes are of exactly what the page carries (a browser refuses the script otherwise).
    const size_t dataAt = page.find("<script type=\"application/json\"");
    CHECK(dataAt != std::string::npos);
    const std::string script = between(page, "<script>", "</script>", dataAt);
    const std::string style = between(page, "<style>", "</style>");
    CHECK(!script.empty() && !style.empty());
    CHECK(csp.find(cspSha(script)) != std::string::npos);
    CHECK(csp.find(cspSha(style)) != std::string::npos);
    // One self-contained file: no external script, style, image or link.
    CHECK(page.find("src=\"http") == std::string::npos && page.find("href=\"http") == std::string::npos);
    CHECK(page.find("<link") == std::string::npos);
}

TEST(forge_notes_viewer_has_no_dynamic_code_or_network) {
    const std::string js = readFile(sourceRoot() / "assets/review/viewer.js");
    CHECK(!js.empty());
    for (const char* banned : {"eval", "Function(", "innerHTML", "outerHTML", "insertAdjacentHTML", "document.write", "fetch(",
                               "XMLHttpRequest", "WebSocket", "EventSource", "sendBeacon", "import(", "importScripts",
                               "setAttribute('style'", "setAttribute(\"style\"", "</script", "<!--"})
        CHECK_MSG(js.find(banned) == std::string::npos, banned);
    // setTimeout only ever with a function (a string would be evaluated).
    for (size_t at = js.find("setTimeout("); at != std::string::npos; at = js.find("setTimeout(", at + 1))
        CHECK(js.compare(at + 11, 8, "function") == 0);
}

TEST(forge_notes_text_cannot_break_out_of_the_page) {
    ReviewPackOptions o;
    o.title = "</title><script>alert(1)</script>";
    o.notes = "</script><img src=x onerror=alert(2)> & \xE2\x80\xA8 \xE2\x80\xA9 <!--";
    o.artist = "A&B <b>";
    Pack p("sf_forge_notes_escape", o);
    CHECK(p.ok);
    const std::string page = p.page();
    CHECK(page.find("<script>alert") == std::string::npos);
    CHECK(page.find("<img src=x") == std::string::npos);
    CHECK(page.find("&lt;/title&gt;&lt;script&gt;alert(1)&lt;/script&gt; - Forge Notes") != std::string::npos);
    const std::string data = between(page, "<script type=\"application/json\" id=\"sf-data\">", "</script>");
    CHECK(!data.empty());
    for (const char* raw : {"<", ">", "&", "\xE2\x80\xA8", "\xE2\x80\xA9"}) CHECK(data.find(raw) == std::string::npos);
    CHECK(data.find("\\u003c/script\\u003e\\u003cimg") != std::string::npos);
    // Exactly two scripts: the data and the viewer.
    size_t scripts = 0;
    for (size_t at = page.find("<script"); at != std::string::npos; at = page.find("<script", at + 1)) ++scripts;
    CHECK(scripts == 2);
}

TEST(forge_notes_pack_carries_no_paths) {
    ReviewPackOptions o;
    o.fullModel = true;
    Pack p("sf_forge_notes_private", o);
    CHECK(p.ok);
    std::vector<std::string> secrets = {p.folder.string(), fs::temp_directory_path().string()};
    if (const char* home = std::getenv("HOME"); home && std::string(home).size() > 1) secrets.push_back(home);
    if (const char* user = std::getenv("USER"); user && std::string(user).size() > 2) secrets.push_back(std::string("/") + user);
    for (const auto& entry : fs::recursive_directory_iterator(p.folder)) {
        if (!entry.is_regular_file()) continue;
        const std::string bytes = readFile(entry.path());
        for (const auto& s : secrets) CHECK_MSG(bytes.find(s) == std::string::npos, entry.path().filename().string() + " has " + s);
    }
}

TEST(forge_notes_preview_glb_matches_the_page) {
    ReviewPackOptions o;
    o.previewTriangles = 4000;
    Pack p("sf_forge_notes_glb", o);
    CHECK(p.ok);
    CHECK(p.result.previewTriangles <= 4000 && p.result.previewTriangles > 1000);
    std::vector<MeshObject> objs;
    std::string err;
    CHECK(loadGltf((p.folder / "model_preview.glb").string(), objs, err));
    CHECK(objs.size() == 1);
    if (!objs.empty()) CHECK(objs[0].mesh.triangleCount() == p.result.previewTriangles);
    // The command does the same, with the size in its message.
    CommandRegistry reg;
    const CommandResult r = reg.execute(p.doc, "export_forge_notes", {{"folder", p.folder.string()}, {"preview_triangles", 2000.0}});
    CHECK(r.ok);
    CHECK(r.message.find("KB") != std::string::npos);
}

TEST(forge_notes_feedback_round_trip) {
    ReviewFeedback fb;
    fb.pack = "abc";
    fb.reviewer = "Sam";
    ReviewPin pin;
    pin.id = "p1";
    pin.part = "Head";
    pin.position = {0.1f, 0.2f, 0.3f};
    pin.normal = {0, 0, 1};
    pin.resolved = true;
    pin.thread.push_back({"Sam", "2026-12-06T10:00:00Z", "Heavier brow"});
    pin.thread.push_back({"Ana", "2026-12-06T11:00:00Z", "Done in v2"});
    fb.pins.push_back(pin);
    ReviewMark arrow;
    arrow.id = "m1";
    arrow.kind = ReviewMark::Kind::Arrow;
    arrow.color = 0x3aa0ff;
    arrow.points = {{0, 0, 0}, {1, 1, 1}};
    fb.marks.push_back(arrow);
    ReviewMark circle;
    circle.id = "m2";
    circle.kind = ReviewMark::Kind::Circle;
    circle.points = {{0, 1, 0}};
    circle.radius = 0.25f;
    fb.marks.push_back(circle);
    ReviewView view;
    view.id = "v1";
    view.name = "Profile";
    view.target = {0, 0.5f, 0};
    view.yaw = 1.0f;
    view.pitch = 0.2f;
    view.distance = 3.0f;
    view.marks = {"m1"};
    fb.views.push_back(view);
    bool ok = false;
    const ReviewFeedback back = parsed(reviewFeedbackJson(fb), &ok);
    CHECK(ok);
    CHECK(back.pack == "abc" && back.reviewer == "Sam");
    CHECK(back.pins.size() == 1 && back.pins[0].thread.size() == 2 && back.pins[0].resolved);
    CHECK(back.pins[0].thread[1].text == "Done in v2");
    CHECK(back.marks.size() == 2 && back.marks[0].kind == ReviewMark::Kind::Arrow && back.marks[0].color == 0x3aa0ff);
    CHECK(back.marks[1].kind == ReviewMark::Kind::Circle && std::abs(back.marks[1].radius - 0.25f) < 1e-6f);
    CHECK(back.views.size() == 1 && back.views[0].name == "Profile" && back.views[0].marks.size() == 1);
    CHECK(std::abs(back.views[0].fovY - view.fovY) < 1e-4f);
}

TEST(forge_notes_feedback_refuses_and_skips) {
    bool ok = true;
    parsed("{\"format\":\"something-else\",\"version\":1}", &ok);
    CHECK(!ok);
    parsed("{\"format\":\"sculptforge-forge-notes\",\"version\":2}", &ok);
    CHECK(!ok);
    parsed("not json", &ok);
    CHECK(!ok);
    // Too many pins: refused, not truncated.
    std::string many = "{\"format\":\"sculptforge-forge-notes\",\"version\":1,\"pins\":[";
    for (size_t i = 0; i <= kReviewMaxPins; ++i) many += std::string(i ? "," : "") + "{\"position\":[0,0,0]}";
    many += "]}";
    parsed(many, &ok);
    CHECK(!ok);
    // Deep nesting: refused by the JSON reader.
    std::string deep = "{\"format\":\"sculptforge-forge-notes\",\"version\":1,\"x\":" + std::string(5000, '[') + std::string(5000, ']') + "}";
    parsed(deep, &ok);
    CHECK(!ok);
    // Bad items are skipped and counted; bad colours become the default; views are made safe for the camera.
    size_t skipped = 0;
    const ReviewFeedback fb = parsed(
        "{\"format\":\"sculptforge-forge-notes\",\"version\":1,"
        "\"pins\":[{\"position\":[1e30,0,0]},{\"position\":[0,0]},{\"position\":[0,0,0],\"normal\":[0,0,0]}],"
        "\"marks\":[{\"kind\":\"stroke\",\"points\":[0,0,0,1,1,1],\"color\":\"red\"},{\"kind\":\"laser\",\"points\":[0,0,0]},"
        "{\"kind\":\"circle\",\"points\":[0,0,0],\"radius\":0},{\"kind\":\"text\",\"points\":[0,0,0]},"
        "{\"kind\":\"arrow\",\"points\":[0,0,0]},{\"kind\":\"stroke\",\"points\":[0,0,0,1,1]}],"
        "\"views\":[{\"target\":[0,0,0],\"distance\":0},{\"target\":[0,0,0],\"distance\":1e9},"
        "{\"target\":[0,0,0],\"distance\":2,\"fov\":500,\"pitch\":9}]}",
        &ok, &skipped);
    CHECK(ok);
    CHECK(fb.pins.size() == 1 && glm::length(fb.pins[0].normal) > 0.99f);
    CHECK(fb.marks.size() == 1 && fb.marks[0].color == 0xff4040);
    CHECK(fb.views.size() == 1);
    if (!fb.views.empty()) {
        CHECK(fb.views[0].fovY <= 179.0f * 3.1416f / 180.0f && fb.views[0].fovY > 3.0f);
        CHECK(std::abs(fb.views[0].pitch) < 1.56f);
    }
    CHECK(skipped == 2 + 5 + 2);
}

TEST(forge_notes_feedback_text_limits) {
    // One comment past the per-text cap is cut, not refused.
    const std::string longText(kReviewTextMax + 500, 'x');
    const ReviewFeedback fb = parsed("{\"format\":\"sculptforge-forge-notes\",\"version\":1,\"pins\":[{\"position\":[0,0,0],"
                                     "\"thread\":[{\"text\":\"" + longText + "\"}]}]}");
    CHECK(fb.pins.size() == 1 && fb.pins[0].thread.size() == 1 && fb.pins[0].thread[0].text.size() == kReviewTextMax);
    // But all text together has a budget (about 8 MB): a file of many long comments is refused.
    std::string big = "{\"format\":\"sculptforge-forge-notes\",\"version\":1,\"pins\":[";
    for (int i = 0; i < 12; ++i) {
        big += std::string(i ? "," : "") + "{\"position\":[0,0,0],\"thread\":[";
        for (int c = 0; c < 200; ++c) big += std::string(c ? "," : "") + "{\"text\":\"" + std::string(kReviewTextMax, 'y') + "\"}";
        big += "]}";
    }
    big += "]}";
    bool ok = true;
    parsed(big, &ok);
    CHECK(!ok);
    // Labels: control characters and broken UTF-8 dropped, length capped by characters.
    CHECK(reviewLabel("Sam\x1b[31m\n\tLee", 40) == "Sam[31mLee");
    CHECK(reviewLabel("\xC3\xA9t\xC3\xA9", 2) == "\xC3\xA9t");
    CHECK(reviewLabel("a\xC2\x85" "b\xFF" "c", 40) == "abc");
    CHECK(reviewLabel(std::string(100, 'n'), 40).size() == 40);
}
