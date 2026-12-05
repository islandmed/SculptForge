// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Cutter presets (core/CutterPresets.h): the promise, measured. Every preset is one closed, outward facing solid of the size
// asked for (its width, its length, its depth below the surface), standing on the surface point with its up along the
// normal; added as a Subtract Part it takes the volume of its own shape from the base and leaves the result closed; a
// bad number changes nothing; a cutter saved from a Part comes back at the size asked.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/CutterPresets.h"
#include "core/MeshBoolean.h"
#include "core/MeshCheck.h"
#include "core/PartBoolean.h"
#include "core/Primitives.h"

#include <cmath>
#include <filesystem>
#include <limits>
#include <map>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

CommandResult run(Document& d, const std::string& name, const Args& args = {}) { return registry().execute(d, name, args); }

bool closedAndOutward(Mesh m) {
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (const glm::uvec3& t : m.triangles)
        for (int e = 0; e < 3; ++e) {
            uint32_t a = t[e], b = t[(e + 1) % 3];
            if (a > b) std::swap(a, b);
            ++edges[{a, b}];
        }
    for (const auto& [k, n] : edges)
        if (n != 2) return false;
    return meshVolume(m) > 0.0;
}

// A cube (-1..1) with a flat top at y = 1: a surface the cut volume can be measured on exactly.
Document slab() {
    Document d;
    d.setMesh(makeCube(4));
    return d;
}

// The deepest point of the newest Part along -normal, and the highest along +normal, from `at`.
void reach(const Document& d, glm::vec3 at, glm::vec3 normal, float& down, float& up) {
    down = 0.0f;
    up = 0.0f;
    for (const glm::vec3& p : d.partMesh(d.partCount() - 1).positions) {
        const float h = glm::dot(p - at, normal);
        down = std::min(down, h);
        up = std::max(up, h);
    }
}

} // namespace

TEST(cutter_presets_are_closed_solids_of_the_size_asked) {
    CHECK(cutterPresets().size() == 5);
    for (const CutterPreset& p : cutterPresets()) {
        Mesh m;
        CutterDims dims;
        CHECK(makeCutterMesh(p.id, 0.2f, 0.0f, 0.0f, m, &dims));
        CHECK(closedAndOutward(m));
        m.rebuildTopology();
        CHECK(checkMesh(m).total() == 0);
        CHECK(std::abs(dims.width - 0.2f) < 1e-6f);
        CHECK(std::abs(dims.depth - 0.2f * p.depth) < 1e-5f);
        const AABB box = m.bounds();
        // The floor is at the depth, and the cutter goes on above the surface so the cut leaves it cleanly.
        CHECK(std::abs(box.min.y + dims.depth) < 1e-5f);
        CHECK(box.max.y > 0.0f);
        // The section at the surface (y = 0): the widest the shape is across and along there. The rings above and below are
        // joined by straight sides, so the section is read off the edges that cross it.
        float atSurface = 0.0f, lengthAtSurface = 0.0f;
        for (const glm::uvec3& t : m.triangles)
            for (int e = 0; e < 3; ++e) {
                const glm::vec3 a = m.positions[t[e]], b = m.positions[t[(e + 1) % 3]];
                if ((a.y > 0.0f) == (b.y > 0.0f) && std::abs(a.y) > 1e-7f && std::abs(b.y) > 1e-7f) continue;
                const float u = std::abs(a.y - b.y) < 1e-9f ? 0.0f : (0.0f - a.y) / (b.y - a.y);
                if (u < -1e-5f || u > 1.0f + 1e-5f) continue;
                const glm::vec3 c = a + (b - a) * std::clamp(u, 0.0f, 1.0f);
                atSurface = std::max(atSurface, 2.0f * std::abs(c.x));
                lengthAtSurface = std::max(lengthAtSurface, 2.0f * std::abs(c.z));
            }
        if (std::string(p.id) == "chamfer_pocket") CHECK(atSurface > 0.2f); // the chamfer widens it at the rim
        else CHECK(std::abs(atSurface - 0.2f) < 1e-4f);
        if (p.length > 0.0f) CHECK(lengthAtSurface > 0.2f * p.length - 1e-4f);
        else CHECK(std::abs(lengthAtSurface - 0.2f) < 1e-3f);
        // Centred on the point: nothing leans to one side.
        CHECK(std::abs(box.min.x + box.max.x) < 1e-5f);
        CHECK(std::abs(box.min.z + box.max.z) < 1e-5f);
        // Length and depth can be set, and a length shorter than the width is the width.
        Mesh custom;
        CHECK(makeCutterMesh(p.id, 0.2f, 0.07f, 0.9f, custom, &dims));
        CHECK(std::abs(dims.depth - 0.07f) < 1e-6f);
        if (p.length > 0.0f) CHECK(std::abs(dims.length - 0.9f) < 1e-6f);
        CHECK(closedAndOutward(custom));
        if (p.length > 0.0f) {
            CHECK(makeCutterMesh(p.id, 0.2f, 0.0f, 0.05f, custom, &dims));
            CHECK(std::abs(dims.length - 0.2f) < 1e-6f);
        }
    }
}

