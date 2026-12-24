// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Material sets (core/MaterialSet.h): the version 2 .sfmaterial file (round trip, version 1 recipes untouched, the
// errors an old reader and a new one give), the library folder (scan, planes packed from PNGs with the base values,
// DirectX normals flipped, height folded in), wearing a set on a Part (one undo step, saved in projects) and the
// triplanar reference (core/TextureProjection.h): seamless across the blend, the normal map reoriented per side.
#include "TestHarness.h"

#include "core/BakeImage.h"
#include "core/Commands.h"
#include "core/DataDir.h"
#include "core/Document.h"
#include "core/Image.h"
#include "core/Json.h"
#include "core/MaterialRecipe.h"
#include "core/MaterialSet.h"
#include "core/LayerStack.h"
#include "core/MeshMaps.h"
#include "core/Primitives.h"
#include "core/Texture.h"
#include "core/Project.h"
#include "core/QRemesh.h"
#include "core/TextureProjection.h"
#include "core/UndoBatch.h"

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>

using namespace sf;
namespace fs = std::filesystem;

namespace {

void setEnvVar(const char* name, const std::string& value) {
#if defined(_WIN32)
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}

// A private data folder for the test: the material library lives beside the brushes (core/BrushLibrary.h appDataDir), under
// XDG_DATA_HOME (Linux), APPDATA (Windows) or HOME (macOS), which an isolated app run also points at a folder of its own.
// Put back afterwards. `lib` is the library folder in use.
struct LibraryGuard {
#if defined(_WIN32)
    static constexpr const char* kVar = "APPDATA";
#elif defined(__APPLE__)
    static constexpr const char* kVar = "HOME";
#else
    static constexpr const char* kVar = "XDG_DATA_HOME";
#endif
    std::string dir, lib, saved;
    bool had = false;
    LibraryGuard(const char* name) {
        if (const char* v = std::getenv(kVar)) saved = v, had = true;
        dir = tempPath(name);
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
        setEnvVar(kVar, dir);
        resetDataLocation();
        forgetMaterialSetPlanes();
        refreshMaterialSets();
        lib = materialLibraryDir();
        fs::create_directories(lib, ec);
    }
    ~LibraryGuard() {
        std::error_code ec;
        fs::remove_all(dir, ec);
        if (had) setEnvVar(kVar, saved);
        else {
#if defined(_WIN32)
            _putenv_s(kVar, "");
#else
            unsetenv(kVar);
#endif
        }
        resetDataLocation();
        forgetMaterialSetPlanes();
        refreshMaterialSets();
    }
};

// An RGBA8 PNG of `side` px filled by fn(x, y) -> rgba (rows top-down).
template <class Fn>
void writePng8(const std::string& path, int side, Fn&& fn) {
    Image img;
    img.width = img.height = side;
    img.rgba.resize(size_t(side) * size_t(side) * 4);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const auto px = fn(x, y);
            for (int c = 0; c < 4; ++c) img.rgba[(size_t(y) * size_t(side) + size_t(x)) * 4 + size_t(c)] = px[size_t(c)];
        }
    std::string err;
    CHECK(img.savePng(path, err));
}

std::string writeText(const std::string& path, const std::string& text) {
    std::ofstream(path, std::ios::binary) << text;
    return path;
}

// A set folder in the library: a red/blue colour checker, a roughness ramp along x, a DirectX-style normal map tilted
// towards +x with green down (so an unflipped read tilts the wrong way), a 16-bit height ramp.
void writeTestSet(const std::string& lib, const std::string& id, const std::string& extraJson = {}) {
    const std::string dir = lib + "/" + id;
    fs::create_directories(dir);
    const int n = 16;
    writePng8(dir + "/basecolor.png", n, [&](int x, int y) {
        const bool a = ((x / 8) + (y / 8)) % 2 == 0;
        return std::array<uint8_t, 4>{uint8_t(a ? 200 : 20), 40, uint8_t(a ? 20 : 200), 255};
    });
    writePng8(dir + "/rough.png", n, [&](int x, int) { return std::array<uint8_t, 4>{uint8_t(x * 255 / (n - 1)), 0, 0, 255}; });
    // tangent normal (0.6, -0.29, 0.74) with green DOWN: stored g = 90 (-0.29) -> read as OpenGL style it is (0.6, +0.29, 0.74)
    writePng8(dir + "/normal_dx.png", n, [&](int, int) { return std::array<uint8_t, 4>{204, 90, 222, 255}; });
    std::vector<uint16_t> h(size_t(n) * size_t(n));
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) h[size_t(y) * size_t(n) + size_t(x)] = uint16_t(32768);
    std::string err;
    CHECK(savePng16(dir + "/height.png", n, n, 1, h, err));
    writeText(dir + "/" + kMaterialSetFile,
              "{\"format\": \"sculptforge-material-recipe\", \"version\": 2, \"id\": \"" + id + "\", \"name\": \"Test Set\","
              " \"description\": \"a test\", \"source\": \"made here\", \"license\": \"CC0 1.0\","
              " \"set\": {\"images\": {\"base_color\": \"basecolor.png\", \"roughness\": \"rough.png\", \"normal\": \"normal_dx.png\","
              " \"height\": \"height.png\"}, \"tile_scale\": 0.5, \"rotation\": 0, \"blend_sharpness\": 6, \"normal_green\": \"down\","
              " \"base\": {\"metallic\": 1.0, \"ao\": 0.75}" +
                  extraJson + "}}");
}

