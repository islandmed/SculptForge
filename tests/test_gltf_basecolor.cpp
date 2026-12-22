// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// glTF / GLB import of the base colour: pbrMetallicRoughness.baseColorTexture (an image in a buffer view, a data: URI,
// or a file beside the .gltf) becomes the Part's colour texture on its UVs, baseColorFactor multiplies it (or, with no
// texture, becomes vertex colour). A bad image never fails the import: the model loads without it. Fixtures are
// generated here.
#include "TestHarness.h"

#include "core/Image.h"
#include "core/Primitives.h"
#include "core/Texture.h"
#include "io/GltfIO.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace sf;

namespace {

namespace fs = std::filesystem;

fs::path gltfDir(const char* name) {
    const fs::path dir = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

void writeBytes(const fs::path& p, const std::string& bytes) {
    std::ofstream(p, std::ios::binary).write(bytes.data(), std::streamsize(bytes.size()));
}

std::string base64Text(const std::vector<uint8_t>& in) {
    static const char* chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        const uint32_t v = uint32_t(in[i]) << 16 | uint32_t(in[i + 1]) << 8 | in[i + 2];
        for (int s = 18; s >= 0; s -= 6) out += chars[(v >> s) & 63];
    }
    if (i < in.size()) {
        const uint32_t v = uint32_t(in[i]) << 16 | (i + 1 < in.size() ? uint32_t(in[i + 1]) << 8 : 0);
        out += chars[(v >> 18) & 63];
        out += chars[(v >> 12) & 63];
        out += i + 1 < in.size() ? chars[(v >> 6) & 63] : '=';
        out += '=';
    }
    return out;
}

// A 4x4 picture, top half red, bottom half blue.
Image redOverBlue() {
    Image img;
    img.width = img.height = 4;
    img.rgba.resize(64);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            uint8_t* p = &img.rgba[size_t(y * 4 + x) * 4];
            p[0] = y < 2 ? 255 : 0;
            p[1] = 0;
            p[2] = y < 2 ? 0 : 255;
            p[3] = 255;
        }
    return img;
}

std::vector<uint8_t> pngBytes(const Image& img) {
    std::vector<uint8_t> out;
    img.encodePng(out);
    return out;
}

std::vector<uint8_t> jpgBytes(const Image& img, const fs::path& dir) {
    std::string e;
    img.saveJpg((dir / "t.jpg").string(), 95, e);
    std::ifstream f(dir / "t.jpg", std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// One triangle with UVs (positions 36 + uvs 24 + uint16 indices 8 = 68 bytes), then optional extra bytes (the image).
std::vector<uint8_t> triangleWithUvs(const std::vector<uint8_t>& extra = {}) {
    const float p[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const float uv[6] = {0.1f, 0.1f, 0.9f, 0.1f, 0.1f, 0.9f};
    const uint16_t idx[4] = {0, 1, 2, 0};
    std::vector<uint8_t> b(68);
    std::memcpy(b.data(), p, 36);
    std::memcpy(b.data() + 36, uv, 24);
    std::memcpy(b.data() + 60, idx, 8);
    b.insert(b.end(), extra.begin(), extra.end());
    return b;
}

// The model's JSON. `image` is the "images" entry ("" = none), `pbr` the pbrMetallicRoughness body, `buffer` the
// buffer's entry (uri or none), `withImageView` adds a buffer view 3 of `imageBytes` bytes at offset 68.
std::string modelJson(const std::string& image, const std::string& pbr, const std::string& buffer, size_t bufferBytes,
                      size_t imageBytes = 0, bool uvs = true) {
    std::string views = R"({"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":24},)"
                        R"({"buffer":0,"byteOffset":60,"byteLength":6})";
    if (imageBytes) views += ",{\"buffer\":0,\"byteOffset\":68,\"byteLength\":" + std::to_string(imageBytes) + "}";
    return "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + std::to_string(bufferBytes) + buffer +
           "}],\"bufferViews\":[" + views +
           "],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
           "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"},"
           "{\"bufferView\":2,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],"
           "\"images\":[" + image + "],\"textures\":[{\"source\":0}],"
           "\"materials\":[{\"pbrMetallicRoughness\":{" + pbr + "}}],"
           "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0" + (uvs ? ",\"TEXCOORD_0\":1" : "") +
           "},\"indices\":2,\"material\":0}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0}";
}

const char* kTextured = R"("baseColorTexture":{"index":0})";

std::string glbFile(const std::string& json, const std::vector<uint8_t>& bin) {
    std::string j = json;
    while (j.size() % 4) j += ' ';
    std::vector<uint8_t> b = bin;
    while (b.size() % 4) b.push_back(0);
    std::string out;
    auto u32 = [&](uint32_t v) { out.append(reinterpret_cast<const char*>(&v), 4); };
    u32(0x46546C67);
    u32(2);
    u32(uint32_t(12 + 8 + j.size() + 8 + b.size()));
    u32(uint32_t(j.size()));
    u32(0x4E4F534A);
    out += j;
    u32(uint32_t(b.size()));
    u32(0x004E4942);
    out.append(reinterpret_cast<const char*>(b.data()), b.size());
    return out;
}

// A GLB whose image sits in the binary chunk after the triangle.
std::string glbWithImage(const std::vector<uint8_t>& image, const std::string& mime, const std::string& pbr = kTextured) {
    const std::vector<uint8_t> bin = triangleWithUvs(image);
    return glbFile(modelJson("{\"bufferView\":3,\"mimeType\":\"" + mime + "\"}", pbr, "", bin.size(), image.size()), bin);
}

std::string replaceAll(std::string text, const std::string& from, const std::string& to) {
    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) text.replace(at, from.size(), to);
    return text;
}

bool loadObject(const fs::path& path, Mesh& m, std::string& err) {
    err.clear();
    return loadGltf(path.string(), m, err);
}

bool texelsAre(const Mesh& m, int x, int y, uint8_t r, uint8_t g, uint8_t b, int tol = 0) {
    const PaintTexture& t = *m.texture;
    const uint8_t* p = &t.pixels[(size_t(y) * size_t(t.width) + size_t(x)) * 4];
    return std::abs(int(p[0]) - r) <= tol && std::abs(int(p[1]) - g) <= tol && std::abs(int(p[2]) - b) <= tol;
}

} // namespace

