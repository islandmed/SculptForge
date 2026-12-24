// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Project files (.sfproj): lossless round trip of the mesh, every optional
// attribute, layers and splats; version handling; dirty tracking; recent files.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/LitSphere.h"
#include "core/Project.h"
#include "core/Texture.h"
#include "io/Zip.h"

#include <chrono>
#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>

using namespace sf;

namespace {

Document makeRichDoc() {
    Mesh m = makeIcosphere(2);
    m.ensureMask();
    m.ensureColors();
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        m.mask[v] = float(v % 7) / 6.0f;
        m.colors[v] = glm::vec3(float(v % 3) * 0.5f, 0.25f, 1.0f / float(v + 1));
    }
    m.ensureFaceGroups();
    m.ensureHidden();
    for (uint32_t t = 0; t < m.triangleCount(); ++t) {
        m.facegroups[t] = t % 5 + 100000u;
        m.hidden[t] = t % 11 == 0 ? 1 : 0;
    }
    m.uvs.resize(m.triangleCount() * 3);
    for (size_t i = 0; i < m.uvs.size(); ++i) m.uvs[i] = glm::vec2(float(i) * 0.001f, -float(i) * 0.5f);
    m.addLayer("Smile");
    m.addLayer("Blink L");
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        m.layers[0].delta[v] = glm::vec3(0.01f * float(v % 4), 0, 0);
        m.layers[1].delta[v] = glm::vec3(0, -0.002f * float(v % 9), 0.1f);
    }
    m.setLayerWeight(0, 0.75f);
    m.setLayerWeight(1, -0.3f);

    Document doc = makeDoc(std::move(m));
    doc.activeLayer = 1;
    doc.splats.resize(37, 1);
    for (size_t i = 0; i < doc.splats.size(); ++i) {
        doc.splats.positions[i] = glm::vec3(float(i), -float(i) * 0.5f, 2.0f);
        doc.splats.rotations[i] = glm::normalize(glm::quat(1.0f, 0.1f * float(i), 0.2f, -0.3f));
        doc.splats.scales[i] = glm::vec3(0.01f, 0.02f, 0.03f * float(i + 1));
        doc.splats.opacities[i] = float(i) / 37.0f;
    }
    for (size_t i = 0; i < doc.splats.sh.size(); ++i) doc.splats.sh[i] = glm::vec3(float(i) * 0.01f, 0.5f, -0.25f);
    doc.splats.transform = glm::mat4(2.0f);
    doc.splats.transform[3] = glm::vec4(1, 2, 3, 1);
    doc.splats.name = "Capture";
    BrushRecipe recipe;
    recipe.name = "Test Scales";
    recipe.description = "for the project test";
    doc.activeBrush = doc.addBrush(recipe);
    Json cam = Json::object();
    cam.set("distance", 7.5);
    doc.projectSettings.set("camera", std::move(cam));
    doc.projectSettings.set("future_feature", "kept");
    return doc;
}

std::string readManifest(const std::string& path) {
    std::vector<ZipEntry> entries;
    std::string err;
    if (!readStoredZip(path, entries, err)) return {};
    for (const auto& e : entries)
        if (e.name == "manifest.json") return std::string(e.data.begin(), e.data.end());
    return {};
}

// Rewrites the manifest of an existing project with `edit` applied.
bool editManifest(const std::string& path, const std::function<void(Json&)>& edit) {
    std::vector<ZipEntry> entries;
    std::string err;
    if (!readStoredZip(path, entries, err)) return false;
    for (auto& e : entries) {
        if (e.name != "manifest.json") continue;
        Json j;
        if (!Json::parse(std::string(e.data.begin(), e.data.end()), j, err)) return false;
        edit(j);
        const std::string text = j.dump();
        e.data.assign(text.begin(), text.end());
    }
    return writeStoredZip(path, entries, 1, err);
}

// Applies `edit` to the "mesh" object of the first Part in a manifest.
void editFirstMesh(Json& j, const std::function<void(Json&)>& edit) {
    Json parts = Json::array();
    for (size_t i = 0; i < j["parts"].size(); ++i) {
        Json st = j["parts"][i];
        if (i == 0) {
            Json mesh = st["mesh"];
            edit(mesh);
            st.set("mesh", std::move(mesh));
        }
        parts.push(std::move(st));
    }
    j.set("parts", std::move(parts));
}

} // namespace