bool near(float a, float b, float tol) { return std::abs(a - b) <= tol; }

} // namespace

TEST(material_set_file_version_2_round_trip_and_version_1_untouched) {
    MaterialSet set;
    set.id = "worn_stone";
    set.name = "Worn Stone";
    set.description = "grey, pitted";
    set.source = "https://example.org/stone";
    set.license = "CC0 1.0";
    set.images[size_t(Channel::BaseColor)].file = "base_color.png";
    set.images[size_t(Channel::Normal)].file = "normal.png";
    set.images[size_t(Channel::Roughness)].file = "roughness.png";
    set.params = {2.5f, 30.0f, 8.0f};
    set.heightStrength = 1.5f;
    set.normalGreenDown = true;
    set.base.metallic = 0.25f;
    set.base.color = glm::vec3(0.2f, 0.5f, 0.8f);
    const std::string text = materialSetText(set);
    MaterialSet back;
    std::string err;
    CHECK(parseMaterialSet(text, "/tmp/x", back, err));
    CHECK(back.id == "worn_stone" && back.name == "Worn Stone" && back.description == "grey, pitted");
    CHECK(back.source == set.source && back.license == set.license);
    CHECK(back.images[size_t(Channel::BaseColor)].file == "base_color.png" && back.images[size_t(Channel::Normal)].file == "normal.png");
    CHECK(back.images[size_t(Channel::Roughness)].file == "roughness.png" && !back.hasImage(Channel::Height));
    CHECK(back.params == set.params && near(back.heightStrength, 1.5f, 1e-6f) && back.normalGreenDown);
    CHECK(near(back.base.metallic, 0.25f, 1e-4f) && near(back.base.color.y, 0.5f, 2e-3f));
    CHECK(back.folder == "/tmp/x" && !back.builtin);
    // Version 1 recipes read as they always did, and are not sets.
    const MaterialRecipe* rusted = findMaterialRecipe("rusted_iron");
    CHECK(rusted && rusted->layers.size() == 3);
    MaterialSet notASet;
    CHECK(!parseMaterialSet("{\"format\": \"sculptforge-material-recipe\", \"version\": 1, \"layers\": [{}]}", "", notASet, err));
    CHECK(err.find("Fill-layer recipe") != std::string::npos);
    // The version 2 set in the recipe reader: a clear message, no layers (what an old build says is its own "newer" error).
    MaterialRecipe recipe;
    CHECK(!parseMaterialRecipe(text, recipe, err));
    CHECK(err.find("texture set") != std::string::npos);
    // A version 2 file that also carries layers is both.
    Json j;
    CHECK(Json::parse(text, j, err));
    Json layers = Json::array();
    Json l = Json::object();
    l.set("name", "Tint");
    Json fill = Json::object();
    Json mat = Json::object();
    Json channels = Json::array();
    channels.push("base_color");
    mat.set("channels", std::move(channels));
    fill.set("material", std::move(mat));
    l.set("fill", std::move(fill));
    layers.push(std::move(l));
    j.set("layers", std::move(layers));
    CHECK(parseMaterialRecipe(j.dump(), recipe, err));
    CHECK(recipe.layers.size() == 1);
    CHECK(parseMaterialSet(j.dump(), "", back, err));
    // From the future: both readers say so, nothing else.
    const std::string v3 = "{\"format\": \"sculptforge-material-recipe\", \"version\": 3, \"set\": {}}";
    CHECK(!parseMaterialSet(v3, "", back, err) && err.find("newer SculptForge") != std::string::npos);
    CHECK(!parseMaterialRecipe(v3, recipe, err) && err.find("newer SculptForge") != std::string::npos);
    // Bad files: not JSON, another format, an image outside the folder, an unknown channel, an empty set.
    CHECK(!parseMaterialSet("{not json", "", back, err));
    CHECK(!parseMaterialSet("{\"format\": \"other\", \"version\": 2, \"set\": {}}", "", back, err));
    CHECK(!parseMaterialSet("{\"format\": \"sculptforge-material-recipe\", \"version\": 2, \"set\": {\"images\": {\"base_color\": \"../x.png\"}}}", "", back, err));
    CHECK(!parseMaterialSet("{\"format\": \"sculptforge-material-recipe\", \"version\": 2, \"set\": {\"images\": {\"shine\": \"x.png\"}}}", "", back, err));
    CHECK(!parseMaterialSet("{\"format\": \"sculptforge-material-recipe\", \"version\": 2, \"set\": {}}", "", back, err));
    CHECK(!parseMaterialSet("{\"format\": \"sculptforge-material-recipe\", \"version\": 2, \"id\": \"Bad Id!\", \"set\": {\"base\": {}}}", "", back, err));
    // Ids from names.
    CHECK(uniqueMaterialSetId("Worn Stone (2K)") == "worn_stone_2k");
    CHECK(uniqueMaterialSetId("***") == "material");
}

