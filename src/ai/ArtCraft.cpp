// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/ArtCraft.h"

#include "ai/Hyper3D.h"
#include "core/Json.h"
#include "core/Utf8Path.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace sf::ai::artcraft {

namespace fs = std::filesystem;

namespace {

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}

int64_t unixSeconds(const fs::file_time_type& t) {
    // (file_clock to system_clock without clock_cast: the difference of "now" on the two clocks)
    const auto sys = std::chrono::time_point_cast<std::chrono::system_clock::duration>(t - fs::file_time_type::clock::now() +
                                                                                        std::chrono::system_clock::now());
    return int64_t(std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count());
}

// One directory's plain model files into OUT (names prefixed by PREFIX). `scanned` counts every entry looked at.
// Sub-folders that are not links go to SUBS when it is given.
void scan(const fs::path& dir, const std::string& prefix, Listing& out, size_t& scanned, std::vector<fs::path>* subs) {
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    if (ec) return;
    for (; it != fs::directory_iterator(); it.increment(ec)) {
        if (ec) return;
        if (++scanned > kMaxScanned) {
            out.truncated = true;
            return;
        }
        std::error_code e;
        const fs::file_status st = it->symlink_status(e); // (the link itself, never what it points at)
        if (e) continue;
        if (fs::is_symlink(st)) {
            ++out.refused;
            continue;
        }
        if (fs::is_directory(st)) {
            if (subs && subs->size() < kMaxSubFolders) subs->push_back(it->path());
            continue;
        }
        if (!fs::is_regular_file(st)) continue;
        const std::string file = pathToUtf8(it->path().filename());
        Kind kind;
        if (!kindOfName(file, kind)) continue;
        const uint64_t bytes = uint64_t(it->file_size(e));
        if (e) continue;
        if (bytes == 0) continue; // (an empty file is nothing to open, not a refusal)
        if (bytes > sizeCap(kind)) {
            ++out.refused;
            continue;
        }
        const fs::file_time_type when = it->last_write_time(e);
        ModelFile f;
        f.path = pathToUtf8(it->path());
        f.name = prefix + file;
        f.kind = kind;
        f.bytes = bytes;
        f.modified = e ? 0 : unixSeconds(when);
        out.files.push_back(std::move(f));
    }
}

bool onlyEmbedded(const Json& doc, std::string& error) {
    for (const char* key : {"buffers", "images"}) {
        if (!doc[key].isArray()) continue;
        for (const Json& item : doc[key].items()) {
            const Json& uri = item["uri"];
            if (uri.isNull()) continue;
            if (!uri.isString() || uri.asString().rfind("data:", 0) != 0) {
                error = "The model refers to another file on this computer: refused";
                return false;
            }
        }
    }
    return true;
}

uint32_t le32(const std::string& b, size_t at) {
    return uint32_t(uint8_t(b[at])) | uint32_t(uint8_t(b[at + 1])) << 8 | uint32_t(uint8_t(b[at + 2])) << 16 |
           uint32_t(uint8_t(b[at + 3])) << 24;
}

// A file name of the private copy: the file's own stem (so the Part carries the name the user saw), reduced to what any
// system accepts.
std::string safeStem(const std::string& stem) {
    std::string s;
    for (char c : stem) {
        if (uint8_t(c) < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' ||
            c == '|')
            c = '_';
        s += c;
    }
    while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back();
    if (s.size() > 80) { // (not in the middle of a UTF-8 character)
        s.resize(80);
        while (!s.empty() && (uint8_t(s.back()) & 0xC0) == 0x80) s.pop_back();
        if (!s.empty() && uint8_t(s.back()) >= 0xC0) s.pop_back();
    }
    std::string up = s.substr(0, s.find('.'));
    for (char& c : up)
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    const bool device = up == "CON" || up == "PRN" || up == "AUX" || up == "NUL" ||
                        ((up.rfind("COM", 0) == 0 || up.rfind("LPT", 0) == 0) && up.size() == 4 && up[3] >= '0' && up[3] <= '9');
    if (s.empty() || device) s = "model_" + s;
    return s;
}

} // namespace

bool kindOfName(const std::string& name, Kind& kind) {
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos) return false;
    const std::string ext = lower(name.substr(dot));
    if (ext == ".glb") kind = Kind::Glb;
    else if (ext == ".gltf") kind = Kind::Gltf;
    else if (ext == ".obj") kind = Kind::Obj;
    else return false;
    return true;
}

const char* kindName(Kind kind) { return kind == Kind::Glb ? "GLB" : kind == Kind::Gltf ? "glTF" : "OBJ"; }

