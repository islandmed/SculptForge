// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/LitSphere.h"

#include "core/LitMaterial.h"

#include "core/BrushLibrary.h"
#include "core/Image.h"
#include "core/Mesh.h"

#include "tinyexr.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace sf {

namespace {

const std::vector<LitMaterial>& styles() { return litMaterialPresets(); }
int styleCount() { return int(styles().size()); }

std::string squash(const std::string& s) {
    std::string out;
    for (unsigned char c : s)
        if (!std::isspace(c)) out += char(std::tolower(c));
    return out;
}

} // namespace

namespace {

// Custom Lit Spheres, after the built-ins. A deque: names handed out by lit sphereName stay valid as more are added.
std::deque<CustomLitSphere>& customs() {
    static std::deque<CustomLitSphere> list;
    return list;
}
uint64_t g_revision = 1;

uint64_t hashPixels(const std::vector<uint8_t>& rgba, int size) {
    uint64_t h = 0xcbf29ce484222325ull ^ uint64_t(size);
    for (uint8_t b : rgba) h = (h ^ b) * 0x100000001b3ull;
    return h;
}

namespace fs = std::filesystem;
fs::path utf8Path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string pathString(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}
std::string extensionOf(const std::string& path) {
    std::string e = pathString(utf8Path(path).extension());
    for (char& c : e) c = char(std::tolower(static_cast<unsigned char>(c)));
    return e;
}

// Top-down RGBA8 (sRGB) of any size -> the centred square, scaled down to kMaxLit SphereSide, rows bottom-up.
bool fromTopDown(const std::vector<uint8_t>& src, int w, int h, CustomLitSphere& out, std::string& error) {
    const int side = std::min(w, h);
    if (side < 16) {
        error = "The Lit Sphere image is too small (at least 16 x 16 pixels)";
        return false;
    }
    const int x0 = (w - side) / 2, y0 = (h - side) / 2;
    const int size = std::min(side, kMaxLitSphereSide);
    out.size = size;
    out.rgba.assign(size_t(size) * size_t(size) * 4, 255);
    const float scale = float(side) / float(size); // box filter when scaling down
    for (int j = 0; j < size; ++j)
        for (int i = 0; i < size; ++i) {
            const int sx0 = x0 + int(float(i) * scale), sx1 = std::max(sx0 + 1, x0 + int(float(i + 1) * scale));
            const int sy0 = y0 + int(float(j) * scale), sy1 = std::max(sy0 + 1, y0 + int(float(j + 1) * scale));
            uint32_t sum[3] = {0, 0, 0}, n = 0;
            for (int y = sy0; y < sy1; ++y)
                for (int x = sx0; x < sx1; ++x) {
                    const uint8_t* p = &src[(size_t(y) * size_t(w) + size_t(x)) * 4];
                    for (int k = 0; k < 3; ++k) sum[k] += p[k];
                    ++n;
                }
            uint8_t* d = &out.rgba[(size_t(size - 1 - j) * size_t(size) + size_t(i)) * 4]; // bottom-up
            for (int k = 0; k < 3; ++k) d[k] = uint8_t((sum[k] + n / 2) / n);
        }
    out.hash = hashPixels(out.rgba, size);
    return true;
}

} // namespace

int litsphereCount() { return styleCount() + int(customs().size()); }
int builtinLitSphereCount() { return styleCount(); }
bool isCustomLitSphere(int index) { return index >= styleCount() && index < litsphereCount(); }
bool isLitSphereListed(int index) {
    return (index >= 0 && index < styleCount()) || (isCustomLitSphere(index) && !customs()[size_t(index - styleCount())].removed);
}
const CustomLitSphere* customLitSphere(int index) { return isCustomLitSphere(index) ? &customs()[size_t(index - styleCount())] : nullptr; }
void clearCustomLitSpheres() {
    customs().clear();
    g_revision = 1;
}
uint64_t litsphereRevision() { return g_revision; }

std::string litsphereKey(int index) {
    if (const CustomLitSphere* c = customLitSphere(index)) {
        char hex[17];
        std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(c->hash));
        return c->name + "#" + hex;
    }
    return litsphereName(index);
}

int defaultLitSphere() {
    static const int index = findLitSphere("Soft Clay");
    return index;
}

int litsphereInListOrder(int k) {
    if (k < 0 || k >= litsphereCount()) return -1;
    if (k >= styleCount()) return k; // custom Lit Spheres after the built-ins, in the order they were added
    const int d = defaultLitSphere();
    return k == 0 ? d : k <= d ? k - 1 : k;
}

const char* litsphereName(int index) {
    if (const CustomLitSphere* c = customLitSphere(index)) return c->name.c_str();
    return index >= 0 && index < styleCount() ? styles()[size_t(index)].name : "";
}

LitSphereCavity litsphereCavity(int index) { return index >= 0 && index < styleCount() ? styles()[size_t(index)].cavity : LitSphereCavity{}; }

int findLitSphere(const std::string& name) {
    const std::string key = squash(name);
    for (int i = 0; i < litsphereCount(); ++i)
        if (isLitSphereListed(i) && squash(litsphereName(i)) == key) return i;
    return -1;
}