TEST(material_set_library_planes_apply_undo_and_project) {
    LibraryGuard lib("sf_material_set_lib");
    if (lib.lib.rfind(lib.dir, 0) != 0) { // (the platform's data folder doesn't follow the variable: nothing to isolate on)
        std::printf("  library %s is not under %s: skipped\n", lib.lib.c_str(), lib.dir.c_str());
        return;
    }
    writeTestSet(lib.lib, "test_set");
    writeText(lib.lib + "/not_a_set.txt", "x"); // (ignored)
    fs::create_directories(lib.lib + "/broken");
    writeText(lib.lib + "/broken/" + kMaterialSetFile, "{broken"); // (ignored, no crash)
    refreshMaterialSets();
    const MaterialSet* set = findMaterialSet("Test Set");
    CHECK(set && set->id == "test_set" && !set->builtin && set->imageCount() == 4);
    if (!set) return;
    CHECK(findMaterialSet("test-set") == set && findMaterialSet("nothing") == nullptr);
    CHECK(set->normalGreenDown && near(set->params.tileScale, 0.5f, 1e-6f) && near(set->base.ao, 0.75f, 1e-6f));
    std::string err;
    std::shared_ptr<const MaterialSetPlanes> planes = materialSetPlanes("test_set", err);
    CHECK(planes != nullptr);
    if (!planes) {
        std::printf("  planes: %s\n", err.c_str());
        return;
    }
    CHECK(planes->width == 16 && planes->height == 16 && !planes->hasEmissive());
    // Rows bottom-up: texel (0, 15) of the planes is the file's top-left (red).
    const glm::vec4 c = planes->texel(planes->color, 0, 15), c2 = planes->texel(planes->color, 8, 15);
    CHECK(near(c.x, 200 / 255.0f, 1e-3f) && near(c.z, 20 / 255.0f, 1e-3f) && near(c2.x, 20 / 255.0f, 1e-3f));
    const glm::vec4 orm = planes->texel(planes->orm, 15, 0);
    CHECK(near(orm.x, 0.75f, 2e-3f) && near(orm.y, 1.0f, 1e-3f) && near(orm.z, 1.0f, 1e-3f) && near(orm.w, 1.0f, 1e-3f)); // ao, rough, metal, opacity
    // The DirectX normal read with green flipped: (0.6, +0.29, 0.74); flat height adds nothing.
    const glm::vec3 n = glm::vec3(planes->texel(planes->normal, 3, 3)) * 2.0f - 1.0f;
    CHECK(near(n.x, 0.6f, 0.02f) && near(n.y, 0.29f, 0.02f) && n.z > 0.7f);
    CHECK(materialSetCacheBytes() == planes->bytes());
    CHECK(materialSetPlanes("test_set", err) == planes); // cached
    // Wearing it: one undo step on the Part, the set's values copied, then edited per Part.
    Document doc = makeDoc(makeIcosphere(2));
    std::string msg;
    CHECK(applyMaterialSet(doc, -1, "test_set", nullptr, msg));
    const Part& p = doc.activePartInfo();
    CHECK(p.materialSet().id == "test_set" && near(p.materialSet().tileScale, 0.5f, 1e-6f) && near(p.materialSet().blendSharpness, 6.0f, 1e-6f));
    CHECK(setMaterialSetParams(doc, -1, {2.0f, 45.0f, 3.0f}, msg));
    CHECK(near(p.materialSet().tileScale, 2.0f, 1e-6f) && near(p.materialSet().rotation, 45.0f, 1e-6f));
    CHECK(undoStepOrBatch(doc) && near(p.materialSet().tileScale, 0.5f, 1e-6f));
    CHECK(undoStepOrBatch(doc) && p.materialSet().empty());
    CHECK(redoStepOrBatch(doc) && p.materialSet().id == "test_set");
    CHECK(redoStepOrBatch(doc) && near(p.materialSet().rotation, 45.0f, 1e-6f));
    CHECK(!applyMaterialSet(doc, -1, "missing", nullptr, msg));
    CHECK(!setMaterialSetParams(doc, 7, {1, 0, 4}, msg));
    // Saved with the project, read back; a Part without one saves no key.
    const std::string proj = tempPath("sf_material_set.sfproj");
    CHECK(saveProject(proj, doc, err));
    Document back;
    CHECK(loadProject(proj, back, err));
    CHECK(back.activePartInfo().materialSet() == p.materialSet());
    fs::remove(proj);
    // A duplicate (part_duplicate) and a linked duplicate wear the same set. (Adding Parts moves doc.parts: `p` is not used
    // after this point.)
    {
        CommandRegistry reg;
        const CommandResult dup = reg.execute(doc, "part_duplicate");
        CHECK(dup.ok && doc.partCount() == 2 && doc.activePartInfo().materialSet() == doc.parts[0].materialSet());
        const int link = doc.linkedDuplicate(0, glm::vec3(1, 0, 0));
        CHECK(link >= 0 && doc.parts[size_t(link)].materialSet() == doc.parts[0].materialSet());
        doc.selectPart(0);
        while (doc.partCount() > 1) doc.removePart(doc.partCount() - 1);
    }
    // Taking it off, and removing the set from the library.
    CHECK(applyMaterialSet(doc, -1, "", nullptr, msg) && doc.activePartInfo().materialSet().empty());
    CHECK(removeMaterialSet("test_set", err));
    CHECK(findMaterialSet("test_set") == nullptr && materialSetCacheBytes() == 0);
    CHECK(!fs::exists(lib.lib + "/test_set"));
    CHECK(!removeMaterialSet("test_set", err));
}

