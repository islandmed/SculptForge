// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Material sets: PBR texture sets (base colour, roughness, metallic, normal, height, AO, emissive, opacity images)
// that are laid on a Part without UVs by triplanar projection in the Part's object space (the viewport's PBR view,
// render/Renderer.cpp), and baked into its paint channels as a Fill layer when it has UVs (core/TextureProjection.h).
//
// A set is a folder in the user library, <data>/materials/<id>/, holding set.sfmaterial (VERSION 2 of the Material
// Recipe file, core/MaterialRecipe.h) and one PNG per channel; the bundled sets are the same files embedded in the
// program (addBuiltinMaterialSet). Version 2 adds a "set" object beside "layers":
//
//   { "format": "sculptforge-material-recipe", "version": 2, "id": "worn_stone", "name": "Worn Stone",
//     "description": "...", "source": "https://...", "license": "CC0 1.0",
//     "set": { "images": { "base_color": "base_color.png", "roughness": "roughness.png", "normal": "normal.png", ... },
//              "tile_scale": 1.0, "rotation": 0.0, "blend_sharpness": 4.0, "height_strength": 2.0,
//              "normal_green": "up",                       // "up" (OpenGL) or "down" (DirectX): how the normal image is read
//              "base": { "color": [0.8, 0.8, 0.8], "roughness": 0.5, "metallic": 0.0, ... } },   // channels without an image
//     "layers": [ ... ] }                                  // optional in version 2
//
// Version 1 files (Fill-layer recipes) are unchanged. A build older than this reads a version 2 file as "from a newer
// SculptForge" (parseMaterialRecipe's version check) and does nothing else with it.
//
// Where the set shows: Part::materialSet (core/Document.h) names the set a Part wears and its own tile scale,
// rotation and blend (copied from the set when applied, then edited per Part). The images are decoded on demand into
// MaterialSetPlanes, the four textures the renderer and the bake sample (colour, ORM, normal, emissive), cached by
// id under a byte budget; nothing here touches the GPU. Main thread only, like the library of brushes.
#pragma once

#include "core/TextureChannels.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace sf {

class CommandRegistry;
class Json;
struct Document;

// One channel image of a set: a file in the set's folder (library sets) or bytes embedded in the program (built-ins).
struct MaterialSetImage {
    std::string file;                   // file name inside the set's folder ("roughness.png"); "" = no image
    const unsigned char* data = nullptr; // embedded PNG bytes (built-ins), else null
    size_t size = 0;
    bool present() const { return !file.empty() || (data && size); }
};

// How a set is laid on a surface (the set's defaults, and a Part's own values in PartMaterialSet).
struct TriplanarParams {
    float tileScale = 1.0f;      // scene units one tile of the images spans
    float rotation = 0.0f;       // degrees, turns every projection plane
    float blendSharpness = 4.0f; // how quickly the three planes blend into each other (1 soft .. 16 hard)
    bool operator==(const TriplanarParams&) const = default;
};

struct MaterialSet {
    std::string id, name, description;
    std::string source, license;    // where a bundled or imported set came from (shown in the Library; "" = unknown)
    std::array<MaterialSetImage, kChannelCount> images; // by Channel
    TriplanarParams params;
    float heightStrength = 2.0f;    // the height image's slope folded into the normal (height units per texel, as heightNormalAt)
    bool normalGreenDown = false;   // the normal image is DirectX style (green down); the planes are always OpenGL style
    BrushMaterial base;             // the value of every channel that has no image (colour, roughness, metallic, ...)
    bool builtin = false;           // embedded in the program (never written or removed)
    std::string folder;             // the set's folder (library sets), "" for built-ins
    bool hasImage(Channel c) const { return images[size_t(c)].present(); }
    int imageCount() const;
};

constexpr int kMaterialSetVersion = 2;
// A tile coordinate's place in its tile, [0, 1): taken before u * width goes to int (far from the origin with a tiny
// tile_scale that overflows). The same picture.
inline float wrapTile(float u) {
    u -= std::floor(u);
    return u >= 0.0f && u < 1.0f ? u : 0.0f; // (NaN, infinity, and a tiny negative that rounds up to 1)
}
constexpr const char* kMaterialSetFile = "set.sfmaterial";
constexpr int kMaterialSetMaxSide = 8192;             // an image larger than this is refused
constexpr int kMaterialSetStoreSide = 2048;           // imports larger than this are downscaled
constexpr int64_t kMaterialSetMaxDecodedBytes = 256ll << 20; // decoded pixels per set

// `s` cut to at most `bytes` bytes, between characters (UTF-8).
inline void cutUtf8(std::string& s, size_t bytes) {
    if (s.size() <= bytes) return;
    while (bytes > 0 && (static_cast<unsigned char>(s[bytes]) & 0xC0) == 0x80) --bytes;
    s.resize(bytes);
}

