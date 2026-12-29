// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/DazBridge.h"

#include "core/BrushLibrary.h"
#include "core/Multires.h"
#include "io/ObjIO.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

// integrations/daz and integrations/poser, embedded by CMakeLists.txt.
namespace sf::assets {
#define SF_SCRIPT(sym)                                                                                                 \
    extern const unsigned char sym[];                                                                                  \
    extern const unsigned long long sym##_size;
SF_SCRIPT(dazSendScript)
SF_SCRIPT(dazGetScript)
SF_SCRIPT(dazSendIcon)
SF_SCRIPT(dazGetIcon)
SF_SCRIPT(dazSendTip)
SF_SCRIPT(dazGetTip)
SF_SCRIPT(poserSendScript)
SF_SCRIPT(poserGetScript)
#undef SF_SCRIPT
} // namespace sf::assets

namespace sf {

namespace {

namespace fs = std::filesystem;

fs::path utf8Path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string pathUtf8(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}

// Written beside the target and renamed: a reader never sees half a file, and a link in the way is replaced, not
// written through.
bool writeWhole(const fs::path& path, const std::string& data) {
    fs::path tmp = path;
    tmp += ".tmp";
    std::error_code ec;
    fs::remove(tmp, ec);
    {
        std::ofstream f(tmp, std::ios::binary);
        if (!f || !f.write(data.data(), std::streamsize(data.size())) || !f.flush()) return false;
    }
    fs::rename(tmp, path, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

Mesh baseLevel(const Mesh& m) { return subdivLevelCount(m) > 0 ? subdivLevelMesh(m, 0) : Mesh{}; }

// A string literal's inside, for both DAZ Studio and Python scripts: the value can't end the literal.
std::string escaped(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        if (c == '\\') c = '/'; // (Windows paths: both scripts take forward slashes)
        if (c == '"') out += "\\\"";
        else if (c < 0x20) out += ' ';
        else out += char(c);
    }
    return out;
}

std::string filled(const unsigned char* data, unsigned long long size, const std::string& root, const std::string& program) {
    std::string s(reinterpret_cast<const char*>(data), size_t(size));
    auto put = [&s](const std::string& token, const std::string& value) {
        if (const size_t at = s.find(token); at != std::string::npos) s.replace(at, token.size(), value);
    };
    put("@SF_FOLDER@", escaped(root));
    put("@SF_PROGRAM@", escaped(program));
    return s;
}

// The text without the two lines SculptForge fills in.
std::string withoutSetup(const std::string& s) {
    std::string out;
    for (size_t at = 0; at < s.size();) {
        size_t end = s.find('\n', at);
        end = end == std::string::npos ? s.size() : end + 1;
        const std::string line = s.substr(at, end - at);
        at = end;
        if (line.rfind("var SF_FOLDER = ", 0) == 0 || line.rfind("var SF_PROGRAM = ", 0) == 0 ||
            line.rfind("SF_FOLDER = ", 0) == 0 || line.rfind("SF_PROGRAM = ", 0) == 0)
            continue;
        out += line;
    }
    return out;
}

} // namespace

const FolderApp* dazAppById(const std::string& id) {
    if (id == kDazApp.id) return &kDazApp;
    if (id == kPoserApp.id) return &kPoserApp;
    return nullptr;
}

std::string dazExchangeRoot() {
    if (const char* custom = std::getenv("SCULPTFORGE_DAZ_EXCHANGE"); custom && *custom) {
        std::error_code ec;
        const fs::path p = fs::absolute(utf8Path(custom), ec); // (the scripts run elsewhere: never a relative path)
        return ec ? std::string(custom) : pathUtf8(p);
    }
    const std::string base = appDataDir();
    return base.empty() ? std::string() : pathUtf8(utf8Path(base) / "daz");
}

void dazWriteHeartbeat(const std::string& root) {
    const auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch());
    writeWhole(utf8Path(root) / "alive.txt", std::to_string(now.count()) + "\n");
}

uint64_t dazPointsKey(const Mesh& mesh) {
    uint64_t sum = 0;
    for (uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        glm::uvec4 f;
        const int n = mesh.exportFace(t, f); // (a quad counts once, whichever way it is split)
        if (n == 0) continue;
        std::array<uint32_t, 4> corner = {f.x, f.y, f.z, f.w};
        std::sort(corner.begin(), corner.begin() + n);
        uint64_t h = 1469598103934665603ull ^ uint64_t(n);
        for (int c = 0; c < n; ++c) h = (h ^ corner[size_t(c)]) * 1099511628211ull;
        sum += h;
    }
    return sum;
}

bool dazPointsKept(const Document& doc, int i) {
    const MorphReturn* r = doc.parts[size_t(i)].morph.get();
    if (!r) return false;
    const Mesh& m = doc.partMesh(i);
    const Mesh level = baseLevel(m);
    const Mesh& base = subdivLevelCount(m) > 0 ? level : m;
    return base.positions.size() == r->points && dazPointsKey(base) == r->key;
}

int dazSendPart(const Document& doc, std::string& error) {
    if (doc.parts[size_t(doc.activePart)].morph) return doc.activePart;
    int found = -1, count = 0;
    for (int i = 0; i < doc.partCount(); ++i)
        if (doc.parts[size_t(i)].morph) found = i, ++count;
    if (count == 1) return found;
    error = count ? "Select the Part to send back first" : "Nothing here came from DAZ Studio or Poser";
    return -1;
}

bool dazReceive(Document& doc, const FolderApp& app, const std::string& root, std::string& message) {
    std::vector<MeshObject> objects;
    FolderManifest manifest;
    const bool ok = folderReceive(app, root, objects, &manifest, message);
    const fs::path inbox = utf8Path(folderInbox(app, root));
    std::error_code ec;
    if (!manifest.objects.empty())
        for (const FolderObject& o : manifest.objects) fs::remove(inbox / utf8Path(o.file), ec);
    fs::remove(inbox / "manifest.json", ec);
    if (!ok) return false;
    if (objects.size() != 1) {
        message = std::string(app.name) + " sends one figure or prop at a time";
        return false;
    }
    fs::remove(utf8Path(folderOutbox(app, root)) / kDazReturnName, ec); // an earlier trip's sculpt is not this figure's

    MeshObject& obj = objects.front();
    auto morph = std::make_unique<MorphReturn>();
    morph->app = app.id;
    morph->points = uint32_t(obj.mesh.positions.size());
    morph->key = dazPointsKey(obj.mesh);
    int target = -1;
    for (int i = 0; i < doc.partCount() && target < 0; ++i)
        if (const MorphReturn* r = doc.parts[size_t(i)].morph.get();
            r && r->app == app.id && doc.parts[size_t(i)].name == obj.name && doc.linkCount(i) <= 1)
            target = i;
    if (target >= 0) {
        const Part& part = doc.parts[size_t(target)];
        if (part.moved()) {
            const glm::mat4 back = glm::inverse(part.transform);
            for (glm::vec3& p : obj.mesh.positions) p = glm::vec3(back * glm::vec4(p, 1.0f));
            obj.mesh.recomputeAllNormals();
        }
        doc.selectPart(target);
        doc.replaceMeshUndoable(std::move(obj.mesh), std::string("Get from ") + app.name);
    } else if (doc.partCount() == 1 && doc.path.empty() && !doc.modified && doc.bridgeName.empty() && !doc.undo.canUndo()) {
        doc.setMesh(std::move(obj.mesh), obj.name);
        target = 0;
    } else {
        target = doc.addPart(std::move(obj.mesh), obj.name, true);
    }
    doc.parts[size_t(target)].morph = std::move(morph);
    doc.modified = true;
    message = doc.parts[size_t(target)].name + " received"; // (short: the top bar cuts a long one, and Send back names the app)
    return true;
}

bool dazSendBack(Document& doc, const std::string& root, std::string& message) {
    const int i = dazSendPart(doc, message);
    if (i < 0) return false;
    const Part& part = doc.parts[size_t(i)];
    const FolderApp* app = dazAppById(part.morph->app);
    if (!app) {
        message = "This Part's bridge is unknown to this version of SculptForge";
        return false;
    }
    const Mesh& m = doc.partMesh(i);
    const Mesh level = baseLevel(m);
    const Mesh& base = subdivLevelCount(m) > 0 ? level : m;
    if (base.positions.size() != part.morph->points || dazPointsKey(base) != part.morph->key) {
        message = std::string("Not sent: ") + app->name + " needs the same points, in the same order, that it sent (" +
                  std::to_string(part.morph->points) + "; this Part has " + std::to_string(base.positions.size()) +
                  "). Undo to before they changed";
        return false;
    }
    Mesh plain; // points and faces only: no textures, groups or colours beside the file
    plain.positions = base.positions;
    if (part.moved())
        for (glm::vec3& p : plain.positions) p = glm::vec3(part.transform * glm::vec4(p, 1.0f));
    plain.triangles = base.triangles;
    plain.quadPartners = base.quadPartners;
    const fs::path outbox = utf8Path(folderOutbox(*app, root));
    std::error_code ec;
    fs::create_directories(outbox, ec);
    const fs::path out = outbox / kDazReturnName;
    fs::path tmp = outbox / "sending.obj";
    fs::remove(tmp, ec);
    std::string err;
    bool ok = !root.empty() && saveObj(pathUtf8(tmp), plain, err);
    if (ok) {
        fs::rename(tmp, out, ec);
        ok = !ec;
    }
    if (!ok) {
        fs::remove(tmp, ec);
        message = "Cannot write " + pathUtf8(out);
        return false;
    }
    message = "Sent " + part.name + " back: " + app->getHint;
    return true;
}

std::vector<PoseFile> dazPlanScripts(const FolderApp& app, const std::string& folder, const std::string& root,
                                          const std::string& program) {
    using namespace assets;
    struct Source {
        const char* name;
        const unsigned char* data;
        unsigned long long size;
        bool script;
    };
    const bool daz = std::string(app.id) == kDazApp.id;
    const std::vector<Source> sources =
        daz ? std::vector<Source>{{"Send to SculptForge.dsa", dazSendScript, dazSendScript_size, true},
                                  {"Send to SculptForge.png", dazSendIcon, dazSendIcon_size, false},
                                  {"Send to SculptForge.tip.png", dazSendTip, dazSendTip_size, false},
                                  {"Get from SculptForge.dsa", dazGetScript, dazGetScript_size, true},
                                  {"Get from SculptForge.png", dazGetIcon, dazGetIcon_size, false},
                                  {"Get from SculptForge.tip.png", dazGetTip, dazGetTip_size, false}}
            : std::vector<Source>{{"Send to SculptForge.py", poserSendScript, poserSendScript_size, true},
                                  {"Get from SculptForge.py", poserGetScript, poserGetScript_size, true}};
    const fs::path dir = utf8Path(folder) /
                         (daz ? "Scripts/RAMWorks/RAMWorks SculptForge Bridge"
                              : "Runtime/Python/poserScripts/ScriptsMenu/RAMWorks SculptForge Bridge");
    std::vector<PoseFile> out;
    for (const Source& s : sources) {
        PoseFile f;
        f.path = pathUtf8(dir / s.name);
        f.data = s.script ? filled(s.data, s.size, root, program)
                          : std::string(reinterpret_cast<const char*>(s.data), size_t(s.size));
        std::error_code ec;
        const fs::file_status st = fs::symlink_status(utf8Path(f.path), ec);
        if (fs::exists(st)) {
            f.state = PoseFile::State::Changed;
            if (fs::is_regular_file(st) && fs::file_size(utf8Path(f.path), ec) < (1u << 20)) {
                std::ifstream in(utf8Path(f.path), std::ios::binary);
                const std::string there{std::istreambuf_iterator<char>(in), {}};
                if (there == f.data) f.state = PoseFile::State::Same;
                else if (s.script && withoutSetup(there) == withoutSetup(f.data)) f.state = PoseFile::State::Ours;
            }
        }
        out.push_back(std::move(f));
    }
    return out;
}

bool dazWriteScripts(const std::vector<PoseFile>& files, const std::string& root, bool replaceChanged,
                     std::string& message) {
    std::error_code ec;
    fs::create_directories(utf8Path(root), ec);
    if (root.empty() || ec) {
        message = "Cannot create the exchange folder " + root;
        return false;
    }
    int written = 0, kept = 0;
    for (const PoseFile& f : files) {
        if (f.state == PoseFile::State::Same) continue;
        if (f.state == PoseFile::State::Changed && !replaceChanged) {
            ++kept;
            continue;
        }
        const fs::path p = utf8Path(f.path);
        fs::create_directories(p.parent_path(), ec);
        if (ec || !writeWhole(p, f.data)) {
            message = "Cannot write " + f.path + " (is this folder yours to change?)";
            return false;
        }
        ++written;
    }
    message = kept ? "Scripts set up: " + std::to_string(written) + " written, " + std::to_string(kept) +
                         " changed files left as they were"
              : written ? "Scripts set up: " + std::to_string(written) + " files written"
                        : "The scripts there are already up to date";
    return true;
}

void registerDazCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"daz_receive",
             "Load the figure the DAZ Studio or Poser script last sent. It replaces the Part it came from before "
             "(undoable) or a fresh scene, else becomes a new Part; send it back with daz_send.",
             {{"folder", T::String, "The exchange folder. Default: SculptForge's own.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string root = argString(a, "folder", dazExchangeRoot());
                 std::string msg = "Nothing has been sent from DAZ Studio or Poser yet";
                 for (const FolderApp* app : {&kDazApp, &kPoserApp}) {
                     std::error_code ec;
                     if (!fs::exists(utf8Path(folderManifestPath(folderInbox(*app, root))), ec)) continue;
                     const bool ok = dazReceive(doc, *app, root, msg);
                     return {ok, msg};
                 }
                 return {false, msg};
             }});
    reg.add({"daz_send",
             "Send the sculpt back to DAZ Studio or Poser: the base level of the Part that came from there, same "
             "points in the same order, for its Get from SculptForge script. Refused when the points changed.",
             {{"folder", T::String, "The exchange folder. Default: SculptForge's own.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 std::string msg;
                 const bool ok = dazSendBack(doc, argString(a, "folder", dazExchangeRoot()), msg);
                 return {ok, msg};
             }});
}

} // namespace sf