TEST(material_set_decoder_rejects_bad_png_safely) {
    int64_t budget = kMaterialSetMaxDecodedBytes;
    MaterialImage img;
    std::string err;
    CHECK(!decodeMaterialImage(nullptr, 0, false, budget, img, err));
    const std::string jpg = "\xFF\xD8\xFF\xE0 not a png";
    CHECK(!decodeMaterialImage(reinterpret_cast<const uint8_t*>(jpg.data()), jpg.size(), false, budget, img, err));
    CHECK(err.find("PNG") != std::string::npos);
    // A good PNG, then its header claiming 20000 px, then truncations and bit flips: an error or a decode, never a crash.
    Image good;
    good.width = good.height = 8;
    good.rgba.assign(8 * 8 * 4, 128);
    std::vector<uint8_t> bytes;
    CHECK(good.encodePng(bytes));
    CHECK(decodeMaterialImage(bytes.data(), bytes.size(), false, budget, img, err) && img.width == 8 && img.components == 4);
    CHECK(budget == kMaterialSetMaxDecodedBytes - 8 * 8 * 4);
    std::vector<uint8_t> huge = bytes;
    huge[16] = 0, huge[17] = 0, huge[18] = 0x4E, huge[19] = 0x20; // width 20000
    CHECK(!decodeMaterialImage(huge.data(), huge.size(), false, budget, img, err) && err.find("8192") != std::string::npos);
    int64_t small = 100;
    CHECK(!decodeMaterialImage(bytes.data(), bytes.size(), false, small, img, err) && err.find("MB") != std::string::npos);
    int rejected = 0, decoded = 0;
    for (size_t cut = 0; cut < bytes.size(); cut += 3) {
        int64_t b = kMaterialSetMaxDecodedBytes;
        if (decodeMaterialImage(bytes.data(), cut, false, b, img, err)) ++decoded;
        else ++rejected;
    }
    uint32_t seed = 12345u;
    for (int k = 0; k < 400; ++k) {
        std::vector<uint8_t> m = bytes;
        for (int f = 0; f < 1 + k % 4; ++f) {
            seed = seed * 1664525u + 1013904223u;
            m[(seed >> 8) % m.size()] ^= uint8_t(1u << ((seed >> 3) & 7));
        }
        int64_t b = kMaterialSetMaxDecodedBytes;
        if (decodeMaterialImage(m.data(), m.size(), k % 2 == 1, b, img, err)) ++decoded;
        else {
            ++rejected;
            CHECK(!err.empty());
        }
    }
    std::printf("  png mutations: %d rejected, %d decoded\n", rejected, decoded);
    CHECK(rejected > 0);
}

TEST(material_set_triplanar_reference_invariant) {
    // Planes with a smooth tiling colour (red a sine along u, green along v: seamless at the tile's wrap), a constant ORM
    // and a flat normal.
    MaterialSetPlanes planes;
    planes.width = planes.height = 32;
    const size_t n = 32 * 32 * 4;
    planes.color.resize(n), planes.orm.resize(n), planes.normal.resize(n);
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 32; ++x) {
            const size_t i = (size_t(y) * 32 + size_t(x)) * 4;
            planes.color[i] = uint8_t(std::lround(127.5 + 127.5 * std::sin(2.0 * 3.14159265 * (x + 0.5) / 32.0)));
            planes.color[i + 1] = uint8_t(std::lround(127.5 + 127.5 * std::sin(2.0 * 3.14159265 * (y + 0.5) / 32.0)));
            planes.color[i + 2] = 128, planes.color[i + 3] = 255;
            planes.orm[i] = 255, planes.orm[i + 1] = 102, planes.orm[i + 2] = 0, planes.orm[i + 3] = 255;
            planes.normal[i] = 128, planes.normal[i + 1] = 128, planes.normal[i + 2] = 255, planes.normal[i + 3] = 255;
        }
    const TriplanarParams params{1.0f, 0.0f, 4.0f};
    // On a face of the unit cube the weights pick that plane and the UVs are the face's coordinates.
    const TriplanarCoords cx = triplanarCoords(params, glm::vec3(1.0f, 0.25f, -0.5f), glm::vec3(1, 0, 0));
    CHECK(near(cx.weight.x, 1.0f, 1e-6f) && near(cx.uv[0].x, 0.5f, 1e-6f) && near(cx.uv[0].y, 0.25f, 1e-6f));
    const TriplanarCoords cz = triplanarCoords(params, glm::vec3(0.3f, 0.25f, 1.0f), glm::vec3(0, 0, 1));
    CHECK(near(cz.weight.z, 1.0f, 1e-6f) && near(cz.uv[2].x, 0.3f, 1e-6f) && near(cz.uv[2].y, 0.25f, 1e-6f));
    // The ORM and a flat normal come through unchanged everywhere on a sphere; the colour never jumps between
    // neighbouring points (the blend is continuous), and a tile scale of 2 halves the UV.
    const Mesh sphere = makeIcosphere(4);
    float maxStep = 0.0f, maxNormalDev = 0.0f;
    for (size_t t = 0; t < sphere.triangleCount(); t += 7) {
        const glm::uvec3 tri = sphere.triangles[t];
        ProjectedMaterial a, b;
        for (int k = 0; k < 2; ++k) {
            const glm::vec3 p = sphere.positions[tri[k]], nn = glm::normalize(p);
            ProjectedMaterial& m = k ? b : a;
            m = sampleTriplanar(planes, params, p, nn);
            CHECK(near(m.roughness, 102 / 255.0f, 2e-3f) && near(m.metallic, 0.0f, 1e-3f) && near(m.ao, 1.0f, 1e-3f) && near(m.opacity, 1.0f, 1e-3f));
            maxNormalDev = std::max(maxNormalDev, glm::length(m.normal - nn));
        }
        maxStep = std::max(maxStep, glm::length(a.color - b.color));
    }
    std::printf("  sphere (icosphere 4, edges ~0.1): max colour step %.3f, flat normal deviation %.4f\n", maxStep, maxNormalDev);
    CHECK(maxStep < 0.4f); // (one tile spans the sphere's diameter: an edge of 0.1 moves the sine by at most 0.1 * pi / 2 of its range)
    CHECK(maxNormalDev < 0.01f); // (a flat normal stored in 8 bits is (0.004, 0.004, 1))
    const TriplanarCoords c2 = triplanarCoords({2.0f, 0.0f, 4.0f}, glm::vec3(1.0f, 0.5f, -0.5f), glm::vec3(1, 0, 0));
    CHECK(near(c2.uv[0].x, 0.25f, 1e-6f) && near(c2.uv[0].y, 0.25f, 1e-6f));
    // A rotation of 90 degrees swaps the plane's axes.
    const TriplanarCoords cr = triplanarCoords({1.0f, 90.0f, 4.0f}, glm::vec3(0.3f, 0.25f, 1.0f), glm::vec3(0, 0, 1));
    CHECK(near(cr.uv[2].x, -0.25f, 1e-5f) && near(cr.uv[2].y, 0.3f, 1e-5f));
    // A tilted normal map tilts the result the same way on opposite sides of the cube (not mirrored by the side).
    for (size_t i = 0; i < n; i += 4) planes.normal[i] = 204, planes.normal[i + 1] = 128, planes.normal[i + 2] = 229; // (0.6, 0, 0.8)
    const ProjectedMaterial front = sampleTriplanar(planes, params, glm::vec3(0.2f, 0.1f, 1.0f), glm::vec3(0, 0, 1));
    const ProjectedMaterial back = sampleTriplanar(planes, params, glm::vec3(0.2f, 0.1f, -1.0f), glm::vec3(0, 0, -1));
    const ProjectedMaterial top = sampleTriplanar(planes, params, glm::vec3(0.2f, 1.0f, 0.1f), glm::vec3(0, 1, 0));
    // Front (+z, U = +x): the normal leans +x; back (-z, U = -x): it leans -x; top (+y, U = +x): +x. Each stays
    // 36.9 degrees off its face (the map's tilt).
    CHECK(front.normal.x > 0.55f && near(front.normal.z, 0.8f, 0.02f));
    CHECK(back.normal.x < -0.55f && near(back.normal.z, -0.8f, 0.02f));
    CHECK(top.normal.x > 0.55f && near(top.normal.y, 0.8f, 0.02f));
    // Tangent space back from object space: the frame the Normal channel is read with.
    const glm::vec3 tn = toTangentSpace(front.normal, glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1));
    CHECK(near(tn.x, 0.6f, 0.02f) && near(tn.y, 0.0f, 0.02f) && near(tn.z, 0.8f, 0.02f));
}