// --- Files ---
// Parses a version 1 or 2 .sfmaterial text as a set: version 2 needs "set" (images or base values); a version 1 file (a
// Fill-layer recipe) gives "This material is a Fill-layer recipe" and false. `folder` is kept in out.folder.
bool parseMaterialSet(const std::string& text, const std::string& folder, MaterialSet& out, std::string& error);
// The set as file text (version 2; image file names as given, embedded data is not written).
std::string materialSetText(const MaterialSet& set);
// The "set" object alone, and reading it (shared with parseMaterialSet; for tests and the recipe reader).
Json materialSetJson(const MaterialSet& set);
bool materialSetFromJson(const Json& j, MaterialSet& out, std::string& error);

// --- Library ---
// <data>/materials (core/BrushLibrary.h appDataDir): one folder per set. Not created here.
std::string materialLibraryDir();
// Every set: the built-ins first, then the library's folders (alphabetical by id), as of the last refresh. The first
// call scans the library; refreshMaterialSets scans again (after an import or a removal).
const std::vector<MaterialSet>& materialSets();
void refreshMaterialSets();
// By id or name (any case, spaces and dashes as underscores); null when unknown.
const MaterialSet* findMaterialSet(const std::string& text);
// A set embedded in the program: the recipe text and the image files it names (file name -> bytes). Added once at
// start (the bundled sets' translation unit); false + error when the recipe doesn't parse or names a missing file.
struct EmbeddedFile {
    const char* name;
    const unsigned char* data;
    unsigned long long size;
};
bool addBuiltinMaterialSet(const unsigned char* recipe, unsigned long long recipeSize, std::span<const EmbeddedFile> files,
                           std::string& error);
// Adds every bundled set (core/MaterialSetBuiltins.cpp, generated from assets/materials/sets); called once by the first
// materialSets().
void addBundledMaterialSets();
// Removes a library set's folder (never a built-in). The list refreshes.
bool removeMaterialSet(const std::string& id, std::string& error);
// A unique library id from a name: lower case, [a-z0-9_], not one of the sets' ids ("_2", "_3" appended).
std::string uniqueMaterialSetId(const std::string& name);

// --- Import (core/MaterialSetImport.cpp) ---
// Which channel a file is, from the tokens of its name (case-insensitive; "_", "-", spaces, dots and CamelCase split
// them): basecolor / albedo / diffuse / col(or); rough(ness); metal(lic/ness); normal / nrm / nor (+ gl or dx: which way
// green goes); height / disp(lacement) / bump; ao / occlusion; emissive / emission / emit; opacity / alpha. A name that
// says two channels (a packed "arm" map, "metal_rough") is not guessed. `normalGreen`: -1 unknown, 0 up (OpenGL), 1 down.
bool detectMaterialChannel(const std::string& fileName, Channel& out, int& normalGreen);
struct MaterialImportFile {
    std::string path;
    Channel channel = Channel::BaseColor;
    bool recognised = false;
    std::string note; // why not (unknown name, two channels, not a PNG, two files for one channel)
};
struct MaterialImportPlan {
    std::vector<MaterialImportFile> files; // every file looked at, in name order
    int normalGreen = -1;                  // from the normal file's name (-1: say so, or pass it to importMaterialSet)
    int recognised() const;
};
// The plan for a folder (its PNG files, not recursive) or a list of files: nothing is read or written.
MaterialImportPlan planMaterialImport(const std::vector<std::string>& paths);
struct MaterialImportResult {
    std::string id;                 // the new set's library id
    std::vector<std::string> notes; // what was downscaled or left out
};
// Imports the plan's recognised files as a new library set named `name` (its id from uniqueMaterialSetId): each image
// decoded (the parser rules), downscaled to kMaterialSetStoreSide when larger (a note), written to the set's folder with
// set.sfmaterial; `normalGreen` 0 or 1 says how the normal image reads when its name doesn't (-1: as the name says,
// else up). False + error (and no folder left behind) when a file is malformed or nothing is recognised.
bool importMaterialSet(const std::vector<std::string>& paths, const std::string& name, int normalGreen,
                       MaterialImportResult& out, std::string& error);

// --- Decoded images ---
// One decoded channel image: 8-bit, 1-4 components, rows top-down; Height is 16-bit (bits = 16, one component).
struct MaterialImage {
    int width = 0, height = 0, components = 0, bits = 8;
    std::vector<uint8_t> bytes; // width * height * components * (bits / 8)
    bool empty() const { return width <= 0; }
    // Component c of texel (x, y) in 0..1 (x, y wrapped).
    float at(int x, int y, int c) const;
    // Bilinear, u and v in tiles (wrapped).
    float sample(float u, float v, int c) const;
};
// Decodes one PNG (8 or 16 bit) with the parser rules: PNG signature, header size within kMaterialSetMaxSide, decoded
// bytes within `budget` (reduced by what was decoded), else an error naming the rule. `wantHeight` keeps 16 bits.
bool decodeMaterialImage(const uint8_t* bytes, size_t size, bool wantHeight, int64_t& budget, MaterialImage& out,
                         std::string& error);