int findLitSphereByPath(const std::string& path) {
    for (size_t i = 0; i < customs().size(); ++i)
        if (!customs()[i].removed && !path.empty() && customs()[i].path == path) return styleCount() + int(i);
    return -1;
}

bool removeCustomLitSphere(int index) {
    if (!isCustomLitSphere(index) || customs()[size_t(index - styleCount())].removed) return false;
    customs()[size_t(index - styleCount())].removed = true;
    ++g_revision;
    return true;
}

bool checkLitSphereFileName(const std::string& name, std::string& error) {
    if (name.empty()) error = "The name is empty";
    else if (name.size() > 100) error = "The name is too long";
    else if (name[0] == '.') error = "The name can't start with a dot";
    else if (name.back() == '.' || name.back() == ' ' || name.front() == ' ') error = "The name can't start or end with a space or end with a dot";
    else if (name.find_first_of("/\\:*?\"<>|") != std::string::npos) error = "The name can't contain / \\ : * ? \" < > |";
    else if (std::any_of(name.begin(), name.end(), [](char c) { return static_cast<unsigned char>(c) < 32; }))
        error = "The name can't contain control characters";
    else return true;
    return false;
}

bool renameCustomLitSphere(int index, const std::string& name, std::string& error) {
    if (!isLitSphereListed(index) || !isCustomLitSphere(index)) {
        error = "Only your own Lit Spheres can be renamed";
        return false;
    }
    if (!checkLitSphereFileName(name, error)) return false;
    if (const int other = findLitSphere(name); other >= 0 && other != index) {
        error = std::string("There is already a Lit Sphere called ") + litsphereName(other);
        return false;
    }
    // A removed one with this name would come back over the renamed one if its file were loaded again: it keeps its
    // index under a name no list shows.
    for (size_t i = 0; i < customs().size(); ++i)
        if (customs()[i].removed && squash(customs()[i].name) == squash(name)) customs()[i].name += " (removed)";
    customs()[size_t(index - styleCount())].name = name;
    ++g_revision; // the lists and thumbnail keys show the name
    return true;
}

bool relocateCustomLitSphere(int index, const std::string& path, const std::string& group) {
    if (!isCustomLitSphere(index)) return false;
    CustomLitSphere& c = customs()[size_t(index - styleCount())];
    c.path = path;
    c.group = group;
    return true;
}

std::vector<std::string> litsphereGroups() {
    std::vector<std::string> groups;
    for (const CustomLitSphere& c : customs())
        if (!c.removed && !c.group.empty() &&
            std::none_of(groups.begin(), groups.end(), [&](const std::string& g) { return squash(g) == squash(c.group); }))
            groups.push_back(c.group);
    std::sort(groups.begin(), groups.end(), [](const std::string& a, const std::string& b) { return squash(a) < squash(b); });
    return groups;
}

int findLitSphereByHash(uint64_t hash) {
    for (size_t i = 0; i < customs().size(); ++i)
        if (!customs()[i].removed && customs()[i].hash == hash) return styleCount() + int(i);
    return -1;
}

bool isLitSphereFile(const std::string& path) {
    const std::string e = extensionOf(path);
    return e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".exr" || e == ".bmp" || e == ".tga" || e == ".hdr";
}

namespace { std::atomic<size_t> g_decodeCount{0}; }
size_t litSphereDecodeCount() { return g_decodeCount.load(std::memory_order_relaxed); }

bool decodeLitSphereImage(const unsigned char* bytes, size_t size, CustomLitSphere& out, std::string& error) {
    g_decodeCount.fetch_add(1, std::memory_order_relaxed);
    if (bytes && size > 0 && IsEXRFromMemory(bytes, size) == TINYEXR_SUCCESS) {
        float* rgba = nullptr;
        int w = 0, h = 0;
        const char* err = nullptr;
        if (LoadEXRFromMemory(&rgba, &w, &h, bytes, size, &err) != TINYEXR_SUCCESS) {
            error = std::string("Can't read the EXR: ") + (err ? err : "unknown error");
            if (err) FreeEXRErrorMessage(err);
            return false;
        }
        if (w <= 0 || h <= 0 || w > 16384 || h > 16384) {
            std::free(rgba);
            error = "The EXR is too big";
            return false;
        }
        // Linear light: clamp to 0..1 and encode as sRGB like the built-ins.
        std::vector<uint8_t> src(size_t(w) * size_t(h) * 4, 255);
        for (size_t i = 0; i < size_t(w) * size_t(h); ++i) {
            const glm::vec3 c = glm::clamp(linearToSrgb(glm::max(glm::vec3(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]),
                                                                 glm::vec3(0.0f))),
                                           0.0f, 1.0f);
            for (int k = 0; k < 3; ++k) src[i * 4 + size_t(k)] = uint8_t(std::lround(c[k] * 255.0f));
        }
        std::free(rgba);
        return fromTopDown(src, w, h, out, error);
    }
    Image img;
    if (!Image::decode(bytes, size, img, error)) return false;
    return fromTopDown(img.rgba, img.width, img.height, out, error);
}