TEST(material_set_bake_round_trip) {
    LibraryGuard lib("sf_material_set_bake");
    if (lib.lib.rfind(lib.dir, 0) != 0) return;
    writeTestSet(lib.lib, "bake_set");
    refreshMaterialSets();
    // A cube with one planar UV island per face (a 3 x 2 atlas): every triplanar plane is baked, and each face's tangent
    // frame is known (u along the face's first axis, v along its second), so the baked normal can be read back.
    Mesh m = makeCube(12, 2.0f);
    m.recomputeAllNormals();
    m.uvs.resize(m.triangleCount() * 3);
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        const glm::uvec3 tri = m.triangles[t];
        const glm::vec3 fn = glm::normalize(glm::cross(m.positions[tri[1]] - m.positions[tri[0]], m.positions[tri[2]] - m.positions[tri[0]]));
        const int axis = std::abs(fn.x) > std::abs(fn.y) && std::abs(fn.x) > std::abs(fn.z) ? 0 : std::abs(fn.y) > std::abs(fn.z) ? 1 : 2;
        const int cell = axis * 2 + (fn[axis] < 0.0f ? 1 : 0); // 0..5
        for (int c = 0; c < 3; ++c) {
            const glm::vec3 p = m.positions[tri[c]];
            const glm::vec2 q = axis == 0 ? glm::vec2(p.z, p.y) : axis == 1 ? glm::vec2(p.x, p.z) : glm::vec2(p.x, p.y);
            const glm::vec2 in = (q + 1.0f) * 0.5f * 0.9f + 0.05f; // inside the cell with a margin
            m.uvs[t * 3 + size_t(c)] = glm::vec2((float(cell % 3) + in.x) / 3.0f, (float(cell / 3) + in.y) / 2.0f);
        }
    }
    m.texture = makeTexture(768, 512);
    m.paintToTexture = true;
    Document doc = makeDoc(std::move(m));
    std::string msg, err;
    CHECK(!bakeMaterialSet(doc, -1, msg)); // (no set yet)
    CHECK(applyMaterialSet(doc, -1, "bake_set", nullptr, msg));
    Part& part = doc.activePartInfo();
    const PartMaterialSet worn = part.materialSet();
    const size_t stepsBefore = doc.undo.undoCount();
    CHECK(bakeMaterialSet(doc, -1, msg));
    std::printf("  %s\n", msg.c_str());
    CHECK(part.materialSet().empty());
    CHECK(doc.undo.undoCount() == stepsBefore + 1);
    PaintTexture& t = *doc.mesh.texture;
    CHECK(t.layers.size() == 1 && t.layers[0].fill && t.layers[0].fill->projection && t.layers[0].fill->projection->setId == "bake_set");
    CHECK(channelEnabled(t, Channel::Roughness) && channelEnabled(t, Channel::Metallic) && channelEnabled(t, Channel::Normal) && !channelEnabled(t, Channel::Height));
    CHECK(t.meshMaps && t.meshMaps->has(MeshMapKind::Position) && t.meshMaps->has(MeshMapKind::WorldNormal));
    // The baked channels against the reference at surface points: colour, roughness and metallic within the texture's
    // 8-bit steps plus the bilinear reads; the normal within a few degrees (its frame comes from the Position map).
    const std::shared_ptr<const MaterialSetPlanes> planes = materialSetPlanes("bake_set", err);
    CHECK(planes != nullptr);
    if (!planes) return;
    const TriplanarParams params{worn.tileScale, worn.rotation, worn.blendSharpness};
    const Mesh& mesh = doc.mesh;
    float maxColor = 0.0f, maxRough = 0.0f, maxNormalDeg = 0.0f;
    int compared = 0;
    for (size_t tri = 0; tri < mesh.triangleCount(); tri += 5) {
        const glm::uvec3 tv = mesh.triangles[tri];
        const glm::vec3 p = (mesh.positions[tv[0]] + mesh.positions[tv[1]] + mesh.positions[tv[2]]) / 3.0f;
        const glm::vec3 n = glm::normalize(mesh.normals[tv[0]] + mesh.normals[tv[1]] + mesh.normals[tv[2]]);
        // (the cube's corners and edges blend planes: keep to the flat middle of each face)
        const glm::vec3 a = glm::abs(p);
        if (std::max({a.x, a.y, a.z}) < 0.99f || (a.x > 0.6f) + (a.y > 0.6f) + (a.z > 0.6f) > 1) continue;
        BrushMaterial got;
        if (!sampleMaterialAt(mesh, uint32_t(tri), p, got)) continue;
        const ProjectedMaterial want = sampleTriplanar(*planes, params, p, n);
        const glm::vec3 dc = glm::abs(linearToSrgb(got.color) - linearToSrgb(want.color));
        maxColor = std::max({maxColor, dc.x, dc.y, dc.z});
        maxRough = std::max(maxRough, std::max(std::abs(got.roughness - want.roughness), std::abs(got.metallic - want.metallic)));
        // The face's frame: the Normal channel's tangent is the UV u direction on the surface.
        const int axis = a.x > 0.99f ? 0 : a.y > 0.99f ? 1 : 2;
        const glm::vec3 T = axis == 0 ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0), B = axis == 1 ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
        const glm::vec3 gotObj = glm::normalize(got.normal.x * T + got.normal.y * B + got.normal.z * n);
        maxNormalDeg = std::max(maxNormalDeg, glm::degrees(std::acos(std::clamp(glm::dot(gotObj, want.normal), -1.0f, 1.0f))));
        ++compared;
    }
    std::printf("  bake vs reference at %d face points: colour %.3f, roughness/metallic %.3f, normal %.1f deg\n", compared, maxColor, maxRough, maxNormalDeg);
    CHECK(compared > 50);
    CHECK(maxColor < 0.06f);
    CHECK(maxRough < 0.03f);
    CHECK(maxNormalDeg < 4.0f);
    // Undo brings the set back and takes the layer away; redo the other way.
    CHECK(undoStepOrBatch(doc) && part.materialSet() == worn && doc.mesh.texture->layers.empty());
    CHECK(redoStepOrBatch(doc) && part.materialSet().empty() && doc.mesh.texture->layers.size() == 1);
}