TEST(cutter_presets_refuse_hostile_numbers) {
    Mesh m;
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    CHECK(!makeCutterMesh("teapot", 0.2f, 0.0f, 0.0f, m));
    for (float bad : {0.0f, -1.0f, nan, inf, 1.0e9f}) CHECK(!makeCutterMesh("bore", bad, 0.0f, 0.0f, m));
    for (float bad : {-0.1f, nan, inf}) {
        CHECK(!makeCutterMesh("bore", 0.2f, bad, 0.0f, m));
        CHECK(!makeCutterMesh("slot", 0.2f, 0.0f, bad, m));
    }
    Document d = slab();
    const int parts = d.partCount();
    for (const Args& a : {Args{{"preset", std::string("bore")}, {"size", 0.0}},
                          Args{{"preset", std::string("bore")}, {"size", -0.3}},
                          Args{{"preset", std::string("bore")}, {"size", std::numeric_limits<double>::quiet_NaN()}},
                          Args{{"preset", std::string("bore")}, {"x", std::numeric_limits<double>::infinity()}},
                          Args{{"preset", std::string("bore")}, {"depth", -1.0}},
                          Args{{"preset", std::string("bore")}, {"unit", std::string("furlong")}},
                          Args{{"preset", std::string("teapot")}},
                          Args{{"preset", std::string("bore")}, {"file", std::string("a.obj")}},
                          Args{}})
        CHECK(!run(d, "cutter_preset", a).ok);
    CHECK(d.partCount() == parts);
    CHECK(booleanPartIndices(d).empty()); // a refused cutter leaves the base alone too
}

TEST(cutter_preset_stands_on_the_surface_point_along_the_normal) {
    Document d = slab();
    CommandResult r = run(d, "cutter_preset", {{"preset", std::string("bore")}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"size", 0.4}, {"depth", 0.5}});
    CHECK(r.ok);
    CHECK(r.message.find("400 mm") != std::string::npos); // the readout: scene units are metres
    CHECK(r.message.find("500 mm deep") != std::string::npos);
    CHECK(d.partCount() == 2);
    CHECK(d.activePart == 1);
    CHECK(d.parts[1].boolean == PartBoolean::Subtract);
    CHECK(d.parts[0].boolean == PartBoolean::Add); // nothing took part: the Part cut is the base
    float down = 0.0f, up = 0.0f;
    reach(d, {0, 1, 0}, {0, 1, 0}, down, up);
    CHECK(std::abs(down + 0.5f) < 1e-5f);
    CHECK(up > 0.0f);

    // On a side, along an oblique normal: the same, turned.
    Document s = slab();
    const glm::vec3 n = glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f));
    CHECK(run(s, "cutter_preset", {{"preset", std::string("slot")}, {"x", 1.0}, {"y", 0.0}, {"z", 0.0}, {"nx", double(n.x)}, {"ny", double(n.y)},
                                   {"nz", double(n.z)}, {"size", 0.2}, {"twist", 33.0}}).ok);
    reach(s, {1, 0, 0}, n, down, up);
    CHECK(std::abs(down + 0.1f) < 1e-5f); // the slot's default depth is half its width
    CHECK(up > 0.0f);
    // Its length stands across the surface, not out of it: nothing reaches farther than half the length from the point.
    float far = 0.0f;
    for (const glm::vec3& p : s.partMesh(1).positions) far = std::max(far, glm::length(p - glm::vec3(1, 0, 0)));
    CHECK(far < 0.3f + 0.1f);
    CHECK(far > 0.28f);

    // Straight down on a floor (normal -Y) and with no point given: the middle of the active Part's top.
    Document f = slab();
    CHECK(run(f, "cutter_preset", {{"preset", std::string("groove")}, {"size", 0.1}}).ok);
    const AABB box = f.partMesh(1).bounds();
    CHECK(std::abs(box.center().x) < 1e-5f && std::abs(box.center().z) < 1e-5f);
    CHECK(std::abs(box.min.y - (1.0f - 0.05f)) < 1e-5f);
    Document g = slab();
    CHECK(run(g, "cutter_preset", {{"preset", std::string("bore")}, {"x", 0.0}, {"y", -1.0}, {"z", 0.0}, {"ny", -1.0}, {"size", 0.2}, {"depth", 0.3}}).ok);
    reach(g, {0, -1, 0}, {0, -1, 0}, down, up);
    CHECK(std::abs(down + 0.3f) < 1e-5f);
}

