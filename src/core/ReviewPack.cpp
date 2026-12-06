// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ReviewPack.h"

#include "core/BVH.h"
#include "core/Decimate.h"
#include "core/Document.h"
#include "core/Json.h"
#include "core/OpControl.h"
#include "core/Parts.h"
#include "core/Sha256.h"
#include "core/ThreadPool.h"
#include "core/Units.h"
#include "core/Utf8Path.h"
#include "core/Project.h"
#include "io/FbxIO.h"
#include "io/GltfIO.h"
#include "io/ObjIO.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <sstream>

// The viewer page (assets/review/: one HTML template, its style and its script), embedded by cmake/EmbedFile.cmake.
namespace sf::assets {
extern const unsigned char reviewViewerHtml[];
extern const unsigned long long reviewViewerHtml_size;
extern const unsigned char reviewViewerCss[];
extern const unsigned long long reviewViewerCss_size;
extern const unsigned char reviewViewerJs[];
extern const unsigned long long reviewViewerJs_size;
} // namespace sf::assets

namespace sf {
namespace {

namespace fs = std::filesystem;

std::string asset(const unsigned char* data, unsigned long long size) { return std::string(reinterpret_cast<const char*>(data), size_t(size)); }
std::string viewerHtml() { return asset(assets::reviewViewerHtml, assets::reviewViewerHtml_size); }
std::string viewerCss() { return asset(assets::reviewViewerCss, assets::reviewViewerCss_size); }
std::string viewerJs() { return asset(assets::reviewViewerJs, assets::reviewViewerJs_size); }

std::string base64(const void* data, size_t size) {
    static const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const auto* p = static_cast<const uint8_t*>(data);
    std::string out;
    out.reserve((size + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 2 < size; i += 3) {
        const uint32_t v = uint32_t(p[i]) << 16 | uint32_t(p[i + 1]) << 8 | p[i + 2];
        out += abc[v >> 18];
        out += abc[(v >> 12) & 63];
        out += abc[(v >> 6) & 63];
        out += abc[v & 63];
    }
    if (i < size) {
        const uint32_t v = uint32_t(p[i]) << 16 | (i + 1 < size ? uint32_t(p[i + 1]) << 8 : 0u);
        out += abc[v >> 18];
        out += abc[(v >> 12) & 63];
        out += i + 1 < size ? abc[(v >> 6) & 63] : '=';
        out += '=';
    }
    return out;
}

// CSP source for inline text: 'sha256-<base64 of the digest>'.
std::string cspHash(const std::string& text) {
    const std::string hex = sha256Hex(text);
    uint8_t raw[32];
    for (size_t i = 0; i < 32; ++i) raw[i] = uint8_t(std::stoi(hex.substr(i * 2, 2), nullptr, 16));
    return "'sha256-" + base64(raw, 32) + "'";
}

std::string htmlEscape(const std::string& s) {
    std::string out;
    for (const char c : s) {
        switch (c) {
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '&': out += "&amp;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&#39;"; break;
        default: out += c;
        }
    }
    return out;
}

// JSON text that is safe inside <script type="application/json">: these characters only occur inside strings,
// where \u escapes mean the same to JSON.parse.
std::string scriptSafeJson(const std::string& json) {
    std::string out;
    out.reserve(json.size());
    for (size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '<') out += "\\u003c";
        else if (c == '>') out += "\\u003e";
        else if (c == '&') out += "\\u0026";
        else if (c == '\xE2' && i + 2 < json.size() && json[i + 1] == '\x80' && (json[i + 2] == '\xA8' || json[i + 2] == '\xA9')) {
            out += json[i + 2] == '\xA8' ? "\\u2028" : "\\u2029";
            i += 2;
        } else out += c;
    }
    return out;
}

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    for (size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
}

std::string utcNow() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

std::string randomId() {
    std::random_device rd;
    std::string id;
    static const char* hex = "0123456789abcdef";
    for (int i = 0; i < 8; ++i) {
        const uint32_t v = rd();
        for (int k = 0; k < 4; ++k) id += hex[(v >> (k * 4)) & 15];
    }
    return id;
}

bool writeText(const fs::path& path, const std::string& text, std::string& error) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f || !f.write(text.data(), std::streamsize(text.size())) || !f.flush()) {
        error = "Can't write " + pathToUtf8(path.filename());
        return false;
    }
    return true;
}