TEST(gltf_basecolor_embedded_png_becomes_the_texture) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_png");
    writeBytes(dir / "a.glb", glbWithImage(pngBytes(redOverBlue()), "image/png"));
    Mesh m;
    std::string err;
    CHECK(loadObject(dir / "a.glb", m, err));
    CHECK(hasTexture(m));
    if (!hasTexture(m)) return;
    CHECK(m.texture->width == 4 && m.texture->height == 4);
    CHECK(m.uvs.size() == m.triangleCount() * 3);
    // Texture rows run bottom-up: the picture's blue bottom is row 0, the red top is the last row.
    CHECK(texelsAre(m, 1, 0, 0, 0, 255));
    CHECK(texelsAre(m, 1, 3, 255, 0, 0));
    CHECK(!m.hasColors()); // no factor, no vertex colours
}

TEST(gltf_basecolor_embedded_jpeg_becomes_the_texture) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_jpg");
    writeBytes(dir / "a.glb", glbWithImage(jpgBytes(redOverBlue(), dir), "image/jpeg"));
    Mesh m;
    std::string err;
    CHECK(loadObject(dir / "a.glb", m, err));
    CHECK(hasTexture(m));
    if (!hasTexture(m)) return;
    CHECK(m.texture->width == 4 && m.texture->height == 4);
    CHECK(texelsAre(m, 1, 0, 0, 0, 255, 40));
    CHECK(texelsAre(m, 1, 3, 255, 0, 0, 40));
}

TEST(gltf_basecolor_data_uri_image_in_gltf) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_datauri");
    const std::vector<uint8_t> bin = triangleWithUvs();
    const std::string uri = "data:application/octet-stream;base64," + base64Text(bin);
    const std::string image = "{\"uri\":\"data:image/png;base64," + base64Text(pngBytes(redOverBlue())) + "\"}";
    writeBytes(dir / "a.gltf", modelJson(image, kTextured, ",\"uri\":\"" + uri + "\"", bin.size()));
    Mesh m;
    std::string err;
    CHECK(loadObject(dir / "a.gltf", m, err));
    CHECK(hasTexture(m) && m.texture->width == 4);
    // The same image as a data URI that is not base64 is not used.
    writeBytes(dir / "b.gltf", modelJson("{\"uri\":\"data:image/png,abc\"}", kTextured, ",\"uri\":\"" + uri + "\"", bin.size()));
    CHECK(loadObject(dir / "b.gltf", m, err) && !hasTexture(m) && m.triangleCount() == 1);
}