TEST(cutter_long_side_lies_along_the_direction_given) {
    // A drag on the surface: the long side runs along it, whatever the normal; the part of it out of the surface is ignored.
    const glm::vec3 normals[] = {{0, 1, 0}, {0, 0, 1}, glm::normalize(glm::vec3(1, 1, 0)), glm::normalize(glm::vec3(-0.3f, 0.5f, 0.8f)), {0, -1, 0}};
    const glm::vec3 dirs[] = {{1, 0, 0}, {0, 0, 1}, {0.7f, 0.1f, -0.7f}, {0, 1, 0}, {-1, 0.4f, 0.2f}};
    for (const glm::vec3& n : normals)
        for (const glm::vec3& want : dirs) {
            glm::vec3 d = want - n * glm::dot(want, n);
            if (glm::length(d) < 1e-3f) continue;
            d = glm::normalize(d);
            Document doc = slab();
            CHECK(run(doc, "cutter_preset", {{"preset", std::string("groove")}, {"x", 0.0}, {"y", 0.0}, {"z", 0.0}, {"nx", double(n.x)}, {"ny", double(n.y)},
                                             {"nz", double(n.z)}, {"size", 0.1}, {"dx", double(want.x)}, {"dy", double(want.y)}, {"dz", double(want.z)}}).ok);
            // The farthest vertex from the middle along d is half the length (0.8 / 2 = 0.4); across it only the half width.
            float along = 0.0f, across = 0.0f;
            for (const glm::vec3& p : doc.partMesh(1).positions) {
                along = std::max(along, std::abs(glm::dot(p, d)));
                across = std::max(across, std::abs(glm::dot(p, glm::cross(n, d))));
            }
            CHECK(std::abs(along - 0.4f) < 1e-4f);
            CHECK(across < 0.06f);
        }
}

TEST(cutter_preset_subtract_takes_its_own_volume_and_stays_closed) {
    // A bore and a slot are prisms: the part under the surface is depth / (depth + overshoot) of the cutter.
    for (const char* id : {"bore", "slot"}) {
        Document d = slab();
        const double before = meshVolume(d.partMesh(0));
        CHECK(run(d, "cutter_preset", {{"preset", std::string(id)}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"size", 0.4}, {"depth", 0.5}}).ok);
        const double cutter = meshVolume(d.partMesh(1));
        const double over = std::max(0.4 * 0.15, 0.5 * 0.1);
        const double expected = cutter * 0.5 / (0.5 + over);
        CHECK(run(d, "make_boolean_mesh").ok);
        const Mesh& made = d.partMesh(d.activePart);
        const double removed = before - meshVolume(made);
        CHECK(std::abs(removed - expected) < expected * 0.01);
        CHECK(closedAndOutward(made));
        Mesh check = made;
        check.rebuildTopology();
        CHECK(checkMesh(check).total() == 0);
    }
    // The others: something comes off, never more than the cutter holds, and the result is closed.
    for (const char* id : {"countersink", "chamfer_pocket", "groove"}) {
        Document d = slab();
        const double before = meshVolume(d.partMesh(0));
        CHECK(run(d, "cutter_preset", {{"preset", std::string(id)}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"size", 0.4}}).ok);
        const double cutter = meshVolume(d.partMesh(1));
        CHECK(run(d, "make_boolean_mesh").ok);
        const double removed = before - meshVolume(d.partMesh(d.activePart));
        CHECK(removed > 0.0 && removed < cutter);
        Mesh check = d.partMesh(d.activePart);
        check.rebuildTopology();
        CHECK(checkMesh(check).total() == 0);
    }
}