TEST(material_set_frame_follows_the_part_invariant) {
    // Sampling in a Part frame (turned, moved, scaled) at the carried point and normal gives the identity frame's sample
    // at the original point, with the normal carried the same way: a moved or turned Part keeps its material.
    MaterialSetPlanes planes;
    planes.width = planes.height = 16;
    const size_t n = 16 * 16 * 4;
    planes.color.resize(n), planes.orm.resize(n), planes.normal.resize(n);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const size_t i = (size_t(y) * 16 + size_t(x)) * 4;
            planes.color[i] = uint8_t(std::lround(127.5 + 127.5 * std::sin(2.0 * 3.14159265 * (x + 0.5) / 16.0)));
            planes.color[i + 1] = uint8_t(std::lround(127.5 + 127.5 * std::sin(2.0 * 3.14159265 * (y + 0.5) / 16.0)));
            planes.color[i + 2] = 100, planes.color[i + 3] = 255;
            planes.orm[i] = 255, planes.orm[i + 1] = 80, planes.orm[i + 2] = 0, planes.orm[i + 3] = 255;
            planes.normal[i] = 204, planes.normal[i + 1] = 128, planes.normal[i + 2] = 229, planes.normal[i + 3] = 255; // tilted
        }
    const TriplanarParams params{0.7f, 15.0f, 5.0f};
    PartFrame f;
    f.axes = glm::mat3_cast(glm::angleAxis(glm::radians(40.0f), glm::normalize(glm::vec3(0.3f, 1.0f, 0.2f))));
    f.origin = glm::vec3(0.4f, -0.2f, 0.9f);
    f.scale = 1.7f;
    CHECK(!f.identity() && PartFrame().identity());
    const Mesh sphere = makeIcosphere(3);
    float maxColor = 0.0f, maxNormal = 0.0f, maxOrm = 0.0f;
    for (size_t v = 0; v < sphere.vertexCount(); v += 3) {
        const glm::vec3 p = sphere.positions[v] * 0.8f, nn = glm::normalize(sphere.positions[v]);
        const ProjectedMaterial a = sampleTriplanar(planes, params, p, nn);
        const glm::vec3 pc = f.axes * (p * f.scale) + f.origin, nc = f.axes * nn; // the Part carried by the frame
        const ProjectedMaterial b = sampleTriplanar(planes, params, pc, nc, &f);
        maxColor = std::max(maxColor, glm::length(a.color - b.color));
        maxOrm = std::max(maxOrm, std::abs(a.roughness - b.roughness));
        maxNormal = std::max(maxNormal, glm::length(f.axes * a.normal - b.normal));
    }
    std::printf("  frame follow: colour %.5f, roughness %.5f, normal %.5f\n", maxColor, maxOrm, maxNormal);
    CHECK(maxColor < 2e-4f && maxOrm < 1e-5f && maxNormal < 1e-4f);
    // The local matrix the shader gets agrees with the sampler's arithmetic.
    const glm::mat4 local = projectionLocalMatrix(f);
    const glm::vec3 q(0.3f, 1.2f, -0.4f);
    const glm::vec3 viaMatrix = glm::vec3(local * glm::vec4(q, 1.0f)), direct = glm::transpose(f.axes) * (q - f.origin) / f.scale;
    CHECK(glm::length(viaMatrix - direct) < 1e-5f);
}

