// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/MaterialSet.h"

#include "core/BakeImage.h"
#include "core/BrushLibrary.h"
#include "core/Image.h"
#include "core/Json.h"
#include "core/Mesh.h"

#include <algorithm>
#include <chrono>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <map>

namespace sf {

namespace fs = std::filesystem;

namespace {

fs::path utf8Path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string pathString(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

std::string lowerKey(std::string s) {
    for (char& c : s) c = c == ' ' || c == '-' ? '_' : char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool validId(const std::string& id) {
    if (id.empty() || id.size() > 64) return false;
    for (char c : id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}

// An image file name as the recipe may name it: a plain file name in the set's folder, nothing else.
bool validImageName(const std::string& f) {
    if (f.empty() || f.size() > 128) return false;
    if (f.find('/') != std::string::npos || f.find('\\') != std::string::npos || f.find("..") != std::string::npos ||
        f.find(':') != std::string::npos)
        return false;
    if (f[0] == '.') return false;
    return true;
}

bool readFile(const std::string& path, std::vector<uint8_t>& bytes, std::string& error, size_t maxBytes) {
    std::error_code ec;
    const auto size = fs::file_size(utf8Path(path), ec);
    if (ec) {
        error = "Cannot open " + path;
        return false;
    }
    if (size > maxBytes) {
        error = path + " is larger than " + std::to_string(maxBytes >> 20) + " MB";
        return false;
    }
    std::ifstream f(utf8Path(path), std::ios::binary);
    if (!f) {
        error = "Cannot open " + path;
        return false;
    }
    bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

float num(const Json& j, const char* key, float fallback, float lo, float hi) {
    const Json& v = j[key];
    if (!v.isNumber()) return fallback;
    const double d = v.asNumber();
    if (!std::isfinite(d)) return fallback;
    return std::clamp(float(d), lo, hi);
}

bool readVec3(const Json& j, glm::vec3& out) {
    if (!j.isArray() || j.size() != 3) return false;
    for (size_t i = 0; i < 3; ++i) {
        if (!j[i].isNumber() || !std::isfinite(j[i].asNumber())) return false;
        out[int(i)] = float(j[i].asNumber());
    }
    return true;
}

Json vec3Json(const glm::vec3& v) {
    Json a = Json::array();
    for (int i = 0; i < 3; ++i) a.push(double(std::round(v[i] * 10000.0f) / 10000.0f));
    return a;
}

// --- the lists ---
std::vector<MaterialSet>& builtins() {
    static std::vector<MaterialSet> list;
    return list;
}
std::vector<MaterialSet>& allSets() {
    static std::vector<MaterialSet> list;
    return list;
}
bool& scanned() {
    static bool s = false;
    return s;
}

std::map<std::string, std::string>& planesFailed();

void scanLibrary() {
    planesFailed().clear(); // (the library changed: a set that didn't decode is tried again)
    std::vector<MaterialSet>& all = allSets();
    all.clear();
    for (const MaterialSet& b : builtins()) all.push_back(b);
    const std::string dir = materialLibraryDir();
    std::error_code ec;
    std::vector<std::pair<std::string, MaterialSet>> found;
    for (fs::directory_iterator it(utf8Path(dir), ec), end; !ec && it != end; it.increment(ec)) { // (++ would throw)
        const fs::directory_entry& e = *it;
        std::error_code entry;
        if (!e.is_directory(entry)) continue;
        const std::string id = pathString(e.path().filename());
        if (!validId(id)) continue;
        std::vector<uint8_t> bytes;
        std::string err;
        const std::string folder = pathString(e.path());
        if (!readFile(folder + "/" + kMaterialSetFile, bytes, err, 1u << 20)) continue;
        MaterialSet set;
        if (!parseMaterialSet(std::string(bytes.begin(), bytes.end()), folder, set, err)) continue;
        set.id = id; // (the folder names the set: two folders can't share an id)
        set.builtin = false;
        found.emplace_back(id, std::move(set));
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (auto& [id, set] : found) {
        const bool dup = std::any_of(all.begin(), all.end(), [&](const MaterialSet& s) { return s.id == id; });
        if (!dup) all.push_back(std::move(set));
    }
    scanned() = true;
}

std::atomic<uint64_t>& planesSerial() { // (atomic: the Library's thumbnail workers pack planes too)
    static std::atomic<uint64_t> s{0};
    return s;
}

} // namespace

int MaterialSet::imageCount() const {
    int n = 0;
    for (const MaterialSetImage& i : images) n += i.present() ? 1 : 0;
    return n;
}

// ---------------------------------------------------------------------------
// Files
// ---------------------------------------------------------------------------

Json materialSetJson(const MaterialSet& set) {
    Json s = Json::object();
    Json images = Json::object();
    for (int c = 0; c < kChannelCount; ++c)
        if (!set.images[size_t(c)].file.empty()) images.set(channelFormat(c).id, set.images[size_t(c)].file);
    s.set("images", std::move(images));
    s.set("tile_scale", double(set.params.tileScale));
    s.set("rotation", double(set.params.rotation));
    s.set("blend_sharpness", double(set.params.blendSharpness));
    s.set("height_strength", double(set.heightStrength));
    s.set("normal_green", set.normalGreenDown ? "down" : "up");
    Json base = Json::object();
    const BrushMaterial& m = set.base;
    base.set("color", vec3Json(linearToSrgb(glm::clamp(m.color, 0.0f, 1.0f))));
    base.set("roughness", double(m.roughness));
    base.set("metallic", double(m.metallic));
    base.set("height", double(m.height));
    base.set("ao", double(m.ao));
    base.set("emissive", vec3Json(linearToSrgb(glm::clamp(m.emissive, 0.0f, 1.0f))));
    base.set("opacity", double(m.opacity));
    s.set("base", std::move(base));
    return s;
}

bool materialSetFromJson(const Json& j, MaterialSet& out, std::string& error) {
    if (!j.isObject()) {
        error = "The material's \"set\" must be an object";
        return false;
    }
    for (MaterialSetImage& i : out.images) i = MaterialSetImage();
    const Json& images = j["images"];
    if (images.isObject()) {
        for (const auto& [key, value] : images.members()) {
            Channel c;
            if (!parseChannel(key, c)) {
                error = "Unknown channel \"" + key + "\" in the material set";
                return false;
            }
            if (!value.isString() || !validImageName(value.asString())) {
                error = "The " + std::string(channelFormat(c).label) + " image must be a file name inside the set's folder";
                return false;
            }
            out.images[size_t(c)].file = value.asString();
        }
    }
    out.params.tileScale = num(j, "tile_scale", 1.0f, 0.001f, 1000.0f);
    out.params.rotation = num(j, "rotation", 0.0f, -360.0f, 360.0f);
    out.params.blendSharpness = num(j, "blend_sharpness", 4.0f, 1.0f, 16.0f);
    out.heightStrength = num(j, "height_strength", 2.0f, 0.0f, 32.0f);
    const Json& green = j["normal_green"];
    if (green.isString()) {
        const std::string g = lowerKey(green.asString());
        if (g == "down" || g == "dx" || g == "directx") out.normalGreenDown = true;
        else if (g == "up" || g == "gl" || g == "opengl") out.normalGreenDown = false;
        else {
            error = "normal_green must be \"up\" or \"down\"";
            return false;
        }
    }
    out.base = BrushMaterial();
    out.base.channels = ~0u;
    const Json& base = j["base"];
    if (base.isObject()) {
        BrushMaterial& m = out.base;
        glm::vec3 v;
        if (readVec3(base["color"], v)) m.color = srgbToLinear(glm::clamp(v, 0.0f, 1.0f));
        m.roughness = num(base, "roughness", m.roughness, 0.0f, 1.0f);
        m.metallic = num(base, "metallic", m.metallic, 0.0f, 1.0f);
        m.height = num(base, "height", m.height, 0.0f, 1.0f);
        m.ao = num(base, "ao", m.ao, 0.0f, 1.0f);
        if (readVec3(base["emissive"], v)) m.emissive = srgbToLinear(glm::clamp(v, 0.0f, 1.0f));
        m.opacity = num(base, "opacity", m.opacity, 0.0f, 1.0f);
    }
    if (out.imageCount() == 0 && !base.isObject()) {
        error = "The material set has no images and no base values";
        return false;
    }
    return true;
}

bool parseMaterialSet(const std::string& text, const std::string& folder, MaterialSet& out, std::string& error) {
    Json j;
    if (!Json::parseStrict(text, j, error)) return false;
    if (!j.isObject() || j["format"].asString() != "sculptforge-material-recipe") {
        error = "Not a SculptForge material file";
        return false;
    }
    const double version = j["version"].asNumber(0);
    if (version > kMaterialSetVersion) {
        error = "The material is from a newer SculptForge";
        return false;
    }
    if (!j["set"].isObject()) {
        error = version < 2 ? "This material is a Fill-layer recipe (Material Recipes), not a texture set"
                            : "The material file has no \"set\"";
        return false;
    }
    MaterialSet set;
    set.name = j["name"].isString() ? j["name"].asString() : std::string("Material");
    cutUtf8(set.name, 80);
    set.id = j["id"].isString() ? lowerKey(j["id"].asString()) : lowerKey(set.name);
    if (!validId(set.id)) {
        error = "The material's id must be letters, digits and underscores";
        return false;
    }
    set.description = j["description"].isString() ? j["description"].asString() : std::string();
    set.source = j["source"].isString() ? j["source"].asString() : std::string();
    set.license = j["license"].isString() ? j["license"].asString() : std::string();
    for (std::string* s : {&set.description, &set.source, &set.license})
        cutUtf8(*s, 400);
    if (!materialSetFromJson(j["set"], set, error)) return false;
    set.folder = folder;
    out = std::move(set);
    return true;
}

std::string materialSetText(const MaterialSet& set) {
    Json j = Json::object();
    j.set("format", "sculptforge-material-recipe");
    j.set("version", kMaterialSetVersion);
    j.set("id", set.id);
    j.set("name", set.name);
    if (!set.description.empty()) j.set("description", set.description);
    if (!set.source.empty()) j.set("source", set.source);
    if (!set.license.empty()) j.set("license", set.license);
    j.set("set", materialSetJson(set));
    return j.dump(true);
}

// ---------------------------------------------------------------------------
// Library
// ---------------------------------------------------------------------------

std::string materialLibraryDir() { return appDataDir() + "/materials"; }

const std::vector<MaterialSet>& materialSets() {
    if (!scanned()) {
        addBundledMaterialSets();
        scanLibrary();
    }
    return allSets();
}

void refreshMaterialSets() {
    if (!scanned()) addBundledMaterialSets();
    scanLibrary();
}

const MaterialSet* findMaterialSet(const std::string& text) {
    const std::string s = lowerKey(text);
    if (s.empty()) return nullptr;
    for (const MaterialSet& m : materialSets())
        if (s == m.id || s == lowerKey(m.name)) return &m;
    return nullptr;
}

bool addBuiltinMaterialSet(const unsigned char* recipe, unsigned long long recipeSize, std::span<const EmbeddedFile> files,
                           std::string& error) {
    if (!recipe || recipeSize == 0 || recipeSize > (1u << 20)) {
        error = "Bad built-in material set";
        return false;
    }
    MaterialSet set;
    if (!parseMaterialSet(std::string(reinterpret_cast<const char*>(recipe), size_t(recipeSize)), "", set, error)) return false;
    for (int c = 0; c < kChannelCount; ++c) {
        MaterialSetImage& img = set.images[size_t(c)];
        if (img.file.empty()) continue;
        const auto it = std::find_if(files.begin(), files.end(), [&](const EmbeddedFile& f) { return f.name && img.file == f.name; });
        if (it == files.end() || !it->data || it->size == 0) {
            error = "Built-in set " + set.id + " names a missing image: " + img.file;
            return false;
        }
        img.data = it->data;
        img.size = size_t(it->size);
    }
    set.builtin = true;
    std::vector<MaterialSet>& list = builtins();
    for (MaterialSet& b : list)
        if (b.id == set.id) {
            b = std::move(set);
            if (scanned()) scanLibrary();
            return true;
        }
    list.push_back(std::move(set));
    if (scanned()) scanLibrary();
    return true;
}

bool removeMaterialSet(const std::string& id, std::string& error) {
    const MaterialSet* set = findMaterialSet(id);
    if (!set) {
        error = "Unknown material set '" + id + "'";
        return false;
    }
    if (set->builtin) {
        error = set->name + " is a built-in set";
        return false;
    }
    const std::string folder = set->folder, setId = set->id;
    std::error_code cec;
    const fs::path lib = fs::weakly_canonical(utf8Path(materialLibraryDir()), cec);
    const fs::path target = fs::weakly_canonical(utf8Path(folder), cec);
    // Only a folder directly inside the library goes: nothing a stray recipe could point elsewhere.
    if (target.parent_path() != lib || pathString(target.filename()) != setId) {
        error = "The set's folder is not in the material library";
        return false;
    }
    std::error_code ec;
    fs::remove_all(target, ec);
    if (ec) {
        error = "Cannot remove " + folder + ": " + ec.message();
        return false;
    }
    forgetMaterialSetPlanes(setId);
    scanLibrary();
    return true;
}

std::string uniqueMaterialSetId(const std::string& name) {
    std::string id;
    bool sep = false;
    for (char ch : name) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (std::isalnum(c) && c < 128) {
            id += char(std::tolower(c));
            sep = false;
        } else if (!id.empty() && !sep) {
            id += '_';
            sep = true;
        }
    }
    while (!id.empty() && id.back() == '_') id.pop_back();
    if (id.empty()) id = "material";
    if (id.size() > 48) id.resize(48);
    const std::vector<MaterialSet>& all = materialSets();
    const auto taken = [&](const std::string& s) {
        if (std::any_of(all.begin(), all.end(), [&](const MaterialSet& m) { return m.id == s; })) return true;
        std::error_code ec;
        return fs::exists(utf8Path(materialLibraryDir() + "/" + s), ec);
    };
    std::string candidate = id;
    for (int n = 2; taken(candidate) && n < 1000; ++n) candidate = id + "_" + std::to_string(n);
    return candidate;
}

// ---------------------------------------------------------------------------
// Decoded images
// ---------------------------------------------------------------------------

float MaterialImage::at(int x, int y, int c) const {
    if (empty() || c < 0 || c >= components) return 0.0f;
    x = ((x % width) + width) % width;
    y = ((y % height) + height) % height;
    const size_t i = (size_t(y) * size_t(width) + size_t(x)) * size_t(components) + size_t(c);
    if (bits == 16) return float(reinterpret_cast<const uint16_t*>(bytes.data())[i]) / 65535.0f;
    return float(bytes[i]) / 255.0f;
}

float MaterialImage::sample(float u, float v, int c) const {
    if (empty()) return 0.0f;
    const float fx = wrapTile(u) * float(width) - 0.5f, fy = wrapTile(v) * float(height) - 0.5f;
    const float flx = std::floor(fx), fly = std::floor(fy);
    const int x0 = int(flx), y0 = int(fly);
    const float tx = fx - flx, ty = fy - fly;
    const float a = at(x0, y0, c), b = at(x0 + 1, y0, c), d = at(x0, y0 + 1, c), e = at(x0 + 1, y0 + 1, c);
    return (a * (1 - tx) + b * tx) * (1 - ty) + (d * (1 - tx) + e * tx) * ty;
}

bool decodeMaterialImage(const uint8_t* bytes, size_t size, bool wantHeight, int64_t& budget, MaterialImage& out,
                         std::string& error) {
    out = MaterialImage();
    static const uint8_t kPngSignature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (!bytes || size < 8 || std::memcmp(bytes, kPngSignature, 8) != 0) {
        error = "Not a PNG file (material sets take PNG images, 8 or 16 bit)";
        return false;
    }
    if (size > size_t(1) << 30) {
        error = "The PNG file is larger than 1 GB";
        return false;
    }
    int w = 0, h = 0;
    if (!Image::dimensions(bytes, size, w, h) || w <= 0 || h <= 0) {
        error = "The PNG header is malformed";
        return false;
    }
    if (w > kMaterialSetMaxSide || h > kMaterialSetMaxSide) {
        error = "The image is " + std::to_string(w) + " x " + std::to_string(h) + " px; material images are at most " +
                std::to_string(kMaterialSetMaxSide) + " px a side";
        return false;
    }
    // What decoding costs: the decoder hands back 4 components (8 or 16 bit) whatever the file holds.
    const int64_t decoded = int64_t(w) * int64_t(h) * 4 * (wantHeight ? 2 : 1);
    if (decoded > budget) {
        error = "The set's images decode to more than " + std::to_string(kMaterialSetMaxDecodedBytes >> 20) + " MB together";
        return false;
    }
    if (wantHeight) {
        int ww = 0, hh = 0, n = 0;
        std::vector<uint16_t> px;
        if (!decodePng16(bytes, size, ww, hh, n, px, error, 1)) return false;
        if (ww != w || hh != h || px.size() != size_t(w) * size_t(h)) {
            error = "The PNG header does not match its pixels";
            return false;
        }
        out.width = w, out.height = h, out.components = 1, out.bits = 16;
        out.bytes.resize(px.size() * 2);
        std::memcpy(out.bytes.data(), px.data(), out.bytes.size());
    } else {
        Image img;
        if (!Image::decode(bytes, size, img, error)) return false;
        if (img.width != w || img.height != h || img.rgba.size() != size_t(w) * size_t(h) * 4) {
            error = "The PNG header does not match its pixels";
            return false;
        }
        out.width = w, out.height = h, out.components = 4, out.bits = 8;
        out.bytes = std::move(img.rgba);
    }
    budget -= decoded;
    return true;
}

bool loadMaterialImage(const MaterialSet& set, Channel c, int64_t& budget, MaterialImage& out, std::string& error) {
    const MaterialSetImage& img = set.images[size_t(c)];
    if (!img.present()) {
        error = std::string("The set has no ") + channelFormat(c).label + " image";
        return false;
    }
    const bool height = c == Channel::Height;
    if (img.data && img.size) return decodeMaterialImage(img.data, img.size, height, budget, out, error);
    if (!validImageName(img.file) || set.folder.empty()) {
        error = "The set's " + std::string(channelFormat(c).label) + " image has no file";
        return false;
    }
    std::vector<uint8_t> bytes;
    if (!readFile(set.folder + "/" + img.file, bytes, error, size_t(1) << 30)) return false;
    if (!decodeMaterialImage(bytes.data(), bytes.size(), height, budget, out, error)) {
        error = img.file + ": " + error;
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Planes
// ---------------------------------------------------------------------------

glm::vec4 MaterialSetPlanes::texel(const std::vector<uint8_t>& plane, int x, int y) const {
    if (plane.empty() || width <= 0 || height <= 0) return glm::vec4(0.0f);
    x = ((x % width) + width) % width;
    y = ((y % height) + height) % height;
    const uint8_t* p = &plane[(size_t(y) * size_t(width) + size_t(x)) * 4];
    return glm::vec4(p[0], p[1], p[2], p[3]) / 255.0f;
}

glm::vec4 MaterialSetPlanes::sample(const std::vector<uint8_t>& plane, float u, float v) const {
    if (plane.empty() || width <= 0) return glm::vec4(0.0f);
    const float fx = wrapTile(u) * float(width) - 0.5f, fy = wrapTile(v) * float(height) - 0.5f;
    const float flx = std::floor(fx), fly = std::floor(fy);
    const int x0 = int(flx), y0 = int(fly);
    const float tx = fx - flx, ty = fy - fly;
    return (texel(plane, x0, y0) * (1 - tx) + texel(plane, x0 + 1, y0) * tx) * (1 - ty) +
           (texel(plane, x0, y0 + 1) * (1 - tx) + texel(plane, x0 + 1, y0 + 1) * tx) * ty;
}

bool packMaterialSetPlanes(const MaterialSet& set, MaterialSetPlanes& out, std::string& error) {
    out = MaterialSetPlanes();
    int64_t budget = kMaterialSetMaxDecodedBytes;
    std::array<MaterialImage, kChannelCount> img;
    int w = 1, h = 1;
    for (int c = 0; c < kChannelCount; ++c) {
        if (!set.hasImage(Channel(c))) continue;
        if (!loadMaterialImage(set, Channel(c), budget, img[size_t(c)], error)) return false;
        w = std::max(w, img[size_t(c)].width);
        h = std::max(h, img[size_t(c)].height);
    }
    const int64_t planeBytes = int64_t(w) * int64_t(h) * 4;
    if (planeBytes * 4 > kMaterialSetMaxDecodedBytes) {
        error = "The set's images are too large to pack";
        return false;
    }
    out.width = w, out.height = h;
    const BrushMaterial& base = set.base;
    const bool emissive = set.hasImage(Channel::Emissive) || glm::length(base.emissive) > 1e-4f;
    out.color.resize(size_t(planeBytes));
    out.orm.resize(size_t(planeBytes));
    out.normal.resize(size_t(planeBytes));
    if (emissive) out.emissive.resize(size_t(planeBytes));
    const auto& color = img[size_t(Channel::BaseColor)];
    const auto& rough = img[size_t(Channel::Roughness)];
    const auto& metal = img[size_t(Channel::Metallic)];
    const auto& normal = img[size_t(Channel::Normal)];
    const auto& height = img[size_t(Channel::Height)];
    const auto& ao = img[size_t(Channel::AO)];
    const auto& emis = img[size_t(Channel::Emissive)];
    const auto& opac = img[size_t(Channel::Opacity)];
    const std::array<float, 4> baseColor = base.encoded(Channel::BaseColor), baseEmissive = base.encoded(Channel::Emissive);
    const auto to8 = [](float v) { return uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
    // Each image is read at this plane's texel centres (bilinear when its size differs; exact when it is the same). The
    // planes' rows run bottom-up (row 0 = v 0, as the GPU reads them) while the files' run top-down: the image's top is
    // the plane's last row, so the image stands upright along +v and a normal map's green points the way its slope does.
    const auto fetch = [&](const MaterialImage& m, int x, int y, int c) {
        if (m.width == w && m.height == h) return m.at(x, h - 1 - y, c);
        return m.sample((float(x) + 0.5f) / float(w), (float(h - 1 - y) + 0.5f) / float(h), c);
    };
    // The height's slope as a tangent-space normal (as heightNormalAt: central differences, `strength` height units per texel).
    const auto heightNormal = [&](int x, int y) {
        if (height.empty() || set.heightStrength <= 0.0f) return glm::vec3(0, 0, 1);
        const float dx = (fetch(height, x + 1, y, 0) - fetch(height, x - 1, y, 0)) * 0.5f * set.heightStrength;
        const float dy = (fetch(height, x, y + 1, 0) - fetch(height, x, y - 1, 0)) * 0.5f * set.heightStrength;
        return glm::normalize(glm::vec3(-dx, -dy, 1.0f));
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = (size_t(y) * size_t(w) + size_t(x)) * 4;
            // Colour: sRGB as stored.
            for (int c = 0; c < 3; ++c) out.color[i + size_t(c)] = color.empty() ? to8(baseColor[size_t(c)]) : to8(fetch(color, x, y, c));
            out.color[i + 3] = 255;
            out.orm[i + 0] = ao.empty() ? to8(base.ao) : to8(fetch(ao, x, y, 0));
            out.orm[i + 1] = rough.empty() ? to8(base.roughness) : to8(fetch(rough, x, y, 0));
            out.orm[i + 2] = metal.empty() ? to8(base.metallic) : to8(fetch(metal, x, y, 0));
            out.orm[i + 3] = opac.empty() ? to8(base.opacity) : to8(fetch(opac, x, y, 0));
            glm::vec3 n(0, 0, 1);
            if (!normal.empty()) {
                n = glm::vec3(fetch(normal, x, y, 0), fetch(normal, x, y, 1), fetch(normal, x, y, 2)) * 2.0f - 1.0f;
                if (set.normalGreenDown) n.y = -n.y;
                const float len = glm::length(n);
                n = len > 1e-6f ? n / len : glm::vec3(0, 0, 1);
            }
            if (!height.empty()) n = normalCombine(n, heightNormal(x, y));
            for (int c = 0; c < 3; ++c) out.normal[i + size_t(c)] = to8(n[c] * 0.5f + 0.5f);
            out.normal[i + 3] = 255;
            if (emissive) {
                for (int c = 0; c < 3; ++c)
                    out.emissive[i + size_t(c)] = emis.empty() ? to8(baseEmissive[size_t(c)]) : to8(fetch(emis, x, y, c));
                out.emissive[i + 3] = 255;
            }
        }
    out.serial = ++planesSerial();
    return true;
}

namespace {
struct CacheEntry {
    std::shared_ptr<const MaterialSetPlanes> planes;
    uint64_t lastUse = 0, frame = 0;
};
std::map<std::string, CacheEntry>& planesCache() {
    static std::map<std::string, CacheEntry> c;
    return c;
}
std::map<std::string, std::string>& planesFailed() { // id -> why
    static std::map<std::string, std::string> f;
    return f;
}
struct Decoded {
    std::shared_ptr<const MaterialSetPlanes> planes;
    std::string error;
};
struct Pending { // the one set being decoded off the main thread
    std::string id;
    std::future<Decoded> result;
};
Pending& pendingPlanes() {
    static Pending p;
    return p;
}
uint64_t cacheClock = 0, cacheFrame = 0, cacheDecodes = 0;
size_t cacheBudget = kMaterialSetCacheBytes;
void (*planesReady)() = nullptr;

Decoded decodeSet(const MaterialSet& set) {
    Decoded d;
    auto planes = std::make_shared<MaterialSetPlanes>();
    if (packMaterialSetPlanes(set, *planes, d.error)) d.planes = std::move(planes);
    return d;
}

std::shared_ptr<const MaterialSetPlanes> keepPlanes(const std::string& id, Decoded d, std::string& error) {
    ++cacheDecodes;
    if (!d.planes) {
        error = d.error;
        planesFailed()[id] = std::move(d.error);
        return nullptr;
    }
    // Room for it: the least recently used sets leave until the budget holds, but none that is on screen.
    auto& cache = planesCache();
    while (materialSetCacheBytes() + d.planes->bytes() > cacheBudget) {
        auto oldest = cache.end();
        for (auto it = cache.begin(); it != cache.end(); ++it) {
            const bool onScreen = cacheFrame > 0 && it->second.frame + 1 >= cacheFrame;
            if (!onScreen && (oldest == cache.end() || it->second.lastUse < oldest->second.lastUse)) oldest = it;
        }
        if (oldest == cache.end()) break;
        cache.erase(oldest);
    }
    cache[id] = {d.planes, ++cacheClock, cacheFrame};
    return d.planes;
}

// The images' texels together, from their headers alone.
int64_t setTexels(const MaterialSet& set) {
    int64_t n = 0;
    for (const MaterialSetImage& img : set.images) {
        int w = 0, h = 0;
        if (img.data && img.size) {
            if (Image::dimensions(img.data, img.size, w, h)) n += int64_t(w) * h;
        } else if (!img.file.empty() && validImageName(img.file) && !set.folder.empty()) {
            unsigned char head[24] = {}; // (a PNG's width and height: big-endian at 16 and 20, in its IHDR)
            std::ifstream f(utf8Path(set.folder + "/" + img.file), std::ios::binary);
            f.read(reinterpret_cast<char*>(head), sizeof head);
            const auto be = [&](int at) {
                return int64_t(head[at]) << 24 | int64_t(head[at + 1]) << 16 | int64_t(head[at + 2]) << 8 | head[at + 3];
            };
            if (f && be(16) <= kMaterialSetMaxSide && be(20) <= kMaterialSetMaxSide) n += be(16) * be(20);
        }
    }
    return n;
}

std::shared_ptr<const MaterialSetPlanes> cachedPlanes(const std::string& id, bool* loading, std::string& error) {
    auto& cache = planesCache();
    if (const auto it = cache.find(id); it != cache.end()) {
        it->second.lastUse = ++cacheClock;
        it->second.frame = cacheFrame;
        return it->second.planes;
    }
    if (const auto it = planesFailed().find(id); it != planesFailed().end()) {
        error = it->second;
        return nullptr;
    }
    Pending& p = pendingPlanes();
    if (p.result.valid() && p.id == id) {
        if (loading && p.result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            *loading = true;
            return nullptr;
        }
        return keepPlanes(id, p.result.get(), error);
    }
    const MaterialSet* set = findMaterialSet(id);
    if (!set) {
        error = "Unknown material set '" + id + "'";
        return nullptr;
    }
    if (loading && setTexels(*set) > kMaterialSetInlineTexels) {
        if (p.result.valid()) { // another one is being decoded: its turn first (a finished one nobody wears now is kept)
            if (p.result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                *loading = true;
                return nullptr;
            }
            std::string other;
            keepPlanes(p.id, p.result.get(), other);
        }
        p.id = id;
        p.result = std::async(std::launch::async, [copy = *set, ready = planesReady] {
            Decoded d = decodeSet(copy);
            if (ready) ready();
            return d;
        });
        *loading = true;
        return nullptr;
    }
    return keepPlanes(set->id, decodeSet(*set), error);
}
} // namespace

std::shared_ptr<const MaterialSetPlanes> materialSetPlanes(const std::string& id, std::string& error) {
    return cachedPlanes(id, nullptr, error);
}

std::shared_ptr<const MaterialSetPlanes> materialSetPlanesForView(const std::string& id, bool& loading, std::string& error) {
    loading = false;
    return cachedPlanes(id, &loading, error);
}

void setMaterialSetReadyCallback(void (*ready)()) { planesReady = ready; }
void beginMaterialSetFrame() { ++cacheFrame; }
bool materialSetCacheOverBudget() { return materialSetCacheBytes() > cacheBudget; }
uint64_t materialSetDecodes() { return cacheDecodes; }
void setMaterialSetCacheBudget(size_t bytes) { cacheBudget = bytes; }

void forgetMaterialSetPlanes(const std::string& id) {
    Pending& p = pendingPlanes();
    if (p.result.valid() && (id.empty() || p.id == id)) p.result.get(); // (waits: the set it reads is changing)
    if (id.empty()) {
        planesCache().clear();
        planesFailed().clear();
    } else {
        planesCache().erase(id);
        planesFailed().erase(id);
    }
}

size_t materialSetCacheBytes() {
    size_t n = 0;
    for (const auto& [id, e] : planesCache()) n += e.planes ? e.planes->bytes() : 0;
    return n;
}

} // namespace sf
