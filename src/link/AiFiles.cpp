// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "link/AiFiles.h"

#include "io/TextureExport.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <string_view>

namespace sf::link {

namespace fs = std::filesystem;

namespace {

fs::path toPath(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

std::string fromPath(const fs::path& p) {
    const std::u8string u = p.generic_u8string();
    return std::string(u.begin(), u.end());
}

std::string text(const Args& args, const char* key) {
    const auto it = args.find(key);
    const std::string* s = it == args.end() ? nullptr : std::get_if<std::string>(&it->second);
    return s ? *s : std::string();
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

// Commands whose file or folder argument is only read. Every other command with one counts as writing it.
const std::set<std::string>& readers() {
    static const std::set<std::string> k = {
        "open", "open_obj", "open_project", "part_append", "insert_mesh", "insert_primitive", "insert_set_items",
        "image_relief", "image_inflate", "image_project", "image_to_3d", "displace_map", "stencil_load", "reference_add",
        "brush_load", "brush_install", "brush_set_alpha", "brush_alpha_pool", "vdm_set", "texture_import", "load_litsphere",
        "add_hdri", "pose_set", "skeleton_pose_load", "selection_sets_import", "cutter_preset", "cutter_list", "timeline_load",
        "garment_import", "face_take_bake", "face_take_play", "macro_check", "macro_run", "bridge_import", "bridge_receive",
        "blender_receive", "maya_receive", "max_receive", "blender_keymap_import"};
    return k;
}

struct PathText {
    size_t slashes = 0; // leading
    std::vector<std::string> parts;
};
PathText split(const std::string& path) {
    PathText t;
    const size_t start = std::min(path.find_first_not_of("/\\"), path.size());
    t.slashes = start;
    std::string part;
    for (size_t i = start; i <= path.size(); ++i) {
        if (i < path.size() && path[i] != '/' && path[i] != '\\') {
            part += path[i];
            continue;
        }
        if (!part.empty() && part != ".") t.parts.push_back(part);
        part.clear();
    }
    return t;
}

bool deviceName(const std::string& name) {
    std::string base = lower(name.substr(0, name.find('.')));
    while (!base.empty() && base.back() == ' ') base.pop_back();
    if (base == "con" || base == "prn" || base == "aux" || base == "nul" || base == "conin$" || base == "conout$") return true;
    if (base.rfind("com", 0) != 0 && base.rfind("lpt", 0) != 0) return false;
    const std::string n = base.substr(3);
    return (n.size() == 1 && n[0] >= '0' && n[0] <= '9') || n == "\xC2\xB9" || n == "\xC2\xB2" || n == "\xC2\xB3"; // (superscript 1 2 3)
}

bool plainPart(const std::string& name) {
    if (name == "..") return true;
    if (name.back() == '.' || name.back() == ' ' || deviceName(name)) return false;
    for (size_t i = 0; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        if (c < 32 || std::string_view(":*?\"<>|").find(name[i]) != std::string_view::npos) return false;
        if (c == '~' && i + 1 < name.size() && std::isdigit(static_cast<unsigned char>(name[i + 1]))) return false;
    }
    return true;
}

} // namespace

bool plainFileNames(const std::string& path, const std::vector<std::string>& known) {
    const PathText t = split(path);
    size_t skip = 0;
    for (const std::string& k : known) {
        const PathText f = split(k);
        if (f.parts.empty() || f.slashes != t.slashes || f.parts.size() > t.parts.size()) continue;
        if (std::equal(f.parts.begin(), f.parts.end(), t.parts.begin(), [](const std::string& a, const std::string& b) { return lower(a) == lower(b); }))
            skip = std::max(skip, f.parts.size());
    }
    for (size_t i = skip; i < t.parts.size(); ++i) {
        std::string part = t.parts[i];
        const bool drive = i == 0 && t.slashes == 0 && part.size() > 1 && part[1] == ':' && std::isalpha(static_cast<unsigned char>(part[0]));
        if (drive) part.erase(0, 2);
        if (!part.empty() && part != "." && !plainPart(part)) return false;
    }
    return true;
}

bool plainText(const std::string& t) {
    if (t.size() > 255 || t.find_first_of("\n{}[]\",;=") != std::string::npos || t.find(": ") != std::string::npos) return true;
    if (t.find_first_not_of("0123456789.:") == std::string::npos) return true; // a number or a ratio
    for (const std::string& part : split(t).parts)
        if (part.find(':') != std::string::npos || deviceName(part)) return false;
    return true;
}

AiFileUse aiFileUse(const std::string& command, const std::string& param, const Args& args) {
    using U = AiFileUse;
    // Names in the scene or in the library, not on the disk. (The library commands check them as file names themselves.)
    if (param == "folder" && (command.rfind("part_", 0) == 0 || command == "transform" || command == "center_on_origin" ||
                              command == "drop_to_floor" || command == "move_litsphere"))
        return U::None;
    if (param == "compare" && command == "measure") return U::None; // another Part
    static const std::set<std::string> kText = {
        "stroke.points", "stroke.view", "stroke_screen.points", "skeleton_pose.joint", "uv_seam.op", "uv_seam.from", "uv_seam.to",
        "part_append.unit", "open.unit", "open_obj.unit", "garment_export.format", "brush_install.json", "ui_policy.json",
        "brush_code.code", "text_to_3d.prompt", "unreal_send.destination", "brush_ai.prompt",
        // A new name; the library checks it as a file name.
        "rename_litsphere.to",
        "material_set.name", "material_set.normal_green",
        // An id from a list: anything else is refused, no file is opened by it.
        "viewport_shading.environment",
        // These commands always ask (the network, a macro).
        "brush_gallery_search.gallery", "brush_gallery_install.gallery", "macro_run.name", "macro_run.project"};
    if (kText.count(command + "." + param)) return U::None;

    if (command == "material_recipe" && param == "path") return text(args, "action") == "save" ? U::Write : U::Read;
    // import: a folder or one file is read; a list "a;b" names several, which a one-path check can't judge: always asked about.
    if (command == "material_set" && param == "path") return text(args, "path").find(';') == std::string::npos ? U::Read : U::Unknown;
    if (command == "lighting_preset" && param == "path") return text(args, "action") == "import" ? U::Read : U::Write;
    if ((command == "capture_vdm" || command == "vdm_capture") && param == "exr") return U::Write;
    if (command == "export_maps" && param == "preset") return U::Read;
    if ((command == "noise_apply" || command == "mask_by_noise") && param == "alpha") return U::Read;
    if ((command == "insert_mesh" || command == "insert_primitive" || command == "insert_set_items") && param == "set") return U::Read;
    if (param == "workflow" && (command == "image_to_3d" || command == "text_to_3d")) return U::Read;
    if (command == "splat_train" && param == "source") return U::Read;
    if (command == "export_forge_notes" && (param == "compare" || param == "logo")) return U::Read;
    if (command == "pack_create" && param == "folder") return U::Read;

    const bool folder = param == "folder" || param == "out" || param == "dir" || param == "directory" || param == "output";
    if (!folder && param != "path" && param != "file") return U::Unknown;
    if (readers().count(command)) return U::Read;
    return folder ? U::WriteFolder : U::Write;
}

bool looksLikePath(const std::string& t) {
    if (t.empty()) return false;
    if (t.find_first_of("/\\") != std::string::npos || t[0] == '~' || t.rfind("..", 0) == 0) return true;
    if (t.size() > 1 && t[1] == ':' && std::isalpha(static_cast<unsigned char>(t[0]))) return true;
    if (t.size() > 255 || t.find('\n') != std::string::npos) return false; // (longer than a file name)
    std::error_code ec;
    return fs::exists(toPath(t), ec);
}

bool isPlainName(const std::string& param, const std::string& t) {
    if (param != "preset" && param != "alpha" && param != "set") return false;
    if (param == "set" && t.rfind("builtin:", 0) == 0) return true;
    return !looksLikePath(t) && t.find('.') == std::string::npos;
}

std::string existingBeside(const std::string& command, const std::string& path) {
    const fs::path file = toPath(path), folder = file.parent_path();
    std::error_code ec;
    auto first = [&](const std::string& prefix, const std::string& suffix) -> std::string {
        for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string n = lower(fromPath(it->path().filename()));
            if (n.size() >= prefix.size() + suffix.size() && n.rfind(lower(prefix), 0) == 0 &&
                n.compare(n.size() - suffix.size(), suffix.size(), suffix) == 0 && it->path() != file)
                return fromPath(it->path());
        }
        return {};
    };
    const std::string stem = fromPath(file.stem()), beside = sidecarStem(path);
    if (command == "save_project" || command == "timeline_save") { // the history beside the project
        fs::path h = file;
        h.replace_extension(".sfhist");
        return fs::exists(h, ec) ? fromPath(h) : std::string();
    }
    if (command == "export_lods") return first(stem + "_LOD", ".glb");
    if (command == "garment_export") return first(stem + "-", ".svg");
    if (command == "turntable_video") {
        const fs::path frames = folder / toPath(stem + "-frames");
        return fs::exists(frames, ec) ? fromPath(frames) : std::string();
    }
    if (command == "save_obj" || command == "subdiv_export" || command == "export_fbx" || command == "export_usd" ||
        command == "bridge_export" || command == "splat_save") { // a texture's PNG, and an OBJ's material file
        if (std::string f = first(beside + "_", "color.png"); !f.empty()) return f;
        return command == "save_obj" || command == "subdiv_export" ? first(beside + ".mtl", "") : std::string();
    }
    return {};
}

std::vector<std::string> unknownFileParams(const CommandRegistry& registry) {
    // Prefixes of file names, not paths (the commands replace separators in them): one that looks like a path is asked about.
    static const std::set<std::string> kPrefixes = {"bake.name", "export_maps.name"};
    std::vector<std::string> out;
    for (const Command& c : registry.all())
        for (const ParamSpec& p : c.params) {
            if (p.type != ParamSpec::Type::String || aiFileUse(c.name, p.name, {}) != AiFileUse::Unknown) continue;
            if (kPrefixes.count(c.name + "." + p.name)) continue;
            const std::string d = lower(p.description);
            for (const char* w : {"file", "folder", "path", "openexr", ".png", ".exr", ".json"})
                if (d.find(w) != std::string::npos) {
                    out.push_back(c.name + "." + p.name);
                    break;
                }
        }
    return out;
}

} // namespace sf::link