uint64_t sizeCap(Kind kind) { return kind == Kind::Glb ? kMaxGlbBytes : kind == Kind::Gltf ? kMaxGltfBytes : kMaxObjBytes; }

std::string suggestedFolder() {
#if defined(_WIN32)
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    if (!home || !*home) return {};
    return std::string(home) + "/Artcraft/downloads";
}

bool list(const std::string& folder, Listing& out, std::string& error) {
    out = {};
    const fs::path root = pathFromUtf8(folder);
    std::error_code ec;
    if (folder.empty() || !fs::is_directory(root, ec)) {
        error = "That is not a folder";
        return false;
    }
    size_t scanned = 0;
    std::vector<fs::path> subs;
    scan(root, "", out, scanned, &subs);
    for (const fs::path& sub : subs) {
        if (scanned > kMaxScanned) break;
        scan(sub, pathToUtf8(sub.filename()) + "/", out, scanned, nullptr);
    }
    std::stable_sort(out.files.begin(), out.files.end(), [](const ModelFile& a, const ModelFile& b) {
        return a.modified != b.modified ? a.modified > b.modified : a.name < b.name;
    });
    if (out.files.size() > kMaxListed) {
        out.files.resize(kMaxListed);
        out.truncated = true;
    }
    error.clear();
    return true;
}

bool checkModelBytes(Kind kind, const std::string& bytes, std::string& error) {
    error.clear();
    if (bytes.empty() || bytes.size() > sizeCap(kind)) {
        error = "The file is empty or larger than the limit";
        return false;
    }
    if (kind == Kind::Glb) {
        if (!hyper3d::checkGlb(bytes, error)) return (error = "That file is not a valid GLB model", false);
        Json j; // (checkGlb made sure the first chunk is a JSON object)
        std::string err;
        const size_t len = le32(bytes, 12);
        if (!Json::parse(bytes.substr(20, len), j, err)) return (error = "The model's description is not valid", false);
        return onlyEmbedded(j, error);
    }
    if (kind == Kind::Gltf) {
        Json j;
        std::string err;
        if (!Json::parse(bytes, j, err) || !j.isObject() || !j["asset"].isObject())
            return (error = "That is not a glTF model", false);
        return onlyEmbedded(j, error);
    }
    // OBJ: text. A NUL byte early on is a binary file with the wrong name.
    if (bytes.find('\0', 0) < std::min<size_t>(bytes.size(), 65536)) return (error = "That is not a text OBJ model", false);
    return true;
}

Staged stage(const std::string& path) {
    Staged r;
    r.name = fileNameUtf8(path);
    Kind kind;
    if (!kindOfName(r.name, kind)) return (r.error = "Only .glb, .gltf and .obj models can be opened here", r);
    const fs::path file = pathFromUtf8(path);
    std::error_code ec;
    const fs::file_status st = fs::symlink_status(file, ec);
    if (ec || !fs::is_regular_file(st)) return (r.error = "That file is gone, or is not a plain file (links are refused)", r);
    const uint64_t size = uint64_t(fs::file_size(file, ec));
    if (ec || size == 0 || size > sizeCap(kind)) return (r.error = "The file is empty or larger than the limit", r);

    std::string bytes;
    {
        std::ifstream f(file, std::ios::binary);
        if (!f) return (r.error = "Cannot read the file", r);
        bytes.resize(size_t(size));
        f.read(bytes.data(), std::streamsize(bytes.size()));
        if (f.gcount() != std::streamsize(bytes.size())) return (r.error = "The file changed while it was read", r);
    }
    if (!checkModelBytes(kind, bytes, r.error)) return r;

    const std::string dir = hyper3d::makePrivateDir(r.error);
    if (dir.empty()) return r;
    const char* ext = kind == Kind::Glb ? ".glb" : kind == Kind::Gltf ? ".gltf" : ".obj";
    const std::string out = dir + "/" + safeStem(stemUtf8(path)) + ext;
    {
        std::ofstream f(pathFromUtf8(out), std::ios::binary);
        if (!f || !f.write(bytes.data(), std::streamsize(bytes.size()))) {
            f.close();
            fs::remove_all(pathFromUtf8(dir), ec);
            return (r.error = "Cannot write a private copy of the model", r);
        }
    }
    r.ok = true;
    r.path = out;
    r.privateDir = dir;
    return r;
}

void discard(Staged& staged) {
    if (staged.privateDir.empty()) return;
    // (only a folder stage() made: its name starts like makePrivateDir's)
    if (fileNameUtf8(staged.privateDir).rfind("sculptforge-hyper3d-", 0) == 0) {
        std::error_code ec;
        fs::remove_all(pathFromUtf8(staged.privateDir), ec);
    }
    staged = {};
}

} // namespace sf::ai::artcraft
