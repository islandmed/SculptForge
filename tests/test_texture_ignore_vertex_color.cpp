// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A texture baked from the vertex paint darkened twice (member #21): the vertex colours multiply the texture on screen
// and in glTF. texture_ignore_vertex_color (Tool > Texture Image > Ignore vertex colour) leaves them out where the
// Part has a texture. Off is how it has always been; one undo step; saved in the project; glTF drops COLOR_0.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Texture.h"
#include "io/GltfIO.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace sf;

namespace {

Document bakedSphere(CommandRegistry& reg) {
    Document doc;
    doc.mesh = makeIcosphere(2);
    doc.mesh.rebuildTopology();
    doc.mesh.recomputeAllNormals();
    CHECK(reg.execute(doc, "uv_auto").ok);
    CHECK(reg.execute(doc, "paint_fill", {{"color", std::string("#808080")}, {"area", std::string("all")}}).ok);
    CHECK(reg.execute(doc, "texture_from_vertexpaint").ok);
    return doc;
}

bool glbHasColor0(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return bytes.find("\"COLOR_0\"") != std::string::npos;
}

} // namespace

TEST(texture_ignore_vertex_color_command_undo_and_default) {
    CommandRegistry reg;
    Document plain;
    plain.mesh = makeIcosphere(1);
    CHECK(!reg.execute(plain, "texture_ignore_vertex_color", {{"ignore", true}}).ok); // no texture: nothing to ignore it for
    Document doc = bakedSphere(reg);
    CHECK(hasTexture(doc.mesh) && doc.mesh.hasColors());
    CHECK(!doc.mesh.texture->ignoreVertexColor); // off: as it always was
    CHECK(reg.execute(doc, "texture_ignore_vertex_color").ok);
    CHECK(!doc.mesh.texture->ignoreVertexColor);
    CHECK(reg.execute(doc, "texture_ignore_vertex_color", {{"ignore", true}}).ok);
    CHECK(doc.mesh.texture->ignoreVertexColor);
    CHECK(doc.undo.undoLabel().find("Vertex Colour") != std::string::npos);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(!doc.mesh.texture->ignoreVertexColor);
    CHECK(doc.undo.redo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.texture->ignoreVertexColor);
    CHECK(doc.mesh.hasColors()); // the vertex colours themselves stay
}

TEST(texture_ignore_vertex_color_is_saved_and_older_projects_load_as_off) {
    CommandRegistry reg;
    Document doc = bakedSphere(reg);
    const std::string offPath = tempPath("sf_test_ignore_color_off.sfproj"), onPath = tempPath("sf_test_ignore_color_on.sfproj");
    CHECK(reg.execute(doc, "save_project", {{"path", offPath}}).ok);
    CHECK(reg.execute(doc, "texture_ignore_vertex_color", {{"ignore", true}}).ok);
    CHECK(reg.execute(doc, "save_project", {{"path", onPath}}).ok);
    Document off, on;
    std::string err;
    CHECK(loadProject(offPath, off, err));
    CHECK(loadProject(onPath, on, err));
    CHECK(off.mesh.texture && !off.mesh.texture->ignoreVertexColor);
    CHECK(on.mesh.texture && on.mesh.texture->ignoreVertexColor);
    std::filesystem::remove(offPath);
    std::filesystem::remove(onPath);
}

TEST(texture_ignore_vertex_color_leaves_color_0_out_of_gltf) {
    CommandRegistry reg;
    Document doc = bakedSphere(reg);
    const std::string path = tempPath("sf_test_ignore_color.glb");
    std::string err;
    CHECK(saveGlb(path, doc.mesh, "Sphere", err));
    CHECK(glbHasColor0(path)); // multiplied: the glTF viewer does the same
    CHECK(reg.execute(doc, "texture_ignore_vertex_color", {{"ignore", true}}).ok);
    CHECK(saveGlb(path, doc.mesh, "Sphere", err));
    CHECK(!glbHasColor0(path));
    std::filesystem::remove(path);
}