TEST(gltf_basecolor_factor_only_is_vertex_colour) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_factor");
    const std::vector<uint8_t> bin = triangleWithUvs();
    const std::string buf = ",\"uri\":\"data:application/octet-stream;base64," + base64Text(bin) + "\"";
    writeBytes(dir / "a.gltf", modelJson("", R"("baseColorFactor":[0.8,0.4,0.1,1])", buf, bin.size()));
    Mesh m;
    std::string err;
    CHECK(loadObject(dir / "a.gltf", m, err));
    CHECK(!hasTexture(m));
    CHECK(m.hasColors() && m.colors.size() == m.positions.size());
    for (const glm::vec3& c : m.colors) CHECK(std::abs(c.x - 0.8f) < 1e-5f && std::abs(c.y - 0.4f) < 1e-5f && std::abs(c.z - 0.1f) < 1e-5f);
    // Out-of-range and non-numeric factors are clamped / ignored, never crash.
    writeBytes(dir / "b.gltf", modelJson("", R"("baseColorFactor":[9,-3,"x",1])", buf, bin.size()));
    CHECK(loadObject(dir / "b.gltf", m, err));
    for (const glm::vec3& c : m.colors) CHECK(c.x == 1.0f && c.y == 0.0f && c.z == 1.0f);
}

TEST(gltf_basecolor_factor_multiplies_the_texture) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_factor_tex");
    Image white;
    white.width = white.height = 2;
    white.rgba.assign(16, 255);
    writeBytes(dir / "a.glb", glbWithImage(pngBytes(white), "image/png", R"("baseColorTexture":{"index":0},"baseColorFactor":[0.5,1,0,1])"));
    Mesh m;
    std::string err;
    CHECK(loadObject(dir / "a.glb", m, err));
    CHECK(hasTexture(m));
    if (!hasTexture(m)) return;
    CHECK(texelsAre(m, 0, 0, 188, 255, 0, 1)); // 0.5 linear is 188 in sRGB
    CHECK(!m.hasColors()); // the factor is in the texture, not twice
}

TEST(gltf_basecolor_texture_needs_uvs_and_the_first_uv_set) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_uvsets");
    const std::vector<uint8_t> png = pngBytes(redOverBlue());
    const std::vector<uint8_t> bin = triangleWithUvs(png);
    const std::string image = R"({"bufferView":3})";
    writeBytes(dir / "nouv.glb", glbFile(modelJson(image, kTextured, "", bin.size(), png.size(), false), bin));
    Mesh m;
    std::string err;
    CHECK(loadObject(dir / "nouv.glb", m, err) && !hasTexture(m) && !m.hasUvs());
    writeBytes(dir / "set1.glb", glbFile(modelJson(image, R"("baseColorTexture":{"index":0,"texCoord":1})", "", bin.size(), png.size()), bin));
    CHECK(loadObject(dir / "set1.glb", m, err) && !hasTexture(m) && m.triangleCount() == 1);
}

TEST(gltf_basecolor_bad_images_are_refused_and_the_model_still_loads) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_bad");
    Mesh m;
    std::string err;
    auto loadsWithoutTexture = [&](const std::string& file, const std::string& bytes) {
        writeBytes(dir / file, bytes);
        return loadObject(dir / file, m, err) && !hasTexture(m) && m.triangleCount() == 1 && m.hasUvs();
    };
    // Not an image, a truncated PNG, a type we don't read.
    CHECK(loadsWithoutTexture("junk.glb", glbWithImage(std::vector<uint8_t>(100, 0x5a), "image/png")));
    std::vector<uint8_t> png = pngBytes(redOverBlue());
    png.resize(png.size() / 2);
    CHECK(loadsWithoutTexture("trunc.glb", glbWithImage(png, "image/png")));
    CHECK(loadsWithoutTexture("empty.glb", glbWithImage({}, "image/png")));
    // A header that claims 60000 x 60000 pixels (a few bytes asking for 14 GB): refused before decoding.
    std::vector<uint8_t> big = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 'I', 'H', 'D', 'R',
                                0, 0, 0xea, 0x60, 0, 0, 0xea, 0x60, 8, 6, 0, 0, 0, 0, 0, 0, 0};
    CHECK(loadsWithoutTexture("huge.glb", glbWithImage(big, "image/png")));
    big[18] = 0x20; big[19] = 0x01; big[22] = 0x20; big[23] = 0x01; // 8193 x 8193: one past the side limit
    CHECK(loadsWithoutTexture("side.glb", glbWithImage(big, "image/png")));
    // A buffer view that runs off the buffer, wraps around, or is missing; bad image / texture indices.
    const std::vector<uint8_t> bin = triangleWithUvs(pngBytes(redOverBlue()));
    const std::string good = modelJson(R"({"bufferView":3})", kTextured, "", bin.size(), bin.size() - 68);
    CHECK(loadsWithoutTexture("ok_but_view_long.glb", glbFile(replaceAll(good, "\"byteLength\":" + std::to_string(bin.size() - 68), "\"byteLength\":99999"), bin)));
    CHECK(loadsWithoutTexture("wrap.glb", glbFile(replaceAll(good, "\"byteOffset\":68", "\"byteOffset\":18446744073709551600"), bin)));
    CHECK(loadsWithoutTexture("noview.glb", glbFile(replaceAll(good, "{\"bufferView\":3}", "{\"bufferView\":77}"), bin)));
    CHECK(loadsWithoutTexture("badsrc.glb", glbFile(replaceAll(good, "{\"source\":0}", "{\"source\":9}"), bin)));
    CHECK(loadsWithoutTexture("badtex.glb", glbFile(replaceAll(good, "\"index\":0}", "\"index\":-1}"), bin)));
}