bool isPngBytes(const unsigned char* bytes, size_t size) {
    static const unsigned char kMagic[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    return bytes && size > sizeof kMagic && std::equal(std::begin(kMagic), std::end(kMagic), bytes);
}

bool decodeLitSpherePng(const std::vector<uint8_t>& bytes, CustomLitSphere& out, std::string& error) {
    if (!isPngBytes(bytes.data(), bytes.size())) {
        error = "A project's Lit Sphere is a PNG";
        return false;
    }
    return decodeLitSphereImage(bytes.data(), bytes.size(), out, error);
}

bool readLitSphereImage(const std::string& path, CustomLitSphere& out, std::string& error) {
    std::ifstream f(utf8Path(path), std::ios::binary);
    if (!f) {
        error = "Can't open " + path;
        return false;
    }
    const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (bytes.size() > (size_t(256) << 20)) {
        error = path + " is too big for a Lit Sphere";
        return false;
    }
    if (!decodeLitSphereImage(bytes.data(), bytes.size(), out, error)) {
        error = path + ": " + error;
        return false;
    }
    out.name = pathString(utf8Path(path).stem());
    if (out.name.empty()) out.name = "Lit Sphere";
    out.path = path;
    return true;
}

bool encodeLitSpherePng(int index, std::vector<uint8_t>& png) {
    const CustomLitSphere* c = customLitSphere(index);
    if (!c) return false;
    Image img;
    img.width = img.height = c->size;
    img.rgba.resize(c->rgba.size());
    const size_t row = size_t(c->size) * 4;
    for (int y = 0; y < c->size; ++y) std::memcpy(&img.rgba[size_t(c->size - 1 - y) * row], &c->rgba[size_t(y) * row], row);
    return img.encodePng(png);
}

int addCustomLitSphere(CustomLitSphere m) {
    if (m.name.empty()) m.name = "Lit Sphere";
    if (m.hash == 0) m.hash = hashPixels(m.rgba, m.size);
    // A built-in's name stays the built-in's: the custom one becomes "Chrome 2".
    const std::string base = m.name;
    for (int n = 2; findLitSphere(m.name) >= 0 && findLitSphere(m.name) < styleCount(); ++n) m.name = base + " " + std::to_string(n);
    ++g_revision;
    m.removed = false;
    for (size_t i = 0; i < customs().size(); ++i) // the same name, listed or removed: replace it in place
        if (squash(customs()[i].name) == squash(m.name)) {
            customs()[i] = std::move(m);
            return styleCount() + int(i);
        }
    customs().push_back(std::move(m));
    return litsphereCount() - 1;
}

std::vector<std::string> loadLitSphereFolders(const std::vector<std::string>& dirs) {
    std::vector<std::string> messages;
    for (const std::string& dir : dirs) {
        std::vector<std::string> files;
        std::error_code ec;
        for (fs::directory_iterator it(utf8Path(dir), ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code fileEc;
            if (isLitSphereFile(pathString(it->path())) && it->is_regular_file(fileEc)) files.push_back(pathString(it->path()));
        }
        std::sort(files.begin(), files.end());
        for (const std::string& f : files) {
            CustomLitSphere m;
            std::string err;
            if (readLitSphereImage(f, m, err)) addCustomLitSphere(std::move(m));
            else messages.push_back("Skipped " + err);
        }
    }
    return messages;
}

std::vector<std::string> studioLitSphereDirs() {
    const char* v = std::getenv("SCULPTFORGE_LITSPHERE_PATH");
    return splitSearchPath(v ? v : "");
}

std::vector<uint8_t> generateLitSphere(int index, int size) {
    if (size <= 0) return {};
    if (const CustomLitSphere* c = customLitSphere(index)) { // nearest sample of its own pixels
        std::vector<uint8_t> rgba(size_t(size) * size_t(size) * 4);
        for (int j = 0; j < size; ++j)
            for (int i = 0; i < size; ++i) {
                const int si = std::min(c->size - 1, i * c->size / size), sj = std::min(c->size - 1, j * c->size / size);
                std::memcpy(&rgba[(size_t(j) * size_t(size) + size_t(i)) * 4], &c->rgba[(size_t(sj) * size_t(c->size) + size_t(si)) * 4], 4);
            }
        return rgba;
    }
    if (index < 0 || index >= styleCount()) return {};
    return generateLitMaterial(styles()[size_t(index)], size);
}

std::string litsphereAttachmentName(const std::string& name) {
    std::string safe;
    for (unsigned char c : name) safe += std::isalnum(c) || c == ' ' || c == '_' || c == '-' || c >= 0x80 ? char(c) : '_';
    return "litspheres/" + (safe.empty() ? std::string("LitSphere") : safe) + ".png";
}

const char* litsphereNote(int index) { return index >= 0 && index < styleCount() ? styles()[size_t(index)].note : ""; }

const char* litsphereFamily(int index) { return index >= 0 && index < styleCount() ? styles()[size_t(index)].family : ""; }

} // namespace sf