TEST(material_set_follows_into_new_parts) { // as the Part's own Lit Sphere does (part_material_follows_into_new_parts)
    CommandRegistry reg;
    auto pair = [&](Document& d) { // Part 0 in clay, Part 1 in bronze, overlapping
        CHECK(reg.execute(d, "new_sphere", {{"subdivisions", 3.0}}).ok);
        CHECK(reg.execute(d, "part_append", {{"type", std::string("cube")}, {"at_origin", true}, {"size", 0.3}}).ok);
        for (glm::vec3& p : d.mesh.positions) p.x += 1.0f;
        d.mesh.recomputeAllNormals();
        d.bvhDirty = true;
        d.parts[0].setMaterialSet({"clay", 0.5f, 30.0f, 8.0f});
        d.parts[1].setMaterialSet({"bronze", 2.0f, 0.0f, 4.0f});
        return std::pair<PartMaterialSet, PartMaterialSet>{d.parts[0].materialSet(), d.parts[1].materialSet()};
    };
    { // Make Boolean Mesh (the base's), then save, reopen and append to another scene
        Document d;
        const auto [clay, bronze] = pair(d);
        CHECK(reg.execute(d, "part_boolean", {{"index", 0.0}, {"mode", std::string("add")}}).ok);
        CHECK(reg.execute(d, "part_boolean", {{"index", 1.0}, {"mode", std::string("subtract")}}).ok);
        CHECK(reg.execute(d, "make_boolean_mesh").ok);
        CHECK(d.partCount() == 3 && d.activePartInfo().materialSet() == clay);
        CHECK(reg.execute(d, "undo").ok && d.partCount() == 2);
        CHECK(reg.execute(d, "redo").ok && d.partCount() == 3 && d.parts[2].materialSet() == clay);
        const std::string path = sf::test::tempPath("sf_material_set_follows.sfproj");
        std::string err;
        CHECK(saveProject(path, d, err));
        Document other;
        CHECK(reg.execute(other, "new_sphere", {{"subdivisions", 2.0}}).ok);
        CHECK(reg.execute(other, "part_append", {{"path", path}}).ok);
        CHECK(other.partCount() == 4 && other.parts[0].materialSet().empty());
        CHECK(other.parts[1].materialSet() == clay && other.parts[2].materialSet() == bronze && other.parts[3].materialSet() == clay);
        std::filesystem::remove(path);
    }
    { // Merge visible: the active Part's
        Document d;
        const auto [clay, bronze] = pair(d);
        CHECK(reg.execute(d, "part_merge_visible").ok);
        CHECK(d.partCount() == 1 && d.activePartInfo().materialSet() == bronze);
    }
    { // Quad Remesh's kept original
        Document d;
        const auto [clay, bronze] = pair(d);
        applyQRemesh(d, Mesh(d.mesh), true, QRemeshStats());
        CHECK(d.partCount() == 3 && d.activePartInfo().materialSet() == bronze && d.parts[2].materialSet() == bronze);
    }
    { // Duplicate, Split, Extract, Scatter of a Part, Apply Array
        Document d;
        const auto [clay, bronze] = pair(d);
        CHECK(reg.execute(d, "part_duplicate").ok && d.partCount() == 3 && d.activePartInfo().materialSet() == bronze);
        CHECK(reg.execute(d, "undo").ok && d.partCount() == 2);
        CHECK(reg.execute(d, "part_select", {{"index", 1.0}}).ok);
        CHECK(reg.execute(d, "mask_all").ok && reg.execute(d, "extract").ok);
        CHECK(d.partCount() == 3 && d.parts[2].materialSet() == bronze);
        CHECK(reg.execute(d, "extract_accept").ok);
        CHECK(reg.execute(d, "part_select", {{"index", 0.0}}).ok);
        CHECK(reg.execute(d, "scatter", {{"part", 1.0}, {"count", 3.0}}).ok && d.parts[1].materialSet() == bronze);
        CHECK(reg.execute(d, "part_array", {{"index", 0.0}, {"rule", std::string("radial")}, {"count", 3.0}}).ok);
        CHECK(reg.execute(d, "part_array_apply", {{"index", 0.0}}).ok);
        CHECK(d.parts[1].materialSet() == clay && d.parts[2].materialSet() == clay);
    }
}