// Reads one channel image of a set (its file or embedded bytes). False with error when there is none or it is bad.
bool loadMaterialImage(const MaterialSet& set, Channel c, int64_t& budget, MaterialImage& out, std::string& error);

// The textures a set is sampled from, packed the way the PBR view packs a painted texture's channels
// (pbrViewTexels): all at one size (the largest image's), rows bottom-up (row 0 is v = 0: the image's bottom), 4 bytes
// a texel.
struct MaterialSetPlanes {
    int width = 0, height = 0;
    std::vector<uint8_t> color;    // sRGB RGBA8 (A = 255)
    std::vector<uint8_t> orm;      // AO, roughness, metallic, opacity (linear)
    std::vector<uint8_t> normal;   // tangent-space normal, OpenGL style (green up), the height's slope folded in
    std::vector<uint8_t> emissive; // sRGB RGBA8; empty when the set has no emissive image or base value
    bool hasEmissive() const { return !emissive.empty(); }
    uint64_t serial = 0;           // unique per packing (GPU caches key on it)
    size_t bytes() const { return color.size() + orm.size() + normal.size() + emissive.size(); }
    // Plane values at texel (x, y) (wrapped), 0..1 per component.
    glm::vec4 texel(const std::vector<uint8_t>& plane, int x, int y) const;
    // Bilinear at (u, v) in tiles (wrapped), as the GPU samples at the finest level.
    glm::vec4 sample(const std::vector<uint8_t>& plane, float u, float v) const;
};
// Decodes and packs a set's images (a channel without an image takes the set's base value). False + error when an
// image is missing or malformed, or the set would exceed kMaterialSetMaxDecodedBytes.
bool packMaterialSetPlanes(const MaterialSet& set, MaterialSetPlanes& out, std::string& error);
// The planes of set `id`, from a cache (byte budget kMaterialSetCacheBytes; the least recently asked for leaves first).
// Null + error when the set is unknown or doesn't decode; a set that didn't decode is not tried again until the library
// changes. A set asked for in this frame or the one before is on screen and stays, over the budget or not (else it would
// be decoded again every frame). The pointer stays valid while held.
constexpr size_t kMaterialSetCacheBytes = 192u << 20;
std::shared_ptr<const MaterialSetPlanes> materialSetPlanes(const std::string& id, std::string& error);
// The same for the view: a set of more than kMaterialSetInlineTexels image texels is decoded on a thread of its own,
// one set at a time; null with `loading` until it is ready (then `ready` has been called, from that thread).
constexpr int64_t kMaterialSetInlineTexels = 4ll << 20; // (a bundled set has 1 M)
std::shared_ptr<const MaterialSetPlanes> materialSetPlanesForView(const std::string& id, bool& loading, std::string& error);
void setMaterialSetReadyCallback(void (*ready)());
// The view's frame starts (App::syncScene).
void beginMaterialSetFrame();
// Whether the sets on screen are larger than the budget (they all stay).
bool materialSetCacheOverBudget();
// Sets decoded by the cache so far, and the budget (tests).
uint64_t materialSetDecodes();
void setMaterialSetCacheBudget(size_t bytes);
// Drops set `id` from the cache (all sets when empty), and what failed: after an import or a removal.
void forgetMaterialSetPlanes(const std::string& id = {});
size_t materialSetCacheBytes();

// --- Parts ---
// Wears set `id` on Part `part` (the active one when -1) with the set's own projection values (or `params`), as one
// undo step; an empty id takes the set off. False + message when the set or the Part is unknown.
bool applyMaterialSet(Document& doc, int part, const std::string& id, const TriplanarParams* params, std::string& message);
// Changes the projection values of the set Part `part` wears (one undo step; nothing when it wears none).
bool setMaterialSetParams(Document& doc, int part, const TriplanarParams& params, std::string& message);

// Bake to texture: lays the set Part `part` wears (the active Part; -1 = it) into its paint channels as one Fill layer
// projected over the surface (core/TextureProjection.h, the Position and World Normal Mesh Maps) and takes the set off
// the Part, as one undo step. Needs a texture (UVs). False + message otherwise.
bool bakeMaterialSet(Document& doc, int part, std::string& message);

// material_set (list / import / apply / set / bake / remove / delete).
void registerMaterialSetCommands(CommandRegistry& registry);

} // namespace sf