TEST(project_round_trip_every_attribute) {
    Document doc = makeRichDoc();
    const std::string path = tempPath("sf_project_roundtrip.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));

    Document back;
    back.splats.resize(3, 0); // replaced by the project's splats
    CHECK(loadProject(path, back, err));
    const Mesh& a = doc.mesh;
    const Mesh& b = back.mesh;
    CHECK(b.positions == a.positions);
    CHECK(b.triangles == a.triangles);
    CHECK(b.base == a.base);
    CHECK(b.mask == a.mask);
    CHECK(b.colors == a.colors);
    CHECK(b.facegroups == a.facegroups);
    CHECK(b.hidden == a.hidden);
    CHECK(b.uvs == a.uvs);
    CHECK(b.layers.size() == 2);
    for (size_t i = 0; i < b.layers.size() && i < a.layers.size(); ++i) {
        CHECK(b.layers[i].name == a.layers[i].name);
        CHECK(b.layers[i].weight == a.layers[i].weight);
        CHECK(b.layers[i].delta == a.layers[i].delta);
    }
    CHECK(b.normals.size() == b.vertexCount());
    CHECK(back.activeLayer == 1);

    const SplatCloud& sa = doc.splats;
    const SplatCloud& sb = back.splats;
    CHECK(sb.size() == sa.size() && sb.shDegree == sa.shDegree);
    CHECK(sb.positions == sa.positions && sb.scales == sa.scales && sb.opacities == sa.opacities && sb.sh == sa.sh);
    bool rotOk = sb.rotations.size() == sa.rotations.size();
    for (size_t i = 0; rotOk && i < sa.rotations.size(); ++i)
        rotOk = sb.rotations[i].x == sa.rotations[i].x && sb.rotations[i].y == sa.rotations[i].y &&
                sb.rotations[i].z == sa.rotations[i].z && sb.rotations[i].w == sa.rotations[i].w;
    CHECK(rotOk);
    CHECK(sb.transform == sa.transform);
    CHECK(sb.name == "Capture");

    CHECK(back.activeBrush >= 0 && back.brushes[size_t(back.activeBrush)].name == "Test Scales");
    CHECK(back.projectSettings["camera"]["distance"].asNumber() == 7.5);
    CHECK(back.projectSettings["future_feature"].asString() == "kept");
    CHECK(back.path == path);
    CHECK(!back.dirty());
    CHECK(!back.undo.canUndo());
    std::filesystem::remove(path);
}

TEST(project_plain_mesh_keeps_attributes_empty) {
    Document doc = makeDoc(makeIcosphere(1));
    const std::string path = tempPath("sf_project_plain.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.mesh.positions == doc.mesh.positions);
    CHECK(!back.mesh.hasMask() && !back.mesh.hasColors() && !back.mesh.hasFaceGroups() && !back.mesh.hasHidden() &&
          !back.mesh.hasUvs());
    CHECK(back.mesh.layers.empty() && back.mesh.base.empty() && back.splats.empty());
    std::filesystem::remove(path);
}

TEST(project_commands_and_open) {
    CommandRegistry reg;
    Document doc = makeRichDoc();
    const std::string path = tempPath("sf_project_cmd.sfproj");
    std::filesystem::remove(path);
    CHECK(!reg.execute(doc, "save_project").ok); // no project path yet
    const std::string noExt = path.substr(0, path.size() - std::string(kProjectExtension).size());
    CHECK(reg.execute(doc, "save_project", {{"path", noExt}}).ok);
    CHECK(doc.path == path && std::filesystem::exists(path) && !doc.dirty());
    CHECK(reg.execute(doc, "save_project").ok); // defaults to the project path

    Document other = makeDoc(makeIcosphere(1));
    CommandResult r = reg.execute(other, "open", {{"path", path}});
    CHECK(r.ok);
    CHECK(other.mesh.triangleCount() == doc.mesh.triangleCount() && other.mesh.layers.size() == 2);
    Document third;
    CHECK(reg.execute(third, "open_project", {{"path", path}}).ok);
    CHECK(third.mesh.colors == doc.mesh.colors);
    CHECK(!reg.execute(third, "open_project", {{"path", tempPath("sf_project_missing.sfproj")}}).ok);
    CHECK(isProjectPath("a/b/Scene.SFPROJ") && !isProjectPath("scene.obj"));
    std::filesystem::remove(path);
}

TEST(project_part_shading) {
    // Smooth / Flat per Part (#11): an optional key, so files without it (and older readers) are unaffected.
    CommandRegistry reg;
    Document doc = makeDoc(makeIcosphere(1));
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(doc.activePartInfo().shading == Shading::Default);
    CHECK(reg.execute(doc, "part_shading", {{"mode", std::string("flat")}}).ok);
    CHECK(reg.execute(doc, "part_shading", {{"mode", std::string("Smooth")}, {"index", 0.0}}).ok);
    CHECK(!reg.execute(doc, "part_shading", {{"mode", std::string("faceted")}}).ok);
    CHECK(doc.parts[0].shading == Shading::Smooth && doc.parts[1].shading == Shading::Flat);
    CHECK(reg.execute(doc, "part_duplicate").ok); // the copy keeps it
    CHECK(doc.partCount() == 3 && doc.activePartInfo().shading == Shading::Flat);

    const std::string path = tempPath("sf_project_shading.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 3);
    CHECK(back.parts[0].shading == Shading::Smooth && back.parts[1].shading == Shading::Flat &&
          back.parts[2].shading == Shading::Flat);

    // Unknown values load as Default rather than failing the file.
    Shading s = Shading::Flat;
    CHECK(!parseShading("phong", s) && s == Shading::Flat);
    CHECK(parseShading("DEFAULT", s) && s == Shading::Default);
    std::filesystem::remove(path);
}

// Parts that all carry one custom Lit Sphere: the project embeds it once, loads it with one decode.
static void crowdOfParts(int n) {
    // Many Parts naming one attachment decode it once; an attachment that is not a PNG (an EXR allocates its whole
    // float image before any size check) is never decoded: those Parts use the scene's material.
    CommandRegistry reg;
    std::string err;
    using Clock = std::chrono::steady_clock;
    auto lap = [&](const char* what, Clock::time_point& t) {
        const auto now = Clock::now();
        if (n >= 500) std::fprintf(stderr, "  crowd of %d Parts: %-20s %6.2f s\n", n, what, std::chrono::duration<double>(now - t).count());
        t = now;
    };
    Clock::time_point t = Clock::now();
    Document crowd = makeDoc(makeIcosphere(1));
    for (int i = 1; i < n; ++i) CHECK(reg.execute(crowd, "part_append", {{"type", std::string("cube")}}).ok);
    lap("part_append x n", t);
    CustomLitSphere one;
    one.name = "Crowd Gold";
    one.size = 16;
    one.rgba.assign(16 * 16 * 4, 90);
    for (size_t k = 3; k < one.rgba.size(); k += 4) one.rgba[k] = 255;
    one.hash = 0;
    addCustomLitSphere(one);
    CHECK(reg.execute(crowd, "part_material", {{"material", std::string("Crowd Gold")}, {"all", true}}).ok);
    lap("part_material all", t);
    const std::string crowdPath = tempPath("sf_project_part_material_crowd.sfproj");
    CHECK(saveProject(crowdPath, crowd, err));
    lap("saveProject", t);
    clearCustomLitSpheres();
    const size_t decodesBefore = litSphereDecodeCount();
    Document crowdBack;
    CHECK(loadProject(crowdPath, crowdBack, err));
    lap("loadProject", t);
    CHECK(litSphereDecodeCount() - decodesBefore == 1);
    CHECK(crowdBack.partCount() == n);
    CHECK(isCustomLitSphere(crowdBack.parts[0].litsphere) && crowdBack.parts[size_t(n - 1)].litsphere == crowdBack.parts[0].litsphere);
    clearCustomLitSpheres();
    addCustomLitSphere(one);
    CHECK(reg.execute(crowd, "part_material", {{"material", std::string("Crowd Gold")}, {"all", true}}).ok);
    crowd.projectFiles[litsphereAttachmentName("Crowd Gold")] = {0x76, 0x2f, 0x31, 0x01, 2, 0, 0, 0, 0, 0, 0, 0}; // an EXR header
    CHECK(saveProject(crowdPath, crowd, err));
    clearCustomLitSpheres();
    const size_t decodesExr = litSphereDecodeCount();
    Document exrBack;
    CHECK(loadProject(crowdPath, exrBack, err));
    CHECK(litSphereDecodeCount() == decodesExr);
    CHECK(exrBack.parts[0].litsphere == kLitSphereScene && exrBack.parts[size_t(n - 1)].litsphere == kLitSphereScene);
    clearCustomLitSpheres();
    std::filesystem::remove(crowdPath);
}

TEST(project_part_material) {
    // A Lit Sphere material per Part (part_material): the scene's by default, a built-in by name, Studio, refused names;
    // copies inherit it; an optional project key, so files without it (and older readers) are unaffected.
    CommandRegistry reg;
    Document doc = makeDoc(makeIcosphere(1));
    CHECK(reg.execute(doc, "part_append", {{"type", std::string("cube")}}).ok);
    CHECK(doc.activePartInfo().litsphere == kLitSphereScene);
    CHECK(doc.partLitSphere(1, 3) == 3); // follows the scene's
    CHECK(reg.execute(doc, "part_material", {{"material", std::string("Chrome")}}).ok);
    const int chrome = findLitSphere("Chrome");
    CHECK(chrome >= 0 && doc.parts[1].litsphere == chrome && doc.partLitSphere(1, 3) == chrome);
    CHECK(reg.execute(doc, "part_material", {{"material", std::string("studio")}, {"index", 0.0}}).ok);
    CHECK(doc.parts[0].litsphere == -1);
    CHECK(!reg.execute(doc, "part_material", {{"material", std::string("Nonesuch")}}).ok);
    CHECK(doc.parts[1].litsphere == chrome);
    CHECK(reg.execute(doc, "part_duplicate").ok); // the copy keeps it
    CHECK(doc.partCount() == 3 && doc.activePartInfo().litsphere == chrome);
    doc.modified = false;
    CHECK(reg.execute(doc, "part_material", {{"material", std::string("scene")}}).ok);
    CHECK(doc.activePartInfo().litsphere == kLitSphereScene && doc.modified);
    CHECK(reg.execute(doc, "part_material", {{"material", std::string("Bronze")}, {"all", true}}).ok); // every Part at once
    CHECK(doc.parts[0].litsphere == findLitSphere("Bronze") && doc.parts[1].litsphere == findLitSphere("Bronze"));
    CHECK(reg.execute(doc, "part_material", {{"material", std::string("scene")}, {"all", true}}).ok);
    CHECK(doc.parts[0].litsphere == kLitSphereScene && doc.parts[1].litsphere == kLitSphereScene);
    CHECK(reg.execute(doc, "part_material", {{"material", std::string("Chrome")}, {"index", 1.0}}).ok);
    CHECK(reg.execute(doc, "part_material", {{"material", std::string("Red Wax")}}).ok);

    // A custom Lit Sphere a Part uses travels inside the project (the app puts its PNG in projectFiles, as for the scene's)
    // and comes back by its pixels, added for the session when this machine lacks it.
    CustomLitSphere custom;
    custom.name = "Part Gold";
    custom.size = 16; // (the smallest a Lit Sphere image may be)
    custom.rgba.assign(16 * 16 * 4, 200);
    for (size_t i = 0; i < custom.rgba.size(); i += 4) custom.rgba[i] = uint8_t(i), custom.rgba[i + 3] = 255;
    custom.hash = 0; // (addCustomLitSphere hashes the pixels: the project finds the Lit Sphere again by them)
    const int gold = addCustomLitSphere(custom);
    CHECK(reg.execute(doc, "part_material", {{"material", std::string("Part Gold")}, {"index", 0.0}}).ok);
    CHECK(doc.parts[0].litsphere == gold);
    // (saveProject embeds its PNG itself: nothing in projectFiles here, as a headless or Python save)

    const std::string path = tempPath("sf_project_part_material.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 3);
    CHECK(back.parts[0].litsphere == gold && back.parts[1].litsphere == chrome && back.parts[2].litsphere == findLitSphere("Red Wax"));
    // The same file on a machine without Part Gold: it joins the session's Lit Spheres under its name, from the attachment.
    clearCustomLitSpheres();
    CHECK(findLitSphere("Part Gold") < 0);
    Document other;
    CHECK(loadProject(path, other, err));
    CHECK(other.parts[0].litsphere >= 0 && isCustomLitSphere(other.parts[0].litsphere) &&
          std::string(litsphereName(other.parts[0].litsphere)) == "Part Gold");
    CHECK(other.parts[1].litsphere == chrome && other.parts[2].litsphere == findLitSphere("Red Wax"));
    clearCustomLitSpheres();
    std::filesystem::remove(path);

    // A file whose Parts each carry their own custom Lit Sphere adds at most 16 of them; the rest use the scene's material.
    Document many = makeDoc(makeIcosphere(1));
    for (int i = 1; i < 20; ++i) CHECK(reg.execute(many, "part_append", {{"type", std::string("cube")}}).ok);
    for (int i = 0; i < 20; ++i) {
        CustomLitSphere c;
        c.name = "Cap " + std::to_string(i);
        c.size = 16;
        c.rgba.assign(16 * 16 * 4, uint8_t(10 + i * 5));
        for (size_t k = 3; k < c.rgba.size(); k += 4) c.rgba[k] = 255;
        c.hash = 0;
        const int idx = addCustomLitSphere(c);
        CHECK(reg.execute(many, "part_material", {{"material", c.name}, {"index", double(i)}}).ok && many.parts[size_t(i)].litsphere == idx);
    }
    const std::string manyPath = tempPath("sf_project_part_material_many.sfproj");
    CHECK(saveProject(manyPath, many, err));
    clearCustomLitSpheres();
    Document manyBack;
    CHECK(loadProject(manyPath, manyBack, err));
    int own = 0;
    for (int i = 0; i < 20; ++i) own += manyBack.parts[size_t(i)].litsphere != kLitSphereScene ? 1 : 0;
    CHECK(own == 16 && manyBack.parts[19].litsphere == kLitSphereScene);
    clearCustomLitSpheres();
    std::filesystem::remove(manyPath);

    crowdOfParts(100);

    // The scene's own attachment is read by the same helper (PanelProject.cpp): PNG only, an EXR header is not decoded.
    const std::vector<uint8_t> exrHeader = {0x76, 0x2f, 0x31, 0x01, 2, 0, 0, 0, 0, 0, 0, 0};
    CustomLitSphere one;
    one.name = "Scene Gold";
    one.size = 16;
    one.rgba.assign(16 * 16 * 4, 90);
    for (size_t k = 3; k < one.rgba.size(); k += 4) one.rgba[k] = 255;
    one.hash = 0;
    CustomLitSphere refused;
    const size_t decodesPng = litSphereDecodeCount();
    CHECK(!decodeLitSpherePng(exrHeader, refused, err) && litSphereDecodeCount() == decodesPng);
    std::vector<uint8_t> png;
    addCustomLitSphere(one);
    CHECK(encodeLitSpherePng(findLitSphere("Scene Gold"), png) && isPngBytes(png.data(), png.size()));
    CHECK(decodeLitSpherePng(png, refused, err) && litSphereDecodeCount() == decodesPng + 1);
    clearCustomLitSpheres();
}

TEST(nightly_project_part_material_crowd) {
    crowdOfParts(1000); // phase times on stderr: the unit test runs 100 (macOS ran 1000 over its 150 s budget)
}

TEST(project_attachments) {
    // Document::projectFiles (an embedded custom Lit Sphere): saved under attachments/ and loaded back byte for byte;
    // names that could escape the folder are not written.
    Document doc = makeDoc(makeIcosphere(1));
    doc.projectFiles["litspheres/Green Gold.png"] = {1, 2, 3, 250};
    doc.projectFiles["../evil.png"] = {9};
    doc.projectFiles["empty.bin"] = {};
    const std::string path = tempPath("sf_project_attachments.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    back.projectFiles["stale"] = {7};
    CHECK(loadProject(path, back, err));
    CHECK(back.projectFiles.size() == 2);
    CHECK(back.projectFiles["litspheres/Green Gold.png"] == std::vector<uint8_t>({1, 2, 3, 250}));
    CHECK(back.projectFiles.count("empty.bin") == 1 && back.projectFiles.count("../evil.png") == 0);
    CHECK(!back.projectSettings.has("attachments")); // a core key, not an app setting
    std::filesystem::remove(path);
}

TEST(project_version_handling) {
    Document doc = makeDoc(makeIcosphere(1));
    const std::string path = tempPath("sf_project_version.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    const std::string manifest = readManifest(path);
    const std::string v = std::to_string(kProjectBaseWriteVersion); // nothing in it needs a newer format
    CHECK(kProjectVersion >= 7);
    CHECK(manifest.find("\"version\": " + v) != std::string::npos || manifest.find("\"version\":" + v) != std::string::npos);
    CHECK(manifest.find("app_version") != std::string::npos);

    // Unknown fields (top level and inside the mesh) are ignored.
    CHECK(editManifest(path, [](Json& j) {
        j.set("shiny_new_thing", Json::object());
        editFirstMesh(j, [](Json& mesh) { mesh.set("creases", "future blob"); });
    }));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.mesh.positions == doc.mesh.positions);

    // Version 2 (SculptForge 0.4, before textures) still loads.
    CHECK(editManifest(path, [](Json& j) { j.set("version", 2); }));
    Document v2;
    CHECK(loadProject(path, v2, err));
    CHECK(v2.mesh.positions == doc.mesh.positions && !v2.mesh.texture);

    // A newer format is refused with a clear message and leaves the document alone.
    CHECK(editManifest(path, [](Json& j) {
        j.set("version", kProjectVersion + 1);
        j.set("app_version", "9.9.9");
    }));
    Document keep = makeDoc(makePlane(4));
    const size_t tris = keep.mesh.triangleCount();
    err.clear();
    CHECK(!loadProject(path, keep, err));
    CHECK(err.find("newer") != std::string::npos && err.find("9.9.9") != std::string::npos);
    CHECK(keep.mesh.triangleCount() == tris);

    // Not a project / corrupt blob.
    CHECK(editManifest(path, [](Json& j) { j.set("format", "something else"); }));
    CHECK(!loadProject(path, keep, err));
    CHECK(saveProject(path, doc, err));
    CHECK(editManifest(path, [](Json& j) {
        editFirstMesh(j, [](Json& mesh) { mesh.set("vertex_count", mesh["vertex_count"].asNumber() + 1); });
    }));
    err.clear();
    CHECK(!loadProject(path, keep, err) && !err.empty());
    CHECK(keep.mesh.triangleCount() == tris);
    std::filesystem::remove(path);
}

// A project with an empty Part list (the scene settings, lights and views, no models) opens as an empty scene.
TEST(project_empty_part_list_loads_and_round_trips) {
    Document doc = makeDoc(makeIcosphere(1));
    doc.projectSettings.set("future_feature", "kept");
    const std::string path = tempPath("sf_project_no_parts.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    CHECK(editManifest(path, [](Json& j) { j.set("parts", Json::array()); }));
    Document back = makeDoc(makePlane(4));
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 1 && back.mesh.triangleCount() == 0 && back.mesh.positions.empty());
    CHECK(back.projectSettings["future_feature"].asString() == "kept");
    CHECK(!back.dirty());

    // Saved again, it comes back the same.
    const std::string again = tempPath("sf_project_no_parts_again.sfproj");
    CHECK(saveProject(again, back, err));
    Document twice;
    CHECK(loadProject(again, twice, err));
    CHECK(twice.partCount() == 1 && twice.mesh.triangleCount() == 0);
    CHECK(twice.projectSettings["future_feature"].asString() == "kept");

    // A Part list that is missing or not a list is still refused.
    CHECK(editManifest(path, [](Json& j) { j.set("parts", "none"); }));
    Document keep = makeDoc(makePlane(4));
    err.clear();
    CHECK(!loadProject(path, keep, err) && !err.empty());
    CHECK(keep.mesh.triangleCount() == makePlane(4).triangleCount());
    std::filesystem::remove(path);
    std::filesystem::remove(again);
}

TEST(project_dirty_tracking) {
    CommandRegistry reg;
    Document doc;
    CHECK(reg.execute(doc, "new_sphere", {{"subdivisions", 2.0}}).ok);
    CHECK(!doc.dirty());
    CHECK(reg.execute(doc, "subdivide").ok);
    CHECK(doc.dirty());
    const std::string path = tempPath("sf_project_dirty.sfproj");
    CHECK(reg.execute(doc, "save_project", {{"path", path}}).ok);
    CHECK(!doc.dirty());
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.dirty());
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.dirty()); // redo is a change too (conservative)
    doc.markClean();
    doc.mesh.ensureMask();
    doc.undo.push(UndoRecord::captureMask(doc.mesh, "Mask All")); // e.g. a command another feature adds
    CHECK(doc.dirty());
    doc.markClean();
    CHECK(reg.execute(doc, "layer_add", {{"name", std::string("L")}}).ok);
    CHECK(doc.dirty());
    doc.markClean();
    CHECK(reg.execute(doc, "layer_set_weight", {{"index", 0.0}, {"weight", 0.5}}).ok);
    CHECK(doc.dirty());
    doc.markClean();
    CHECK(reg.execute(doc, "mesh_to_splats", {{"count", 1000.0}}).ok);
    CHECK(doc.dirty());
    CHECK(reg.execute(doc, "open", {{"path", path}}).ok);
    CHECK(!doc.dirty());
    std::filesystem::remove(path);
}

TEST(project_recent_files_logic) {
    std::vector<std::string> list;
    list = addRecentFile(list, "/a.sfproj");
    list = addRecentFile(list, "/b.obj");
    list = addRecentFile(list, "/a.sfproj"); // moves to the front, no duplicate
    CHECK((list == std::vector<std::string>{"/a.sfproj", "/b.obj"}));
    list = addRecentFile(list, "");
    CHECK(list.size() == 2);
    for (int i = 0; i < 15; ++i) list = addRecentFile(list, "/f" + std::to_string(i));
    CHECK(list.size() == kMaxRecentFiles);
    CHECK(list.front() == "/f14" && list.back() == "/f5");
    CHECK(addRecentFile({"x", "y", "z"}, "w", 2) == (std::vector<std::string>{"w", "x"}));

    auto pruned = pruneRecentFiles({"/keep1", "/gone", "", "/keep1", "/keep2"},
                                   [](const std::string& p) { return p != "/gone"; });
    CHECK((pruned == std::vector<std::string>{"/keep1", "/keep2"}));
    CHECK(pruneRecentFiles({"/x"}, [](const std::string&) { return false; }).empty());
}

TEST(project_save_version_up_names) {
    const auto none = [](const std::string&) { return false; };
    CHECK(nextVersionPath("/w/Dragon.sfproj", none) == "/w/Dragon_v002.sfproj"); // no number yet: the second version
    CHECK(nextVersionPath("/w/Dragon_v002.sfproj", none) == "/w/Dragon_v003.sfproj");
    CHECK(nextVersionPath("/w/Dragon_v009.sfproj", none) == "/w/Dragon_v010.sfproj");
    CHECK(nextVersionPath("/w/Dragon_v2.sfproj", none) == "/w/Dragon_v3.sfproj"); // the digits keep their width
    CHECK(nextVersionPath("C:\\w\\Dragon_v002.sfproj", none) == "C:\\w\\Dragon_v003.sfproj");
    CHECK(nextVersionPath("/w/Dragon 2.sfproj", none) == "/w/Dragon 2_v002.sfproj"); // another number is part of the name
    CHECK(nextVersionPath("Dragon.sfproj", none) == "Dragon_v002.sfproj");
    // Never an existing name: taken ones are skipped.
    const auto taken = [](const std::string& p) { return p == "/w/Dragon_v003.sfproj" || p == "/w/Dragon_v004.sfproj"; };
    CHECK(nextVersionPath("/w/Dragon_v002.sfproj", taken) == "/w/Dragon_v005.sfproj");
    CHECK(nextVersionPath("/w/Dragon_v001.sfproj", [](const std::string& p) { return p != "/w/Dragon_v100.sfproj"; }) == "/w/Dragon_v100.sfproj");
    CHECK(nextVersionPath("/w/", none).empty());
    CHECK(nextVersionPath("", none).empty());
    CHECK(nextVersionPath("/w/Dragon.sfproj", [](const std::string&) { return true; }).empty()); // all taken: no name
}

TEST(project_save_obj_is_an_export) {
    // OBJ drops the mask, groups, visibility and layers: it must not mark the project saved.
    CommandRegistry reg;
    Document doc = makeRichDoc();
    const std::string proj = tempPath("sf_export_obj.sfproj"), obj = tempPath("sf_export_obj.obj");
    CHECK(reg.execute(doc, "save_project", {{"path", proj}}).ok);
    CHECK(reg.execute(doc, "mask_clear").ok);
    CHECK(doc.dirty());
    CHECK(reg.execute(doc, "save_obj", {{"path", obj}}).ok);
    CHECK(std::filesystem::exists(obj));
    CHECK(doc.dirty() && doc.path == proj);
    CHECK(!reg.execute(doc, "save_obj").ok); // never writes an OBJ over the .sfproj
    std::filesystem::remove(proj);
    std::filesystem::remove(obj);
}

TEST(project_save_adds_extension_to_any_other_extension) {
    CommandRegistry reg;
    Document doc = makeRichDoc();
    const std::string asked = tempPath("sf_project_head.obj");
    std::filesystem::remove(asked);
    CHECK(reg.execute(doc, "save_project", {{"path", asked}}).ok);
    CHECK(!std::filesystem::exists(asked)); // the user's OBJ is untouched
    CHECK(doc.path == asked + kProjectExtension && isProjectPath(doc.path));
    CHECK(std::filesystem::exists(doc.path));
    std::filesystem::remove(doc.path);
}

TEST(project_save_visible_parts_keeps_only_shown_parts) {
    CommandRegistry reg;
    Document doc = makeDoc(makeIcosphere(1));
    doc.parts[0].name = "Body";
    doc.addPart(makeIcosphere(1), "Hidden");
    doc.addPart(makeIcosphere(2), "Head");
    const int copy = doc.linkedDuplicate(2, glm::vec3(1, 0, 0)); // a linked copy of Head, after it
    CHECK(copy >= 0);
    const uint32_t folder = doc.addPartFolder("Face");
    doc.setPartFolder(doc.findPart("Head"), folder);
    doc.parts[size_t(doc.findPart("Hidden"))].visible = false;
    doc.activePart = doc.findPart("Hidden"); // the active Part is hidden: the copy opens on the first Part

    const std::string path = tempPath("sf_project_visible.sfproj");
    std::filesystem::remove(path);
    const int partsBefore = doc.partCount();
    CommandResult r = reg.execute(doc, "save_visible_parts", {{"path", path}});
    CHECK(r.ok && std::filesystem::exists(path));
    CHECK(doc.path.empty() && doc.partCount() == partsBefore && doc.parts[size_t(doc.findPart("Hidden"))].data); // untouched

    Document back;
    std::string err;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == partsBefore - 1 && back.findPart("Hidden") < 0 && back.findPart("Body") >= 0);
    const int head = back.findPart("Head");
    CHECK(head >= 0 && back.partFolders.size() == 1 && back.partFolderIndex(back.parts[size_t(head)].folder) >= 0);
    int linked = 0; // the copy still shares Head's mesh
    for (int i = 0; i < back.partCount(); ++i)
        if (i != head && back.parts[size_t(i)].data == back.parts[size_t(head)].data) ++linked;
    CHECK(linked == 1 && back.activePart == 0);

    // Nothing visible: nothing to write, and no file made.
    std::filesystem::remove(path);
    for (Part& p : doc.parts) p.visible = false;
    CHECK(!reg.execute(doc, "save_visible_parts", {{"path", path}}).ok && !std::filesystem::exists(path));
    CHECK(!reg.execute(doc, "save_visible_parts").ok); // a path is required
}

namespace {

// A plane with planar UVs and a 512 texture (texture tests have their own helpers; this one is enough here).
Document texturedDoc() {
    Mesh m = makePlane(8);
    const AABB b = m.bounds();
    m.uvs.resize(m.triangleCount() * 3);
    for (size_t t = 0; t < m.triangleCount(); ++t)
        for (int c = 0; c < 3; ++c) {
            const glm::vec3 p = m.positions[m.triangles[t][c]];
            m.uvs[t * 3 + size_t(c)] = glm::vec2((p.x - b.min.x) / b.extent().x, (p.z - b.min.z) / b.extent().z);
        }
    m.texture = makeTexture(512, 512);
    m.paintToTexture = true;
    return makeDoc(std::move(m));
}

} // namespace

// Save Visible Parts As keeps what a full save keeps for each visible Part: texture with its material channels (roughness,
// metallic...), vertex colour, shading, transform. Compared field by field against the full save, reloaded.
TEST(project_save_visible_parts_keeps_every_part_material_field_of_the_full_save) {
    CommandRegistry reg;
    Document doc = makeDoc(makeIcosphere(1));
    doc.parts[0].name = "Hidden";
    Mesh horn = makeIcosphere(2);
    horn.colors.assign(horn.vertexCount(), glm::vec3(0.8f, 0.1f, 0.1f)); // plain vertex colour
    horn.colors[3] = glm::vec3(0.2f, 0.9f, 0.4f);
    horn.uvs.assign(horn.triangleCount() * 3, glm::vec2(0.5f));
    for (size_t i = 0; i < horn.uvs.size(); ++i) horn.uvs[i] = glm::vec2(float(i % 7) / 7.0f, float(i % 11) / 11.0f);
    horn.texture = makeTexture(512, 512);
    horn.paintToTexture = true;
    PaintTexture& t = *horn.texture;
    for (Channel c : {Channel::Roughness, Channel::Metallic}) setChannelEnabled(t, c, true);
    const float shiny[1] = {0.1f}, metal[1] = {1.0f};
    for (int y = 40; y < 120; ++y)
        for (int x = 60; x < 140; ++x) {
            t.channels[size_t(Channel::Roughness)].base.setValues(x, y, shiny);
            t.channels[size_t(Channel::Metallic)].base.setValues(x, y, metal);
        }
    doc.addPart(std::move(horn), "Horn");
    doc.parts[size_t(doc.findPart("Horn"))].shading = Shading::Flat;
    doc.parts[size_t(doc.findPart("Hidden"))].visible = false;

    const std::string full = tempPath("sf_project_vis_full.sfproj"), vis = tempPath("sf_project_vis_copy.sfproj");
    std::string err;
    CHECK(saveProject(full, doc, err));
    CHECK(reg.execute(doc, "save_visible_parts", {{"path", vis}}).ok);
    Document a, b;
    CHECK(loadProject(full, a, err) && loadProject(vis, b, err));
    const int ia = a.findPart("Horn"), ib = b.findPart("Horn");
    CHECK(ia >= 0 && ib >= 0 && b.findPart("Hidden") < 0);
    if (ia >= 0 && ib >= 0) {
        const Part& pa = a.parts[size_t(ia)];
        const Part& pb = b.parts[size_t(ib)];
        const Mesh& ma = a.partMesh(ia);
        const Mesh& mb = b.partMesh(ib);
        CHECK(pb.shading == Shading::Flat && pb.shading == pa.shading && pb.visible == pa.visible);
        CHECK(mb.hasColors() && mb.colors == ma.colors);
        CHECK(mb.texture && ma.texture && hasMaterialChannels(*mb.texture));
        if (mb.texture && ma.texture) {
            CHECK(enabledChannelMask(*mb.texture) == enabledChannelMask(*ma.texture));
            CHECK(mb.paintToTexture == ma.paintToTexture);
            for (Channel c : {Channel::Roughness, Channel::Metallic})
                CHECK(mb.texture->channels[size_t(c)].base.sameTexels(ma.texture->channels[size_t(c)].base));
            CHECK(channelImage(*mb.texture, Channel::Roughness).sameTexels(channelImage(*ma.texture, Channel::Roughness)));
        }
    }
    std::filesystem::remove(full);
    std::filesystem::remove(vis);
}

TEST(project_texture_without_material_channels_writes_format_6) {
    Document doc = texturedDoc();
    addTextureLayer(*doc.mesh.texture, "Layer 1");
    const std::string path = tempPath("sf_project_v6_texture.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Json manifest;
    CHECK(Json::parse(readManifest(path), manifest, err));
    CHECK(manifest["version"].asNumber() == 6);
    CHECK(!manifest["parts"][0]["texture"].has("pbr"));
    // A format 6 texture project loads with no material channels.
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.mesh.texture && back.mesh.texture->layers.size() == 1 && !hasMaterialChannels(*back.mesh.texture));
    std::filesystem::remove(path);
}

TEST(project_material_channels_round_trip_as_format_7) {
    Document doc = texturedDoc();
    PaintTexture& t = *doc.mesh.texture;
    for (Channel c : {Channel::Roughness, Channel::Metallic, Channel::Normal, Channel::Height, Channel::Emissive}) setChannelEnabled(t, c, true);
    t.heightNormalStrength = 2.5f;
    const float rough[1] = {0.125f}, height[1] = {0.700012f};
    for (int y = 100; y < 180; ++y)
        for (int x = 100; x < 180; ++x) {
            t.channels[size_t(Channel::Roughness)].base.setValues(x, y, rough);
            t.channels[size_t(Channel::Height)].base.setValues(x, y, height);
        }
    addTextureLayer(t, "Scratches");
    LayerChannel& ln = t.layers[0].channels[size_t(Channel::Normal)];
    ln.blend = kBlendNormalCombine;
    ln.opacity = 0.75f;
    const float n4[4] = {0.7f, 0.5f, 0.9f, 1.0f};
    ln.image.setValues(300, 300, n4);
    t.layers[0].channels[size_t(Channel::Metallic)].enabled = false;
    t.layers[0].channels[0].enabled = false;
    compositeTextureAll(t);
    const std::string path = tempPath("sf_project_v7_pbr.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Json manifest;
    CHECK(Json::parse(readManifest(path), manifest, err));
    CHECK(manifest["version"].asNumber() == 7);
    CHECK(manifest["parts"][0]["texture"]["pbr"]["channels"].size() == 5);
    Document back;
    CHECK(loadProject(path, back, err));
    const PaintTexture& b = *back.mesh.texture;
    CHECK(enabledChannelMask(b) == enabledChannelMask(t));
    CHECK(b.heightNormalStrength == 2.5f);
    for (Channel c : {Channel::Roughness, Channel::Metallic, Channel::Normal, Channel::Height, Channel::Emissive})
        CHECK(b.channels[size_t(c)].base.sameTexels(t.channels[size_t(c)].base));
    CHECK(std::abs(b.channels[size_t(Channel::Height)].base.value(150, 150) - 0.700012f) < 2e-5f); // 16 bits kept
    CHECK(b.layers.size() == 1);
    CHECK(b.layers[0].channels[size_t(Channel::Normal)].blend == kBlendNormalCombine);
    CHECK(b.layers[0].channels[size_t(Channel::Normal)].opacity == 0.75f);
    CHECK(!b.layers[0].channels[size_t(Channel::Metallic)].enabled);
    CHECK(!b.layers[0].channels[0].enabled);
    CHECK(b.layers[0].channels[size_t(Channel::Normal)].image.sameTexels(ln.image));
    CHECK(b.layers[0].channels[size_t(Channel::Roughness)].image.empty()); // transparent layer channels store nothing
    CHECK(channelImage(b, Channel::Normal).sameTexels(channelImage(t, Channel::Normal)));
    // Sparse: the unpainted channels cost a few bytes in the file.
    CHECK(std::filesystem::file_size(path) < 400 * 1024);
    // Turning every channel off goes back to format 6.
    for (Channel c : {Channel::Roughness, Channel::Metallic, Channel::Normal, Channel::Height, Channel::Emissive})
        setChannelEnabled(*back.mesh.texture, c, false);
    CHECK(saveProject(path, back, err));
    CHECK(Json::parse(readManifest(path), manifest, err));
    CHECK(manifest["version"].asNumber() == 6);
    std::filesystem::remove(path);
}

// A Part's Boolean blend is a radius read from the file: a damaged or hostile one (inf, 1e30, negative, not a number)
// must not reach the Boolean as it is. It is clamped to finite, 0 or more, at most kMaxBooleanBlend.
TEST(project_hostile_boolean_blend) {
    Document doc = makeDoc(makeCube(1));
    doc.parts[0].booleanBlend = 0.25f;
    const std::string path = tempPath("sf_project_blend.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    std::vector<ZipEntry> original;
    CHECK(readStoredZip(path, original, err));
    {
        Document back;
        CHECK(loadProject(path, back, err));
        CHECK(back.parts[0].booleanBlend == 0.25f);
    }
    // The manifest's text with the blend's number replaced by `token` (raw text: JSON has no inf or NaN to write).
    auto loadWith = [&](const std::string& token, float& out) {
        CHECK(writeStoredZip(path, original, 1, err));
        std::vector<ZipEntry> entries = original;
        for (auto& e : entries) {
            if (e.name != "manifest.json") continue;
            std::string text(e.data.begin(), e.data.end());
            const size_t at = text.find("\"boolean_blend\":");
            CHECK(at != std::string::npos);
            if (at == std::string::npos) return false;
            const size_t from = text.find(':', at) + 1;
            size_t to = from;
            while (to < text.size() && text[to] != ',' && text[to] != '}') ++to;
            text.replace(from, to - from, token);
            e.data.assign(text.begin(), text.end());
        }
        CHECK(writeStoredZip(path, entries, 1, err));
        Document back;
        if (!loadProject(path, back, err)) return false; // (a file that does not parse is refused: also fine)
        out = back.parts[0].booleanBlend;
        return true;
    };
    for (const char* token : {"1e300", "1e999", "-1e999", "1e30", "-1", "-0.5", "0.5", "\"x\"", "null", "NaN", "Infinity"}) {
        float blend = -1.0f;
        if (!loadWith(token, blend)) continue;
        CHECK(std::isfinite(blend));
        CHECK(blend >= 0.0f);
        CHECK(blend <= float(kMaxBooleanBlend));
    }
    float blend = -1.0f;
    CHECK(loadWith("1e300", blend) && blend == float(kMaxBooleanBlend));
    CHECK(loadWith("-1", blend) && blend == 0.0f);
    CHECK(loadWith("0.5", blend) && blend == 0.5f);
    std::filesystem::remove(path);
}

// Edge creases (#108) are an optional blob: values out of range are clamped, a damaged blob (wrong layout, count,
// size, missing file) is left out with a notice and the project still opens; another form of the key is ignored.
TEST(project_hostile_edge_creases) {
    Document doc = makeDoc(makeCube(1));
    std::vector<float>& c = doc.mesh.ensureCreases();
    c[0] = std::nanf("");
    c[1] = INFINITY;
    c[2] = -3.0f;
    c[3] = 7.0f;
    c[4] = 0.5f;
    const std::string path = tempPath("sf_project_creases.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    {
        Document back;
        CHECK(loadProject(path, back, err));
        CHECK(back.mesh.creases.size() == doc.mesh.triangleCount() * 3);
        if (back.mesh.creases.size() > 4)
            CHECK(back.mesh.creases[0] == 0.0f && back.mesh.creases[1] == 1.0f && back.mesh.creases[2] == 0.0f &&
                  back.mesh.creases[3] == 1.0f && back.mesh.creases[4] == 0.5f);
        CHECK(back.notice.find("edge creases") == std::string::npos);
    }
    std::vector<ZipEntry> original;
    CHECK(readStoredZip(path, original, err));
    auto damaged = [&](const std::function<void(Json&)>& edit, bool truncate = false) {
        CHECK(writeStoredZip(path, original, 1, err));
        if (truncate) {
            std::vector<ZipEntry> entries = original;
            for (auto& e : entries)
                if (e.name.ends_with("creases.bin")) e.data.resize(e.data.size() / 2);
            CHECK(writeStoredZip(path, entries, 1, err));
        }
        CHECK(editManifest(path, [&](Json& j) { editFirstMesh(j, edit); }));
        Document back;
        const bool loaded = loadProject(path, back, err);
        CHECK(loaded);
        CHECK(back.mesh.positions == doc.mesh.positions);
        CHECK(!back.mesh.hasCreases());
        return back.notice;
    };
    auto setField = [](const char* key, Json value) {
        return [key, value](Json& mesh) {
            Json cr = mesh["creases"];
            cr.set(key, value);
            mesh.set("creases", std::move(cr));
        };
    };
    for (double count : {5.0, -36.0, 1e18, 72.5})
        CHECK(damaged(setField("count", Json(count))).find("edge creases") != std::string::npos);
    CHECK(damaged(setField("type", Json("u8"))).find("edge creases") != std::string::npos);
    CHECK(damaged(setField("components", Json(3.0))).find("edge creases") != std::string::npos);
    CHECK(damaged(setField("file", Json("parts/0/mesh/nothing.bin"))).find("edge creases") != std::string::npos);
    CHECK(damaged([](Json&) {}, true).find("edge creases") != std::string::npos); // truncated blob
    CHECK(damaged([](Json& mesh) { mesh.set("creases", Json(12.0)); }).find("edge creases") == std::string::npos); // not a blob: ignored
    std::filesystem::remove(path);
}

// A Part's frame (Mesh::frame): an optional per-Part field, "frame" = {"axes": 9 numbers, "origin": 3, "scale": 1}.
TEST(project_part_frame_round_trip_and_old_files) {
    const glm::mat3 turned = glm::mat3_cast(glm::angleAxis(glm::radians(15.0f), glm::vec3(0, 1, 0)) *
                                            glm::angleAxis(glm::radians(5.0f), glm::vec3(1, 0, 0)));
    Document doc;
    doc.setMesh(makeIcosphere(2));
    doc.mesh.frame.axes = turned;
    doc.mesh.frame.origin = glm::vec3(1.5f, -2.0f, 0.25f);
    doc.mesh.frame.scale = 1.75f;
    const std::string path = tempPath("sf_project_frame.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Json manifest;
    CHECK(Json::parse(readManifest(path), manifest, err));
    CHECK(manifest["parts"][0]["frame"]["axes"].size() == 9);
    CHECK(manifest["parts"][0]["frame"]["origin"].size() == 3);
    Document back;
    CHECK(loadProject(path, back, err));
    for (int c = 0; c < 3; ++c) CHECK(glm::length(back.mesh.frame.axes[c] - turned[c]) < 1e-6f);
    CHECK(back.mesh.frame.origin == doc.mesh.frame.origin);
    CHECK(back.mesh.frame.scale == 1.75f);

    // An identity frame writes no field (the file is the same as before the field existed), and a file without it (every older
    // file) loads with the identity frame.
    Document plain;
    plain.setMesh(makeIcosphere(2));
    const std::string plainPath = tempPath("sf_project_frame_plain.sfproj");
    CHECK(saveProject(plainPath, plain, err));
    CHECK(Json::parse(readManifest(plainPath), manifest, err));
    CHECK(!manifest["parts"][0].has("frame"));
    Document old;
    CHECK(loadProject(plainPath, old, err));
    CHECK(old.mesh.frame.identity());
    // Only the origin or only the scale moved: still written, still read.
    Document moved;
    moved.setMesh(makeIcosphere(2));
    moved.mesh.frame.origin = glm::vec3(0.0f, 3.0f, 0.0f);
    CHECK(saveProject(plainPath, moved, err));
    Document movedBack;
    CHECK(loadProject(plainPath, movedBack, err));
    CHECK(movedBack.mesh.frame.origin == moved.mesh.frame.origin && movedBack.mesh.frame.axes == glm::mat3(1.0f));

    // An older reader looks up only the keys it knows, so a Part with an extra key (what "frame" is to it) loads with its mesh.
    CHECK(editManifest(path, [](Json& j) {
        Json parts = Json::array();
        for (size_t i = 0; i < j["parts"].size(); ++i) {
            Json st = j["parts"][i];
            st.set("future_part_key", "ignored");
            parts.push(std::move(st));
        }
        j.set("parts", std::move(parts));
    }));
    Document tolerant;
    CHECK(loadProject(path, tolerant, err));
    CHECK(tolerant.mesh.positions == doc.mesh.positions);
}

TEST(project_part_frame_reader_takes_only_a_sane_frame) {
    // Damaged or hand-edited values: the identity frame, never a skewed one (nothing throws, nothing reads past an array).
    Document doc;
    doc.setMesh(makeIcosphere(2));
    doc.mesh.frame.axes = glm::mat3_cast(glm::angleAxis(glm::radians(20.0f), glm::vec3(0, 0, 1)));
    const std::string path = tempPath("sf_project_frame_bad.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    auto loadWith = [&](const std::function<Json()>& make) {
        const std::string p = tempPath("sf_project_frame_edit.sfproj");
        CHECK(saveProject(p, doc, err));
        CHECK(editManifest(p, [&](Json& j) {
            Json parts = Json::array();
            for (size_t i = 0; i < j["parts"].size(); ++i) {
                Json st = j["parts"][i];
                st.set("frame", make());
                parts.push(std::move(st));
            }
            j.set("parts", std::move(parts));
        }));
        Document d;
        CHECK(loadProject(p, d, err));
        return d.mesh.frame;
    };
    auto arr = [](std::initializer_list<double> v) {
        Json a = Json::array();
        for (double x : v) a.push(x);
        return a;
    };
    auto frame = [&](Json axes, Json origin, Json scale) {
        Json f = Json::object();
        f.set("axes", std::move(axes));
        f.set("origin", std::move(origin));
        f.set("scale", std::move(scale));
        return f;
    };
    const Json good = arr({1, 0, 0, 0, 1, 0, 0, 0, 1});
    const Json at = arr({1, 2, 3});
    // Sanity: a good frame loads as written.
    CHECK(loadWith([&] { return frame(good, at, Json(2.0)); }).scale == 2.0f);
    const PartFrame identity;
    CHECK(loadWith([&] { return frame(arr({}), at, Json(1.0)); }) == identity);                                    // empty axes
    CHECK(loadWith([&] { return frame(arr({1, 0, 0, 0, 1, 0, 0, 0}), at, Json(1.0)); }) == identity);               // 8 numbers
    CHECK(loadWith([&] { return frame(arr({1, 0, 0, 0, 1, 0, 0, 0, 1, 0}), at, Json(1.0)); }) == identity);         // 10 numbers
    CHECK(loadWith([&] { return frame(arr({1, 0, 0, 0, 1, 0, 0, 0, -1}), at, Json(1.0)); }) == identity);           // reflection
    CHECK(loadWith([&] { return frame(arr({2, 0, 0, 0, 2, 0, 0, 0, 2}), at, Json(1.0)); }) == identity);            // scaled axes
    CHECK(loadWith([&] { return frame(arr({1, 1, 0, 0, 1, 0, 0, 0, 1}), at, Json(1.0)); }) == identity);            // sheared
    CHECK(loadWith([&] { return frame(arr({1e30, 0, 0, 0, 1, 0, 0, 0, 1}), at, Json(1.0)); }) == identity);         // huge
    CHECK(loadWith([&] { return frame(arr({0, 0, 0, 0, 0, 0, 0, 0, 0}), at, Json(1.0)); }) == identity);            // singular
    CHECK(loadWith([&] { return frame(good, arr({1, 2}), Json(1.0)); }) == identity);                              // short origin
    CHECK(loadWith([&] { return frame(good, arr({1, 2, 3, 4}), Json(1.0)); }) == identity);                        // long origin
    CHECK(loadWith([&] { return frame(good, arr({1, 2, 1e30}), Json(1.0)); }) == identity);                        // huge origin
    CHECK(loadWith([&] { Json o = arr({1, 2}); o.push("three"); return frame(good, o, Json(1.0)); }) == identity); // a string
    CHECK(loadWith([&] { return frame(good, at, Json(0.0)); }) == identity);                                       // scale 0
    CHECK(loadWith([&] { return frame(good, at, Json(-2.0)); }) == identity);                                      // negative scale
    CHECK(loadWith([&] { return frame(good, at, Json(1e30)); }) == identity);                                      // huge scale
    CHECK(loadWith([&] { return frame(good, at, Json("big")); }) == identity);                                     // not a number
    CHECK(loadWith([&] { Json f = Json::object(); f.set("axes", good); f.set("origin", at); return f; }) == identity); // no scale
    CHECK(loadWith([&] { return Json("frame"); }) == identity);                                                    // not an object
    CHECK(loadWith([&] { return Json(1.0); }) == identity);
    CHECK(loadWith([&] { return arr({1, 0, 0, 0, 1, 0, 0, 0, 1}); }) == identity);                                 // the old bare array
    // A good value with a little noise is cleaned up to an exact rotation.
    const PartFrame noisy = loadWith([&] { return frame(arr({0.9999, 0.0001, 0, -0.0001, 0.9999, 0, 0, 0, 1}), at, Json(1.0)); });
    const glm::mat3 gram = glm::transpose(noisy.axes) * noisy.axes;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) CHECK(std::abs(gram[i][j] - (i == j ? 1.0f : 0.0f)) < 1e-6f);
    CHECK(glm::determinant(noisy.axes) > 0.99999f);
}

TEST_CASE(project_save_new_file_never_writes_over) {
    const std::string path = (std::filesystem::temp_directory_path() / "sf_new_file_test.sfproj").string();
    std::filesystem::remove(path);
    CommandRegistry registry;
    registerProjectCommands(registry);
    Document doc;
    doc.mesh = makeSphere(2);
    CHECK(registry.run("save_project", doc, {{"path", path}, {"new_file", true}}).ok);
    const auto size = std::filesystem::file_size(path);
    CHECK(size > 0);
    doc.mesh = makeSphere(3);
    const CommandResult again = registry.run("save_project", doc, {{"path", path}, {"new_file", true}});
    CHECK(!again.ok);
    CHECK(std::filesystem::file_size(path) == size);
    std::filesystem::remove(path);
}
