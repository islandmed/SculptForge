// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// material_set: the material library for scripts and MCP (core/MaterialSet.h). Reads only the library and the files an
// import names; writes only inside the library.
#include "core/MaterialSet.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/TextureProjection.h"

#include <cmath>
#include <cstdlib>
#include <sstream>

namespace sf {

namespace {

int partArg(Document& doc, const Args& a, std::string& error) {
    if (!a.contains("part")) return doc.activePart;
    const std::string text = argString(a, "part");
    if (const auto* d = std::get_if<double>(&a.at("part"))) {
        const int i = int(*d);
        if (i < 0 || i >= doc.partCount()) {
            error = "No Part " + std::to_string(i);
            return -1;
        }
        return i;
    }
    for (int i = 0; i < doc.partCount(); ++i)
        if (doc.parts[size_t(i)].name == text) return i;
    char* end = nullptr; // a number as text ("2" from a script): the index
    const long n = std::strtol(text.c_str(), &end, 10);
    if (end && *end == '\0' && !text.empty() && n >= 0 && n < doc.partCount()) return int(n);
    error = "No Part named '" + text + "'";
    return -1;
}

std::string fmt(float v) {
    std::ostringstream s;
    s.precision(3);
    s << v;
    return s.str();
}

} // namespace

void registerMaterialSetCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"material_set",
             "Material sets: PBR texture sets (base colour, roughness, metallic, normal, height, AO, emissive, opacity) laid on a "
             "Part by triplanar projection in the PBR view, UVs or not. list names the library's sets (built-in and imported); "
             "import makes a set from a folder or files (channel by file name: basecolor, roughness, metallic, normal_gl/normal_dx, "
             "height, ao, emissive, opacity; PNG 8 or 16 bit; images above 2048 px are downscaled); apply puts a set on a Part "
             "(tile_scale in scene units, rotation in degrees, blend 1-16; one undo step), set changes those values, remove takes "
             "it off, bake lays it into the Part's paint channels as a Fill layer (needs UVs and a texture), delete removes an "
             "imported set from the library.",
             {{"action", T::String, "list (default), import, apply, set, remove, bake, delete, info.", false},
              {"name", T::String, "apply / set / delete / info: the set's id or name; import: the new set's name (default: the folder's).", false},
              {"path", T::String, "import: a folder of images, or files separated by ';'.", false},
              {"normal_green", T::String, "import: up (OpenGL) or down (DirectX) when the normal file's name doesn't say.", false},
              {"part", T::String, "apply / set / remove / bake: a Part's index or name (default: the active one).", false},
              {"tile_scale", T::Number, "apply / set: scene units one tile spans (0.001-1000).", false},
              {"rotation", T::Number, "apply / set: degrees.", false},
              {"blend", T::Number, "apply / set: triplanar blend sharpness, 1 (soft) to 16 (hard).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const std::string action = argString(a, "action", "list");
                 std::string err, msg;
                 if (action == "list") {
                     std::string s;
                     for (const MaterialSet& m : materialSets()) {
                         if (m.retired) continue;
                         s += (s.empty() ? "" : "\n") + m.id + ": " + m.name + (m.builtin ? " (built-in)" : "") + ", " +
                              std::to_string(m.imageCount()) + " images";
                         if (!m.description.empty()) s += " - " + m.description;
                     }
                     if (s.empty()) s = "No material sets: material_set action=import path=<folder>";
                     return {true, s};
                 }
                 if (action == "info") {
                     const MaterialSet* m = findMaterialSet(argString(a, "name"));
                     if (!m) return {false, "Unknown material set '" + argString(a, "name") + "'"};
                     std::string s = m->id + ": " + m->name + (m->builtin ? " (built-in)" : "") + "\n" + m->description;
                     if (!m->source.empty()) s += "\nsource: " + m->source;
                     if (!m->license.empty()) s += "\nlicense: " + m->license;
                     s += "\nimages:";
                     for (int c = 0; c < kChannelCount; ++c)
                         if (m->hasImage(Channel(c))) s += std::string(" ") + channelFormat(c).id;
                     s += "\ntile_scale " + fmt(m->params.tileScale) + ", rotation " + fmt(m->params.rotation) + ", blend " +
                          fmt(m->params.blendSharpness) + ", normal green " + (m->normalGreenDown ? "down" : "up");
                     if (!m->folder.empty()) s += "\nfolder: " + m->folder;
                     return {true, s};
                 }
                 if (action == "import") {
                     const std::string path = argString(a, "path");
                     if (path.empty()) return {false, "import needs path=<folder or files separated by ';'>"};
                     std::vector<std::string> paths;
                     std::stringstream ss(path);
                     for (std::string item; std::getline(ss, item, ';');)
                         if (!item.empty()) paths.push_back(item);
                     int green = -1;
                     const std::string g = argString(a, "normal_green");
                     if (g == "up" || g == "gl") green = 0;
                     else if (g == "down" || g == "dx") green = 1;
                     else if (!g.empty()) return {false, "normal_green must be up or down"};
                     MaterialImportResult r;
                     if (!importMaterialSet(paths, argString(a, "name"), green, r, err)) {
                         for (const std::string& n : r.notes) err += "\n" + n;
                         return {false, err};
                     }
                     const MaterialSet* m = findMaterialSet(r.id);
                     std::string s = "Imported " + (m ? m->name : r.id) + " as " + r.id + " (" + std::to_string(m ? m->imageCount() : 0) + " images)";
                     for (const std::string& n : r.notes) s += "\n" + n;
                     return {true, s};
                 }
                 if (action == "delete") {
                     if (!removeMaterialSet(argString(a, "name"), err)) return {false, err};
                     return {true, "Removed " + argString(a, "name") + " from the library"};
                 }
                 const int part = partArg(doc, a, err);
                 if (part < 0) return {false, err};
                 if (action == "apply" || action == "set") {
                     TriplanarParams params;
                     const Part& p = doc.parts[size_t(part)];
                     if (action == "set") {
                         if (p.materialSet().empty()) return {false, p.name + " wears no material set"};
                         params = {p.materialSet().tileScale, p.materialSet().rotation, p.materialSet().blendSharpness};
                     } else {
                         const MaterialSet* m = findMaterialSet(argString(a, "name"));
                         if (!m) return {false, "Unknown material set '" + argString(a, "name") + "' (material_set action=list)"};
                         params = m->params;
                     }
                     for (const char* key : {"tile_scale", "rotation", "blend"})
                         if (a.contains(key) && !std::isfinite(argNumber(a, key, 0.0))) return {false, std::string(key) + " must be a number"};
                     params.tileScale = float(argNumber(a, "tile_scale", params.tileScale));
                     params.rotation = float(argNumber(a, "rotation", params.rotation));
                     params.blendSharpness = float(argNumber(a, "blend", params.blendSharpness));
                     if (params.tileScale <= 0.0f) return {false, "tile_scale must be above 0"};
                     const bool ok = action == "set" ? setMaterialSetParams(doc, part, params, msg)
                                                     : applyMaterialSet(doc, part, findMaterialSet(argString(a, "name"))->id, &params, msg);
                     return {ok, msg};
                 }
                 if (action == "remove") {
                     const bool ok = applyMaterialSet(doc, part, "", nullptr, msg);
                     return {ok, msg};
                 }
                 if (action == "bake") {
                     const bool ok = bakeMaterialSet(doc, part, msg);
                     return {ok, msg};
                 }
                 return {false, "action must be list, info, import, apply, set, remove, bake or delete"};
             }});
}

} // namespace sf