std::string readBytes(const fs::path& path) {
    std::ifstream f(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// The page's mesh of one Part: positions and triangles only (no UVs, layers or textures), so a reader of
// model_preview.glb gets the same vertices in the same order.
Mesh previewMesh(const Mesh& src, size_t target) {
    Mesh lod = src.triangleCount() > target ? decimate(src, target) : src;
    Mesh m;
    m.positions = lod.positions;
    m.triangles = lod.triangles;
    if (lod.colors.size() == lod.positions.size()) m.colors = lod.colors; // vertex paint: the page shows it
    m.rebuildTopology();
    m.recomputeAllNormals();
    return m;
}

// Ambient occlusion per vertex of a preview, 0-255 (255 = open sky): cosine-weighted rays over the normal's
// hemisphere against the preview itself, out to a quarter of its size. Baked here so a phone only reads it.
std::string bakeOcclusion(const Mesh& m) {
    const size_t n = m.vertexCount();
    std::string ao(n, char(255));
    if (!n || !m.triangleCount() || m.normals.size() != n) return ao;
    BVH bvh;
    bvh.build(m);
    const AABB box = m.bounds();
    const float reach = 0.25f * glm::length(box.max - box.min), lift = 1e-4f * glm::length(box.max - box.min);
    constexpr int kRays = 24;
    glm::vec3 dirs[kRays]; // a fixed spiral over the hemisphere around +Z, cosine-weighted
    for (int i = 0; i < kRays; ++i) {
        const float u = (float(i) + 0.5f) / float(kRays), r = std::sqrt(u), a = float(i) * 2.39996323f;
        dirs[i] = glm::vec3(r * std::cos(a), r * std::sin(a), std::sqrt(std::max(0.0f, 1.0f - u)));
    }
    poolFor(n, [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            const glm::vec3 nrm = m.normals[v];
            if (!(glm::length(nrm) > 0.5f)) continue;
            const glm::vec3 t = glm::normalize(std::abs(nrm.x) < 0.9f ? glm::cross(nrm, glm::vec3(1, 0, 0)) : glm::cross(nrm, glm::vec3(0, 1, 0)));
            const glm::vec3 bt = glm::cross(nrm, t);
            const glm::vec3 o = m.positions[v] + nrm * lift;
            float open = 0.0f;
            for (const glm::vec3& d : dirs) {
                RayHit hit;
                const glm::vec3 w = t * d.x + bt * d.y + nrm * d.z;
                open += !bvh.raycast(m, o, w, hit) || hit.t > reach ? 1.0f : std::min(1.0f, hit.t / reach) * 0.6f;
            }
            ao[v] = char(uint8_t(std::clamp(open / float(kRays), 0.0f, 1.0f) * 255.0f + 0.5f));
        }
    }, 256);
    return ao;
}

// The page's encoding of a model: per Part its name, counts, and positions / triangles as base64 little-endian.
Json partsJson(const std::vector<std::string>& names, const std::vector<Mesh>& meshes, const std::vector<size_t>& sourceTris) {
    static_assert(sizeof(glm::vec3) == 12 && sizeof(glm::uvec3) == 12);
    Json parts = Json::array();
    for (size_t k = 0; k < meshes.size(); ++k) {
        const Mesh& m = meshes[k];
        Json p = Json::object();
        p.set("name", names[k]);
        p.set("vertices", double(m.vertexCount()));
        p.set("triangles", double(m.triangleCount()));
        p.set("sourceTriangles", double(sourceTris[k]));
        p.set("positions", base64(m.positions.data(), m.positions.size() * sizeof(glm::vec3)));
        p.set("indices", base64(m.triangles.data(), m.triangles.size() * sizeof(glm::uvec3)));
        const std::string ao = bakeOcclusion(m);
        p.set("ao", base64(ao.data(), ao.size()));
        if (m.colors.size() == m.positions.size()) { // painted: 8-bit sRGB per vertex
            std::string rgb(m.colors.size() * 3, '\0');
            for (size_t v = 0; v < m.colors.size(); ++v)
                for (int c = 0; c < 3; ++c)
                    rgb[v * 3 + size_t(c)] = char(uint8_t(std::clamp(m.colors[v][c], 0.0f, 1.0f) * 255.0f + 0.5f));
            p.set("colors", base64(rgb.data(), rgb.size()));
        }
        parts.push(std::move(p));
    }
    return parts;
}

// An earlier version for the before / after wipe, decimated to `budget` triangles in all.
bool loadCompare(const std::string& path, size_t budget, Json& out, std::string& error) {
    std::string ext = extensionUtf8(path);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    std::vector<MeshObject> objs;
    if (ext == ".glb" || ext == ".gltf") {
        if (!loadGltf(path, objs, error)) return false;
    } else if (ext == ".obj") {
        if (!loadObj(path, objs, error)) return false;
    } else if (ext == ".fbx") {
        if (!loadFbx(path, objs, error)) return false;
    } else if (ext == ".sfproj") {
        Document earlier;
        if (!loadProject(path, earlier, error)) return false;
        for (const auto& o : visiblePartObjects(earlier)) objs.push_back({o.name, *o.mesh});
    } else {
        error = "Before / after takes a .glb, .gltf, .obj, .fbx or .sfproj file";
        return false;
    }
    size_t total = 0;
    for (const auto& o : objs) total += o.mesh.triangleCount();
    if (total == 0) {
        error = "The earlier version has no triangles";
        return false;
    }
    std::vector<std::string> names;
    std::vector<Mesh> meshes;
    std::vector<size_t> source;
    for (const auto& o : objs) {
        if (!o.mesh.triangleCount()) continue;
        const size_t share = std::max<size_t>(64, size_t(double(budget) * double(o.mesh.triangleCount()) / double(total)));
        names.push_back(o.name);
        meshes.push_back(previewMesh(o.mesh, share));
        source.push_back(o.mesh.triangleCount());
        if (opCancelled()) {
            error = "Forge Notes cancelled; nothing was written";
            return false;
        }
    }
    out = Json::object();
    out.set("parts", partsJson(names, meshes, source));
    return true;
}

} // namespace