// A project naming a set this build doesn't have opens; the Part is shown plain and keeps the name.
TEST(material_set_unknown_set_opens_plain_invariant) {
    CommandRegistry reg;
    registerCoreCommands(reg);
    Document d;
    CHECK(reg.execute(d, "new_sphere", {{"subdivisions", 2.0}}).ok);
    PartMaterialSet m;
    m.id = "no_such_set";
    d.parts[0].setMaterialSet(m);
    const std::string path = sf::test::tempPath("sf_material_set_unknown.sfproj");
    std::string err;
    CHECK(saveProject(path, d, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.activePartInfo().materialSet().id == "no_such_set");
    CHECK(materialSetPlanes("no_such_set", err) == nullptr && !err.empty()); // (no planes: the Part's own look)
    std::filesystem::remove(path);
}

// The view's cache: a set on screen is never decoded again (over the budget or not), one that doesn't decode is tried
// once, and a large one is decoded off the main thread.
TEST(material_set_cache_decodes_once_invariant) {
    LibraryGuard lib("sf_material_set_cache");
    const auto put = [&](const std::string& id, int side, int images) {
        const std::string dir = lib.lib + "/" + id;
        fs::create_directories(dir);
        static const char* const kKeys[] = {"base_color", "roughness", "metallic"};
        std::string list;
        for (int i = 0; i < images; ++i) {
            writePng8(dir + "/" + kKeys[i] + ".png", side, [&](int x, int) { return std::array<uint8_t, 4>{uint8_t(x), 90, 90, 255}; });
            list += (i ? ", \"" : "\"") + std::string(kKeys[i]) + "\": \"" + kKeys[i] + ".png\"";
        }
        writeText(dir + "/" + kMaterialSetFile, "{\"format\": \"sculptforge-material-recipe\", \"version\": 2, \"id\": \"" + id +
                                                    "\", \"name\": \"" + id + "\", \"set\": {\"images\": {" + list + "}}}");
    };
    std::vector<std::string> ids;
    for (int i = 0; i < 6; ++i) {
        ids.push_back("cache_" + std::to_string(i));
        put(ids.back(), 8, 1);
    }
    put("cache_broken", 8, 1);
    writeText(lib.lib + "/cache_broken/base_color.png", "not a picture");
    put("cache_large", 1536, 2); // (4.7 M texels: more than kMaterialSetInlineTexels)
    refreshMaterialSets();
    setMaterialSetCacheBudget(1); // (everything is over it)
    std::string err;
    bool loading = false;
    const uint64_t before = materialSetDecodes();
    for (int frame = 0; frame < 10; ++frame) {
        beginMaterialSetFrame();
        for (const std::string& id : ids) CHECK(materialSetPlanesForView(id, loading, err) != nullptr && !loading);
    }
    CHECK(materialSetDecodes() == before + 6 && materialSetCacheOverBudget());
    for (int frame = 0; frame < 10; ++frame) {
        beginMaterialSetFrame();
        CHECK(materialSetPlanesForView("cache_broken", loading, err) == nullptr && !loading && !err.empty());
    }
    CHECK(materialSetDecodes() == before + 7);
    // Sets no longer on screen make room for the next one.
    beginMaterialSetFrame();
    beginMaterialSetFrame();
    put("cache_6", 8, 1);
    refreshMaterialSets();
    CHECK(materialSetPlanes("cache_6", err) != nullptr && materialSetCacheBytes() == 8 * 8 * 4 * 3);
    setMaterialSetCacheBudget(kMaterialSetCacheBytes);
    beginMaterialSetFrame();
    CHECK(materialSetPlanesForView("cache_large", loading, err) == nullptr && loading);
    CHECK(materialSetPlanes("cache_large", err) != nullptr); // (the command line and the bake wait for it)
    CHECK(materialSetPlanesForView("cache_large", loading, err) != nullptr && !loading);
    CHECK(materialSetDecodes() == before + 9);
}

// Far from the origin with the smallest pattern size the picture is the tile's (no int overflow), and a long name is
// cut between characters.
TEST(material_set_far_and_long_invariant) {
    CHECK(wrapTile(0.25f) == 0.25f && wrapTile(-0.25f) == 0.75f && wrapTile(3.0e9f) == 0.0f && wrapTile(-1.0e-9f) == 0.0f);
    CHECK(wrapTile(std::numeric_limits<float>::infinity()) == 0.0f && wrapTile(std::nanf("")) == 0.0f);
    refreshMaterialSets();
    std::string err;
    const auto p = materialSetPlanes("marble", err);
    CHECK(p != nullptr);
    if (p) CHECK(p->sample(p->color, 4.0e9f, -4.0e9f) == p->sample(p->color, 0.0f, 0.0f));
    std::string s = "ab\xe6\x9c\xa8"; // ("ab" and a three-byte character)
    cutUtf8(s, 4);
    CHECK(s == "ab");
}