TEST(cutter_preset_second_cutter_and_undo) {
    Document d = slab();
    CHECK(run(d, "cutter_preset", {{"preset", std::string("bore")}, {"x", -0.5}, {"y", 1.0}, {"z", 0.0}, {"size", 0.2}}).ok);
    CHECK(run(d, "cutter_preset", {{"preset", std::string("bore")}, {"x", 0.5}, {"y", 1.0}, {"z", 0.0}, {"size", 0.2}}).ok);
    CHECK(d.partCount() == 3);
    CHECK(d.parts[1].name != d.parts[2].name); // numbered apart
    CHECK(booleanPartIndices(d).size() == 3);
    CHECK(d.parts[0].boolean == PartBoolean::Add);
    CHECK(d.parts[2].boolean == PartBoolean::Subtract);
    CHECK(run(d, "undo").ok);
    CHECK(d.partCount() == 2);
    CHECK(run(d, "redo").ok);
    CHECK(d.partCount() == 3);
    // A scene that already has a Boolean keeps it: the base is not touched again.
    CHECK(run(d, "part_boolean", {{"index", 0.0}, {"mode", std::string("intersect")}}).ok);
    CHECK(run(d, "cutter_preset", {{"preset", std::string("groove")}, {"size", 0.1}}).ok);
    CHECK(d.parts[0].boolean == PartBoolean::Intersect);
    // keep_active: the Part cut stays the active one, to place the next cutter on it; undo takes the cutter away.
    d.selectPart(0);
    const int parts = d.partCount();
    CHECK(run(d, "cutter_preset", {{"preset", std::string("slot")}, {"size", 0.1}, {"keep_active", true}}).ok);
    CHECK(d.partCount() == parts + 1);
    CHECK(d.activePart == 0);
    CHECK(run(d, "undo").ok);
    CHECK(d.partCount() == parts);
    CHECK(d.activePart == 0);
}

TEST(cutter_symmetric_about_its_own_middle) {
    for (const CutterPreset& p : cutterPresets()) {
        Document d = slab();
        CHECK(run(d, "cutter_preset", {{"preset", std::string(p.id)}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"size", 0.3}}).ok);
        const Mesh& m = d.partMesh(1);
        // Mirror image across x = 0 and across z = 0: every vertex has its partner.
        for (const glm::vec3& v : m.positions) {
            for (const glm::vec3 mirror : {glm::vec3(-v.x, v.y, v.z), glm::vec3(v.x, v.y, -v.z)}) {
                bool found = false;
                for (const glm::vec3& w : m.positions) found = found || glm::length(w - mirror) < 1e-4f;
                CHECK(found);
            }
        }
    }
}

TEST(cutter_save_and_place_your_own) {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "sf_cutter_library";
    std::filesystem::remove_all(dir);
    const std::string file = (dir / "Cutters" / "my bore.obj").string();
    Document d = slab();
    CHECK(run(d, "cutter_preset", {{"preset", std::string("slot")}, {"x", 0.3}, {"y", 1.0}, {"z", 0.2}, {"size", 0.2}}).ok);
    // Saved from the active Part: the folder is made, the file is there, a second save needs overwrite.
    CHECK(run(d, "cutter_save", {{"path", file}}).ok);
    CHECK(std::filesystem::exists(file));
    CHECK(!run(d, "cutter_save", {{"path", file}}).ok);
    CHECK(run(d, "cutter_save", {{"path", file}, {"overwrite", true}}).ok);
    CHECK(!run(d, "cutter_save", {{"path", (dir / "x.stl").string()}}).ok);
    CHECK(run(d, "cutter_list", {{"folder", (dir / "Cutters").string()}}).message.find("my bore.obj") != std::string::npos);

    // Placed on another surface at half the size: the wider side is `size`, the middle on the point, up along the normal.
    Document e = slab();
    CHECK(run(e, "cutter_preset", {{"file", file}, {"x", 0.0}, {"y", 1.0}, {"z", 0.0}, {"size", 0.3}}).ok);
    CHECK(e.partCount() == 2);
    CHECK(e.parts[1].boolean == PartBoolean::Subtract);
    CHECK(e.parts[1].name == "my bore");
    const AABB box = e.partMesh(1).bounds();
    CHECK(std::abs(std::max(box.extent().x, box.extent().z) - 0.3f) < 1e-4f);
    CHECK(std::abs(box.center().x) < 1e-5f && std::abs(box.center().y - 1.0f) < 1e-5f && std::abs(box.center().z) < 1e-5f);
    CHECK(closedAndOutward(e.partMesh(1)));
    CHECK(run(e, "make_boolean_mesh").ok);
    CHECK(meshVolume(e.partMesh(e.activePart)) < meshVolume(e.partMesh(0)));
    CHECK(!run(e, "cutter_preset", {{"file", (dir / "none.obj").string()}}).ok);
    std::filesystem::remove_all(dir);
}