std::string reviewPageCsp() {
    return "default-src 'none'; script-src " + cspHash(viewerJs()) + "; style-src " + cspHash(viewerCss()) +
           "; img-src data: blob:; connect-src 'none'; base-uri 'none'; form-action 'none'";
}

std::string reviewPageHtml(const std::string& title, const std::string& dataJson) {
    std::string page = viewerHtml();
    // Placeholders are filled in an order where no inserted text can hold a later placeholder: data last.
    const std::string data = scriptSafeJson(dataJson);
    const size_t at = page.find("{{DATA}}");
    std::string head = page.substr(0, at == std::string::npos ? page.size() : at);
    std::string tail = at == std::string::npos ? std::string() : page.substr(at + 8);
    for (std::string* part : {&head, &tail}) {
        replaceAll(*part, "{{CSP}}", reviewPageCsp());
        replaceAll(*part, "{{TITLE}}", htmlEscape(title));
        replaceAll(*part, "{{STYLE}}", viewerCss());
        replaceAll(*part, "{{SCRIPT}}", viewerJs());
    }
    return head + data + tail;
}

bool writeReviewPack(const Document& doc, const ReviewPackOptions& options, ReviewPackResult& result, std::string& error) {
    if (options.folder.empty()) {
        error = "No folder for Forge Notes";
        return false;
    }
    const auto objects = visiblePartObjects(doc, false, options.activeOnly);
    if (objects.empty()) {
        error = "Nothing visible to export";
        return false;
    }
    const fs::path folder = pathFromUtf8(options.folder);
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (!fs::is_directory(folder, ec)) {
        error = "Can't make the folder " + options.folder;
        return false;
    }
    const std::string title = options.title.empty() ? doc.assetName() : options.title;

    // The preview: each Part decimated to its share of the budget (500k at most: it runs on a reviewer's laptop).
    const size_t budget = std::clamp<size_t>(options.previewTriangles, 1000, 500000);
    size_t total = 0;
    for (const auto& o : objects) total += o.mesh->triangleCount();
    std::vector<Mesh> previews;
    previews.reserve(objects.size());
    for (size_t k = 0; k < objects.size(); ++k) {
        OpProgressWindow window(0.85f * float(k) / float(objects.size()), 0.85f / float(objects.size()));
        const size_t tris = objects[k].mesh->triangleCount();
        const size_t share = std::max<size_t>(64, size_t(double(budget) * double(tris) / double(std::max<size_t>(total, 1))));
        previews.push_back(previewMesh(*objects[k].mesh, share));
        if (opCancelled()) {
            error = "Forge Notes cancelled; nothing was written";
            return false;
        }
    }
    Json compare; // null: no before / after
    if (!options.comparePath.empty()) {
        OpProgressWindow window(0.85f, 0.03f);
        if (!loadCompare(options.comparePath, std::max<size_t>(budget / 2, 1000), compare, error)) return false;
    }
    opProgress(0.88f, "Writing Forge Notes");

    std::vector<MeshObjectRef> previewRefs;
    for (size_t k = 0; k < objects.size(); ++k) previewRefs.push_back({objects[k].name, &previews[k]});
    if (!saveGlb(pathToUtf8(folder / "model_preview.glb"), previewRefs, title, error)) return false;
    if (options.fullModel) {
        // Placed copies with no AI tags or other metadata than the Parts' names.
        std::vector<MeshObjectRef> full;
        for (const auto& o : objects) full.push_back({o.name, o.mesh, o.transform});
        if (!saveGlb(pathToUtf8(folder / "model_full.glb"), full, title, error)) return false;
    } else {
        fs::remove(folder / "model_full.glb", ec); // an older pack's in the same folder would still ship
    }

    // Stills the app rendered into stills/ just before: embedded as data: URIs (the page can't load files).
    Json stills = Json::array();
    for (int i = 0; i < 64; ++i) {
        char name[32];
        std::snprintf(name, sizeof name, "turntable_%02d.jpg", i);
        const fs::path p = folder / "stills" / name;
        if (!fs::is_regular_file(p, ec)) break;
        const std::string jpg = readBytes(p);
        if (jpg.size() < 4 || jpg.size() > (8u << 20) || jpg.compare(0, 3, "\xFF\xD8\xFF", 3) != 0) break;
        stills.push(Json("data:image/jpeg;base64," + base64(jpg.data(), jpg.size())));
    }

    // scene.txt: what the page shows under Notes. Only the title, the date, the Parts and the artist's text.
    const std::string created = utcNow();
    std::ostringstream notes;
    notes << title << "\n" << created << "\n\n";
    size_t previewTris = 0;
    for (size_t k = 0; k < objects.size(); ++k) {
        notes << "- " << (objects[k].name.empty() ? "Part " + std::to_string(k + 1) : objects[k].name) << ": "
              << objects[k].mesh->triangleCount() << " triangles (preview " << previews[k].triangleCount() << ")\n";
        previewTris += previews[k].triangleCount();
    }
    if (!options.notes.empty()) notes << "\n" << options.notes << "\n";
    if (!writeText(folder / "scene.txt", notes.str(), error)) return false;

    Json data = Json::object();
    const std::string id = randomId();
    data.set("format", "sculptforge-forge-notes-pack");
    data.set("version", 1);
    data.set("id", id);
    data.set("title", title);
    data.set("created", created);
    data.set("notes", options.notes);
    data.set("artist", options.artist);
    if (!options.logoPath.empty()) {
        // Decoded and written again: only the pixels go into the page (no file metadata, no path).
        Image logo;
        std::vector<uint8_t> png;
        if (!Image::load(options.logoPath, logo, error)) return false;
        if (logo.width > 256 || logo.height > 256) logo = logo.downscaled(256);
        if (!logo.encodePng(png)) {
            error = "Can't use that logo image";
            return false;
        }
        data.set("logo", "data:image/png;base64," + base64(png.data(), png.size()));
    }
    data.set("unitsPerMetre", double(sceneUnitsPerMetre(doc)));
    data.set("full", options.fullModel);
    data.set("look", options.look.empty() ? std::string("clay") : options.look);
    std::vector<std::string> names;
    std::vector<size_t> source;
    for (const auto& o : objects) {
        names.push_back(o.name);
        source.push_back(o.mesh->triangleCount());
    }
    data.set("parts", partsJson(names, previews, source));
    if (!compare.isNull()) {
        compare.set("label", options.compareLabel.empty() ? std::string("Before") : options.compareLabel);
        data.set("before", std::move(compare));
    }
    data.set("stills", std::move(stills));

    const fs::path index = folder / "notes.html";
    const std::string page = reviewPageHtml(title, data.dump());
    if (!writeText(index, page, error)) return false;
    result.pageBytes = page.size();
    result.indexPath = pathToUtf8(index);
    result.packId = id;
    result.previewTriangles = previewTris;
    result.parts = objects.size();
    result.stills = data["stills"].size();
    return true;
}

} // namespace sf