TEST(gltf_basecolor_external_image_stays_in_the_models_folder) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_external");
    fs::create_directories(dir / "model" / "textures");
    const std::vector<uint8_t> bin = triangleWithUvs();
    const std::string buf = ",\"uri\":\"data:application/octet-stream;base64," + base64Text(bin) + "\"";
    const std::vector<uint8_t> png = pngBytes(redOverBlue());
    writeBytes(dir / "model" / "color.png", std::string(png.begin(), png.end()));
    writeBytes(dir / "model" / "textures" / "my color.png", std::string(png.begin(), png.end()));
    writeBytes(dir / "outside.png", std::string(png.begin(), png.end()));
    Mesh m;
    std::string err;
    auto loads = [&](const std::string& uri) {
        writeBytes(dir / "model" / "m.gltf", modelJson("{\"uri\":\"" + uri + "\"}", kTextured, buf, bin.size()));
        return loadObject(dir / "model" / "m.gltf", m, err) && m.triangleCount() == 1 && hasTexture(m);
    };
    CHECK(loads("color.png"));
    CHECK(loads("textures/my%20color.png"));
    // Out of the folder: parent, encoded parent, absolute, drive, backslash, URL schemes: the model loads, grey.
    CHECK(!loads("../outside.png"));
    CHECK(!loads("%2e%2e/outside.png"));
    CHECK(!loads("textures/../../outside.png"));
    CHECK(!loads((dir / "outside.png").string()));
    CHECK(!loads("C:/outside.png"));
    CHECK(!loads("..\\\\outside.png"));
    CHECK(!loads("http://example.invalid/a.png"));
    CHECK(!loads("file:///etc/hostname"));
    CHECK(!loads("missing.png"));
    CHECK(!loads(""));
    CHECK(!loads("textures")); // a folder
    // A link leading out of the folder is refused too.
    std::error_code ec;
    fs::create_symlink(dir / "outside.png", dir / "model" / "link.png", ec);
    if (!ec) CHECK(!loads("link.png"));
}

TEST(gltf_basecolor_round_trip_through_our_own_export) {
    const fs::path dir = gltfDir("sf_gltf_basecolor_roundtrip");
    Mesh src = makeIcosphere(1);
    for (uint32_t t = 0; t < src.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c) {
            const glm::vec3& p = src.positions[src.triangles[t][c]];
            src.uvs.push_back(glm::vec2(p.x * 0.4f + 0.5f, p.y * 0.4f + 0.5f));
        }
    src.texture = makeTexture(8, 8);
    for (size_t i = 0; i < src.texture->pixels.size(); i += 4) {
        const size_t texel = i / 4;
        src.texture->pixels[i] = uint8_t(texel * 3);
        src.texture->pixels[i + 1] = uint8_t(255 - texel * 2);
        src.texture->pixels[i + 2] = uint8_t(texel * 5);
    }
    std::string err;
    CHECK(saveGlb((dir / "a.glb").string(), src, "Sculpt", err));
    Mesh back;
    CHECK(loadObject(dir / "a.glb", back, err));
    CHECK(hasTexture(back));
    if (!hasTexture(back)) return;
    CHECK(back.texture->width == 8 && back.texture->height == 8);
    CHECK(back.texture->pixels == src.texture->pixels); // PNG is lossless; rows and orientation survive
    CHECK(!back.hasColors());
}
