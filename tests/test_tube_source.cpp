// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tube source (src/core/TubeSource.cpp): Bake and Tube from curve keep the curve (hidden, in the Curves folder), the tube follows
// edits of it until it is sculpted, Edit curve goes back to it, and undo, redo and a saved project carry it. Plus the Ring
// (src/core/TubeRing.cpp): the plane section of a model becomes a closed curve that lies on its skin.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Tube.h"
#include "core/TubeRing.h"
#include "core/TubeSource.h"

#include <cmath>
#include <filesystem>
#include <algorithm>

using namespace sf;
using glm::vec3;

namespace {

int addTube(Document& doc, CommandRegistry& reg, const char* points, const char* name, bool curve = false) {
    const CommandResult r = reg.execute(doc, "tube_new", {{"points", std::string(points)}, {"radius", 0.1}, {"curve", curve}, {"name", std::string(name)}});
    CHECK(r.ok);
    const int i = doc.findPart(name);
    CHECK(i >= 0);
    doc.selectPart(i);
    return i;
}

int keptCurveOf(const Document& doc, int tube) { return doc.partIndex(doc.partMesh(tube).tubeSource.curve); }

bool samePositions(const Mesh& a, const Mesh& b) { return a.positions.size() == b.positions.size() && a.positions == b.positions; }

float topY(const Mesh& m) {
    float top = -1e9f;
    for (const vec3& p : m.positions) top = std::max(top, p.y);
    return top;
}

} // namespace

TEST(tube_source_bake_keeps_the_curve_hidden_in_its_folder) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
    const size_t before = doc.partCount();
    CHECK(reg.execute(doc, "tube_bake").ok);
    CHECK(doc.partCount() == int(before) + 1);
    const int t = doc.findPart("T");
    CHECK(t >= 0 && doc.partMesh(t).tube.empty() && doc.partMesh(t).tubeSource.active() && doc.partMesh(t).tubeSource.baked);
    const int k = keptCurveOf(doc, t);
    CHECK(k >= 0 && doc.partMesh(k).tube.curve && doc.partMesh(k).tube.points.size() == 4);
    CHECK(!doc.parts[size_t(k)].visible);
    const int folder = doc.findPartFolder(kKeptCurvesFolder);
    CHECK(folder >= 0 && doc.parts[size_t(k)].folder == doc.partFolders[size_t(folder)].id);
    CHECK(tubeSourceTubeOf(doc, k) == t);
    // The tube is still the same mesh a plain Bake makes.
    Document plain;
    CommandRegistry reg2;
    addTube(plain, reg2, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
    CHECK(reg2.execute(plain, "tube_bake", {{"keep_curve", false}}).ok);
    CHECK(plain.partCount() == int(before) && !plain.partMesh(plain.findPart("T")).tubeSource.active());
    CHECK(samePositions(doc.partMesh(t), plain.partMesh(plain.findPart("T"))));
}

TEST(tube_source_the_baked_tube_follows_curve_edits_undo_and_redo) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
    CHECK(reg.execute(doc, "tube_bake").ok);
    const int t = doc.findPart("T"), k = keptCurveOf(doc, t);
    const float flat = topY(doc.partMesh(t));
    CHECK(flat < 1.3f);
    doc.selectPart(k);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("1,4,0")}}).ok);
    // The baked tube was swept again, and it is the exact sweep of the edited curve (the invariant: no stale or half-built mesh).
    CHECK(topY(doc.partMesh(doc.findPart("T"))) > 3.5f);
    TubeShape swept = doc.partMesh(keptCurveOf(doc, doc.findPart("T"))).tube;
    swept.curve = false;
    CHECK(samePositions(doc.partMesh(doc.findPart("T")), tubeMesh(swept)));
    CHECK(doc.partMesh(doc.findPart("T")).tubeSource.follow && doc.partMesh(doc.findPart("T")).tube.empty());
    // Undo the curve's edit: the tube goes back with it; redo brings it again.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(topY(doc.partMesh(doc.findPart("T"))) < 1.3f);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(topY(doc.partMesh(doc.findPart("T"))) > 3.5f);
    // A Shape setting on the curve changes the tube too (the resolution and the cross-section).
    const size_t tris = doc.partMesh(doc.findPart("T")).triangleCount();
    CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("square")}}).ok);
    CHECK(doc.partMesh(doc.findPart("T")).triangleCount() != tris);
    CHECK(reg.execute(doc, "tube_set", {{"edge", 0.04}}).ok);
    CHECK(doc.partMesh(doc.findPart("T")).triangleCount() > tris);
}

TEST(tube_source_bake_is_one_undo_step_and_undo_removes_the_curve) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0", "T");
    const int parts = doc.partCount();
    CHECK(reg.execute(doc, "tube_bake").ok);
    CHECK(doc.partCount() == parts + 1);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == parts);
    const int t = doc.findPart("T");
    CHECK(!doc.partMesh(t).tube.empty() && !doc.partMesh(t).tubeSource.active());
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(doc.partCount() == parts + 1 && doc.partMesh(doc.findPart("T")).tubeSource.active());
    CHECK(keptCurveOf(doc, doc.findPart("T")) >= 0);
}

TEST(tube_source_sculpting_ends_the_follow_and_edit_curve_sweeps_it_again) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
    CHECK(reg.execute(doc, "tube_bake").ok);
    int t = doc.findPart("T");
    doc.selectPart(t);
    CHECK(reg.execute(doc, "stroke", {{"points", std::string("0,0,0.1")}, {"radius", 0.15}, {"strength", 0.3}}).ok); // a sculpt
    CHECK(tubeSourceRefresh(doc) == 0 && !doc.partMesh(t).tubeSource.follow);
    // The curve changes: the sculpted tube is the user's now, it stays.
    const int k = keptCurveOf(doc, t);
    doc.selectPart(k);
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("1,4,0")}}).ok);
    t = doc.findPart("T");
    CHECK(topY(doc.partMesh(t)) < 1.3f);
    // Edit curve sweeps it again (the sculpt is replaced), shows the curve and selects it; Back to the tube undoes that view.
    CHECK(reg.execute(doc, "tube_edit_curve", {{"part", std::string("T")}}).ok);
    CHECK(topY(doc.partMesh(doc.findPart("T"))) > 3.5f && doc.partMesh(doc.findPart("T")).tubeSource.follow);
    CHECK(doc.parts[size_t(keptCurveOf(doc, doc.findPart("T")))].visible && doc.activePart == keptCurveOf(doc, doc.findPart("T")));
    CHECK(reg.execute(doc, "tube_edit_curve_done").ok);
    CHECK(!doc.parts[size_t(keptCurveOf(doc, doc.findPart("T")))].visible && doc.activePart == doc.findPart("T"));
    // Undo on the tube brings the sculpt back.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(topY(doc.partMesh(doc.findPart("T"))) < 1.3f && !doc.partMesh(doc.findPart("T")).tubeSource.follow);
    // Nothing to edit on a plain Part.
    CHECK(!reg.execute(doc, "tube_edit_curve", {{"part", std::string("T source")}}).ok);
}

TEST(tube_source_tube_from_curve_keeps_the_curve_and_a_later_bake_reuses_it) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "C", true);
    CHECK(reg.execute(doc, "tube_from_curve").ok);
    const int c = doc.findPart("C");
    CHECK(c >= 0 && !doc.partMesh(c).tube.empty() && !doc.partMesh(c).tube.curve && doc.partMesh(c).tubeSource.active() && !doc.partMesh(c).tubeSource.baked);
    const int parts = doc.partCount();
    const uint32_t kept = doc.partMesh(c).tubeSource.curve;
    CHECK(doc.partIndex(kept) >= 0 && !doc.parts[size_t(doc.partIndex(kept))].visible);
    // The kept curve is the curve as it was; editing it moves the live tube.
    doc.selectPart(doc.partIndex(kept));
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("1,4,0")}}).ok);
    CHECK(topY(doc.partMesh(doc.findPart("C"))) > 3.5f && !doc.partMesh(doc.findPart("C")).tube.empty());
    // The tube's own points are edited after that: it stops following, and Bake updates the kept curve instead of adding another.
    doc.selectPart(doc.findPart("C"));
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 2.0}, {"position", std::string("2,-2,0")}}).ok);
    CHECK(reg.execute(doc, "tube_bake").ok);
    CHECK(doc.partCount() == parts);
    const int k = doc.partIndex(kept);
    CHECK(k >= 0 && doc.partMesh(k).tube.points[2].position == vec3(2, -2, 0));
    CHECK(doc.partMesh(doc.findPart("C")).tubeSource.baked && doc.partMesh(doc.findPart("C")).tubeSource.curve == kept);
    // One undo undoes the bake and the kept curve's update together.
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partMesh(doc.partIndex(kept)).tube.points[2].position != vec3(2, -2, 0));
    CHECK(!doc.partMesh(doc.findPart("C")).tube.empty());
}

TEST(tube_source_even_edges_bake_stays_even_when_swept_again) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0", "T");
    CHECK(reg.execute(doc, "tube_bake", {{"uniform", true}}).ok);
    const int t = doc.findPart("T");
    CHECK(doc.partMesh(t).tubeSource.uniform && !doc.partMesh(t).hasQuads());
    doc.selectPart(keptCurveOf(doc, t));
    CHECK(reg.execute(doc, "tube_set_point", {{"index", 1.0}, {"position", std::string("1,2,0")}}).ok);
    CHECK(!doc.partMesh(doc.findPart("T")).hasQuads() && topY(doc.partMesh(doc.findPart("T"))) > 1.9f);
}

TEST(tube_source_project_roundtrip_and_follows_after_load) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
    CHECK(reg.execute(doc, "tube_bake", {{"uniform", true}}).ok);
    const std::string path = tempPath("sf_tube_source.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    const int t = back.findPart("T");
    CHECK(t >= 0 && back.partMesh(t).tubeSource.active() && back.partMesh(t).tubeSource.baked && back.partMesh(t).tubeSource.uniform);
    const int k = keptCurveOf(back, t);
    CHECK(k >= 0 && !back.parts[size_t(k)].visible && back.partMesh(k).tube.curve && back.parts[size_t(k)].folder != 0);
    CHECK(tubeSourceRefresh(back) == 0); // as saved: nothing to sweep
    back.selectPart(k);
    CHECK(reg.execute(back, "tube_set_point", {{"index", 1.0}, {"position", std::string("1,4,0")}}).ok);
    CHECK(topY(back.partMesh(back.findPart("T"))) > 3.5f);
    // A tube sculpted before the save stands alone after the load.
    Document sculpted;
    CommandRegistry reg3;
    addTube(sculpted, reg3, "0,0,0 1,1,0 2,0,0", "S");
    CHECK(reg3.execute(sculpted, "tube_bake").ok);
    sculpted.selectPart(sculpted.findPart("S"));
    sculpted.mesh.positions[0].y += 0.05f;
    CHECK(saveProject(path, sculpted, err));
    Document again;
    CHECK(loadProject(path, again, err));
    CHECK(again.partMesh(again.findPart("S")).tubeSource.active() && !again.partMesh(again.findPart("S")).tubeSource.follow);
    std::filesystem::remove(path);
    CHECK(!tubeSourceFromJson(Json::object()).active());
}

TEST(tube_source_a_deleted_curve_lets_the_tube_go) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0", "T");
    CHECK(reg.execute(doc, "tube_bake").ok);
    const int k = keptCurveOf(doc, doc.findPart("T"));
    doc.selectPart(k);
    CHECK(reg.execute(doc, "part_delete").ok);
    tubeSourceRefresh(doc);
    CHECK(!doc.partMesh(doc.findPart("T")).tubeSource.active());
    CHECK(!reg.execute(doc, "tube_edit_curve", {{"part", std::string("T")}}).ok);
}

// ---- Ring round the model -------------------------------------------------------------------------------------------------

TEST(tube_ring_section_of_a_sphere_is_a_closed_circle_on_its_skin) {
    Document doc;
    doc.mesh = makeIcosphere(4, 1.0f);
    doc.bvhDirty = true;
    // A plane through the middle, tilted: the section is a great circle of radius 1.
    const vec3 normal = glm::normalize(vec3(0.3f, 1.0f, 0.2f));
    const TubeSection s = tubeSectionLoop(doc, -1, vec3(0.0f), normal, nullptr, 0.0f);
    CHECK(s.error.empty() && s.loops == 1 && s.points.size() > 40);
    for (const vec3& p : s.points) CHECK(std::abs(glm::length(p) - 1.0f) < 0.02f && std::abs(glm::dot(p, normal)) < 1e-4f);
    // Wraps all the way round: the loop's points cover every direction in the plane (no gap bigger than a tenth of a turn).
    const vec3 u = glm::normalize(glm::cross(normal, vec3(1, 0, 0))), w = glm::cross(normal, u);
    std::vector<float> angles;
    for (const vec3& p : s.points) angles.push_back(std::atan2(glm::dot(p, w), glm::dot(p, u)));
    std::sort(angles.begin(), angles.end());
    float gap = angles.front() + 6.2831853f - angles.back();
    for (size_t i = 1; i < angles.size(); ++i) gap = std::max(gap, angles[i] - angles[i - 1]);
    CHECK(gap < 0.628f);
    // Outward: each point lies that far further out.
    const TubeSection out = tubeSectionLoop(doc, -1, vec3(0.0f), normal, nullptr, 0.1f);
    for (const vec3& p : out.points) CHECK(std::abs(glm::length(p) - 1.1f) < 0.03f);
    // Off to the side: the plane still cuts, with a smaller circle; past the model: nothing.
    const TubeSection small = tubeSectionLoop(doc, -1, vec3(0, 0.6f, 0), vec3(0, 1, 0), nullptr, 0.0f);
    for (const vec3& p : small.points) CHECK(std::abs(p.y - 0.6f) < 1e-4f && std::abs(std::hypot(p.x, p.z) - 0.8f) < 0.03f);
    CHECK(tubeSectionLoop(doc, -1, vec3(0, 3, 0), vec3(0, 1, 0)).points.empty());
}

TEST(tube_ring_picks_the_loop_nearest_the_seed_and_refuses_an_open_section) {
    Document doc;
    // Two spheres side by side in one Part: the plane through both makes two loops.
    Mesh a = makeIcosphere(3, 1.0f), b = makeIcosphere(3, 0.5f);
    for (vec3& p : b.positions) p.x += 4.0f;
    const uint32_t base = uint32_t(a.positions.size());
    for (const vec3& p : b.positions) a.positions.push_back(p);
    for (const glm::uvec3& t : b.triangles) a.triangles.push_back(t + glm::uvec3(base));
    a.normals.clear();
    doc.mesh = std::move(a);
    doc.bvhDirty = true;
    const vec3 seedSmall(4.0f, 0.5f, 0.0f);
    const TubeSection nearSmall = tubeSectionLoop(doc, -1, vec3(0.0f), vec3(0, 0, 1), &seedSmall, 0.0f);
    CHECK(nearSmall.loops == 2 && !nearSmall.points.empty() && nearSmall.points[0].x > 3.0f);
    const TubeSection longest = tubeSectionLoop(doc, -1, vec3(0.0f), vec3(0, 0, 1), nullptr, 0.0f);
    CHECK(longest.points[0].x < 2.0f);
    // A plane (a flat sheet) section is open: no ring.
    Document sheet;
    sheet.mesh = makePlane(4, 2.0f);
    sheet.bvhDirty = true;
    const TubeSection open = tubeSectionLoop(sheet, -1, vec3(0.2f, 0.0f, 0.0f), vec3(1, 0, 0));
    CHECK(open.points.empty() && !open.error.empty());
}

TEST(tube_ring_line_to_plane_holds_the_view_direction) {
    vec3 point, normal;
    const vec3 view(0, 0, -1);
    CHECK(tubeRingPlane(vec3(-1, 0.2f, 0), vec3(1, 0.2f, 0), view, point, normal));
    CHECK(std::abs(glm::dot(normal, view)) < 1e-5f && std::abs(glm::dot(normal, vec3(2, 0, 0))) < 1e-5f && std::abs(std::abs(normal.y) - 1.0f) < 1e-5f);
    CHECK(std::abs(point.y - 0.2f) < 1e-6f);
    CHECK(!tubeRingPlane(vec3(0, 0, 0), vec3(0, 0, 3), view, point, normal)); // along the view
    CHECK(!tubeRingPlane(vec3(1, 1, 1), vec3(1, 1, 1), view, point, normal)); // no line
}

TEST(tube_ring_command_makes_a_closed_tube_round_the_model_and_one_undo_removes_it) {
    Document doc;
    CommandRegistry reg;
    doc.mesh = makeIcosphere(4, 1.0f);
    doc.bvhDirty = true;
    doc.activePart = 0;
    const int parts = doc.partCount();
    const CommandResult r = reg.execute(doc, "tube_ring", {{"plane_point", std::string("0,0.3,0")}, {"plane_normal", std::string("0,1,0")}, {"radius", 0.05}});
    CHECK(r.ok);
    CHECK(doc.partCount() == parts + 1);
    const int ring = doc.findPart("Ring");
    CHECK(ring >= 0);
    const Mesh& m = doc.partMesh(ring);
    CHECK(!m.tube.empty() && !m.tube.curve && m.tube.points.size() > 8);
    // The curve closes (its last point is its first) and lies on the skin, a little out.
    CHECK(glm::distance(m.tube.points.front().position, m.tube.points.back().position) < 1e-5f);
    const float skin = std::sqrt(1.0f - 0.09f);
    for (const TubePoint& p : m.tube.points) CHECK(std::abs(p.position.y - 0.3f) < 5e-3f && std::hypot(p.position.x, p.position.z) > skin - 0.01f && std::hypot(p.position.x, p.position.z) < skin + 0.05f);
    // As a Curve Part, the same ring is a guide line.
    CHECK(reg.execute(doc, "tube_ring", {{"plane_point", std::string("0,-0.3,0")}, {"plane_normal", std::string("0,1,0")}, {"curve", true}}).ok);
    int curves = 0;
    for (int i = 0; i < doc.partCount(); ++i) curves += doc.parts[size_t(i)].name.rfind("Ring", 0) == 0 && doc.partMesh(i).tube.curve;
    CHECK(curves == 1);
    CHECK(!reg.execute(doc, "tube_ring", {{"plane_point", std::string("0,5,0")}, {"plane_normal", std::string("0,1,0")}}).ok);
    CHECK(!reg.execute(doc, "tube_ring", {{"plane_point", std::string("0,0,0")}}).ok);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == parts + 1);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.partCount() == parts);
}

TEST(tube_ring_symmetry_mirrors_a_loop_on_one_side_only) {
    // A ball in the middle, then the same ball moved to one side. Ring it with symmetry X asked for, both times.
    for (const float offset : {0.0f, 3.0f}) {
        size_t tris[2] = {0, 0};
        for (const bool mirror : {false, true}) {
            Document doc;
            doc.mesh = makeIcosphere(3, 1.0f);
            for (vec3& p : doc.mesh.positions) p.x += offset;
            doc.bvh.build(doc.mesh);
            const TubeSection s = tubeSectionLoop(doc, 0, vec3(offset, 0, 0), vec3(0, 1, 0));
            TubeShape shape;
            shape.mirrorX = mirror;
            int edited = -1;
            CHECK(tubeRing(doc, s, shape, 0.05f, 1.25f, "Ring", &edited, false).ok && edited >= 0);
            if (edited >= 0) tris[mirror] = doc.partMesh(edited).triangleCount();
        }
        CHECK(tris[0] > 0);
        CHECK(tris[1] == (offset == 0.0f ? tris[0] : 2 * tris[0]));
    }
}

namespace {

bool nearPositions(const Mesh& a, const Mesh& b, float slack) {
    if (a.positions.size() != b.positions.size()) return false;
    for (size_t i = 0; i < a.positions.size(); ++i)
        if (glm::distance(a.positions[i], b.positions[i]) > slack) return false;
    return true;
}

} // namespace

// Invariant: a baked tube moved, turned or scaled as a whole stays exactly where it was put when its curve is edited.
TEST(tube_source_invariant_edit_curve_leaves_a_moved_tube_where_it_is) {
    struct Move {
        const char* key;
        const char* value;
    };
    for (const char* profile : {"round", "square", "rope", "braid"})
        for (const Move move : {Move{"translate", "0.5,2,-1"}, Move{"rotate", "20,35,90"}, Move{"scale", "2,2,2"}}) {
            Document doc;
            CommandRegistry reg;
            addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
            CHECK(reg.execute(doc, "tube_set", {{"profile", std::string(profile)}}).ok);
            CHECK(reg.execute(doc, "tube_bake").ok);
            doc.selectPart(doc.findPart("T"));
            const Mesh drawn = doc.mesh;
            const vec3 first = doc.partMesh(keptCurveOf(doc, doc.findPart("T"))).tube.points[0].position;
            CHECK(reg.execute(doc, "transform", {{move.key, std::string(move.value)}, {"masked", false}}).ok);
            const Mesh moved = doc.mesh;
            CHECK(!nearPositions(moved, drawn, 0.05f));
            CHECK(reg.execute(doc, "tube_edit_curve", {{"part", std::string("T")}}).ok);
            CHECK(nearPositions(doc.partMesh(doc.findPart("T")), moved, 2e-3f));
            CHECK(glm::distance(doc.mesh.tube.points[0].position, first) > 0.05f); // the curve went along
            // The curve alone sweeps the shape where it is now: a rope's strands turn with it. (Each strand's round outline
            // may start at another corner, so every vertex has one close by rather than in the same place.)
            TubeShape carried = doc.mesh.tube;
            carried.curve = false;
            const Mesh again = tubeMesh(carried);
            float worst = 0.0f;
            for (const vec3& p : moved.positions) {
                float best = 1e9f;
                for (const vec3& q : again.positions) best = std::min(best, glm::distance(p, q));
                worst = std::max(worst, best);
            }
            CHECK(again.positions.size() == moved.positions.size() && worst < 0.25f * carried.points[0].radius); // (strands left unturned are 0.4 of it away)
            // The curve edits the tube where it is now: its far end stays put when the first point is dragged.
            CHECK(reg.execute(doc, "tube_set_point", {{"index", 0.0}, {"radius", doc.mesh.tube.points[0].radius * 1.5f}}).ok);
            const Mesh& after = doc.partMesh(doc.findPart("T"));
            CHECK(after.tubeSource.follow);
            TubeShape swept = doc.partMesh(keptCurveOf(doc, doc.findPart("T"))).tube;
            swept.curve = false;
            CHECK(samePositions(after, tubeMesh(swept)));
        }
}

TEST(tube_source_a_moved_tube_keeps_following_and_undo_brings_the_curve_back) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0", "T");
    CHECK(reg.execute(doc, "tube_bake").ok);
    doc.selectPart(doc.findPart("T"));
    const auto first = [&] { return doc.partMesh(keptCurveOf(doc, doc.findPart("T"))).tube.points[0].position; };
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("0,3,0")}, {"masked", false}}).ok);
    CHECK(glm::distance(first(), vec3(0, 3, 0)) < 1e-5f && doc.partMesh(doc.findPart("T")).tubeSource.follow);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(glm::distance(first(), vec3(0, 0, 0)) < 1e-5f && doc.partMesh(doc.findPart("T")).tubeSource.follow);
    CHECK(reg.execute(doc, "redo").ok);
    CHECK(glm::distance(first(), vec3(0, 3, 0)) < 1e-5f);
    // Saved and loaded, then turned: the curve still knows where the tube was.
    const std::string path = tempPath("sf_tube_source_moved.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    std::filesystem::remove(path);
    CHECK(tubeSourceRefresh(back) == 0);
    back.selectPart(back.findPart("T"));
    CHECK(reg.execute(back, "transform", {{"translate", std::string("0,-3,0")}, {"masked", false}}).ok);
    CHECK(glm::distance(back.partMesh(keptCurveOf(back, back.findPart("T"))).tube.points[0].position, vec3(0)) < 1e-4f);
}

TEST(tube_source_a_moved_copy_leaves_the_first_tubes_curve_alone) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0", "T");
    CHECK(reg.execute(doc, "tube_bake").ok);
    doc.selectPart(doc.findPart("T"));
    CHECK(reg.execute(doc, "part_duplicate").ok);
    const int copy = doc.activePart;
    const std::string copyName = doc.parts[size_t(copy)].name;
    CHECK(copy != doc.findPart("T"));
    CHECK(reg.execute(doc, "transform", {{"translate", std::string("0,3,0")}, {"masked", false}}).ok);
    CHECK(glm::distance(doc.partMesh(keptCurveOf(doc, doc.findPart("T"))).tube.points[0].position, vec3(0)) < 1e-5f);
    CHECK(reg.execute(doc, "tube_edit_curve", {{"part", copyName}}).ok);
    CHECK(glm::distance(doc.mesh.tube.points[0].position, vec3(0, 3, 0)) < 1e-4f);
    CHECK(doc.partMesh(doc.findPart(copyName)).tubeSource.curve != doc.partMesh(doc.findPart("T")).tubeSource.curve);
}

// Invariant: moving a copy is not sculpting it, whatever its profile; a brush stroke on it is.
TEST(tube_source_invariant_edit_curve_on_a_turned_copy_warns_only_about_sculpting) {
    for (const char* profile : {"round", "rope", "braid"})
        for (const bool sculpt : {false, true}) {
            Document doc;
            CommandRegistry reg;
            addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
            CHECK(reg.execute(doc, "tube_set", {{"profile", std::string(profile)}}).ok);
            CHECK(reg.execute(doc, "tube_bake").ok);
            doc.selectPart(doc.findPart("T"));
            CHECK(reg.execute(doc, "part_duplicate").ok);
            const std::string copy = doc.parts[size_t(doc.activePart)].name;
            CHECK(reg.execute(doc, "transform", {{"rotate", std::string("20,35,90")}, {"masked", false}}).ok);
            if (sculpt) doc.mesh.positions[0] += vec3(0.2f, 0.0f, 0.0f);
            const CommandResult r = reg.execute(doc, "tube_edit_curve", {{"part", copy}});
            CHECK(r.ok);
            CHECK((r.message.find("sculpting") != std::string::npos) == sculpt);
        }
}

// Invariant: turned first, then copied and the copy moved: still only moved, so no warning (a rope's carried curve
// can sweep its strands from another corner than the turned mesh has them).
TEST(tube_source_invariant_edit_curve_on_a_copy_of_a_turned_tube_warns_only_about_sculpting) {
    for (const char* profile : {"round", "rope", "braid"})
        for (const bool sculpt : {false, true}) {
            Document doc;
            CommandRegistry reg;
            addTube(doc, reg, "-0.5,2,0 0,2.4,0.1 0.5,2,0 0.9,2.3,0.3", "T");
            CHECK(reg.execute(doc, "tube_set", {{"profile", std::string(profile)}}).ok);
            CHECK(reg.execute(doc, "tube_bake").ok);
            doc.selectPart(doc.findPart("T"));
            CHECK(reg.execute(doc, "transform", {{"rotate", std::string("0,0,30")}, {"masked", false}}).ok);
            CHECK(reg.execute(doc, "part_duplicate").ok);
            const std::string copy = doc.parts[size_t(doc.activePart)].name;
            CHECK(reg.execute(doc, "transform", {{"translate", std::string("0,1,0")}, {"masked", false}}).ok);
            if (sculpt) doc.mesh.positions[0] += vec3(0.2f, 0.0f, 0.0f);
            const CommandResult r = reg.execute(doc, "tube_edit_curve", {{"part", copy}});
            CHECK(r.ok);
            CHECK((r.message.find("sculpting") != std::string::npos) == sculpt);
        }
}

// Invariant: turned and scaled together, a rope's or braid's carried curve still sweeps the strands where they are, and
// editing it warns about nothing.
TEST(tube_source_invariant_edit_curve_on_a_turned_and_scaled_rope_keeps_its_strands) {
    for (const char* profile : {"rope", "braid"}) {
        Document doc;
        CommandRegistry reg;
        addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
        CHECK(reg.execute(doc, "tube_set", {{"profile", std::string(profile)}}).ok);
        CHECK(reg.execute(doc, "tube_bake").ok);
        doc.selectPart(doc.findPart("T"));
        CHECK(reg.execute(doc, "transform", {{"rotate", std::string("20,35,90")}, {"scale", std::string("2,2,2")}, {"masked", false}}).ok);
        const Mesh moved = doc.mesh;
        const CommandResult r = reg.execute(doc, "tube_edit_curve", {{"part", std::string("T")}});
        CHECK(r.ok && r.message.find("sculpting") == std::string::npos);
        CHECK(nearPositions(doc.partMesh(doc.findPart("T")), moved, 2e-3f));
        TubeShape carried = doc.mesh.tube;
        carried.curve = false;
        const Mesh again = tubeMesh(carried);
        float worst = 0.0f;
        for (const vec3& p : moved.positions) {
            float best = 1e9f;
            for (const vec3& q : again.positions) best = std::min(best, glm::distance(p, q));
            worst = std::max(worst, best);
        }
        CHECK(again.positions.size() == moved.positions.size() && worst < 0.25f * carried.points[0].radius);
    }
}

// Invariant: every Shape setting of the kept curve reaches the tube, the end values and Subdivide too.
TEST(tube_source_invariant_the_tube_follows_end_values_and_subdivide) {
    const std::vector<Args> edits = {{{"along", std::string("ends")}, {"twist_end", 180.0}}, {{"subdiv", 1.0}}};
    for (const Args& edit : edits) {
        Document doc;
        CommandRegistry reg;
        addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
        CHECK(reg.execute(doc, "tube_set", {{"profile", std::string("square")}}).ok);
        CHECK(reg.execute(doc, "tube_bake").ok);
        const std::vector<vec3> was = doc.mesh.positions;
        CHECK(reg.execute(doc, "tube_edit_curve", {{"part", std::string("T")}}).ok);
        CHECK(reg.execute(doc, "tube_set", edit).ok);
        CHECK(doc.partMesh(doc.findPart("T")).positions != was);
    }
}

// Invariant: dragged handles are part of the kept curve: the tube follows them, and they turn and scale with it.
TEST(tube_source_invariant_the_tube_follows_dragged_handles_also_when_turned) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0 3,1,0", "T");
    CHECK(reg.execute(doc, "tube_bake").ok);
    const std::vector<vec3> was = doc.mesh.positions;
    CHECK(reg.execute(doc, "tube_edit_curve", {{"part", std::string("T")}}).ok);
    CHECK(reg.execute(doc, "tube_handle", {{"index", 1.0}, {"side", std::string("out")}, {"position", std::string("1.8,1.9,0.4")}}).ok);
    CHECK(doc.partMesh(doc.findPart("T")).positions != was);
    CHECK(reg.execute(doc, "tube_edit_curve_done").ok);
    CHECK(reg.execute(doc, "transform", {{"rotate", std::string("20,35,90")}, {"scale", std::string("2,2,2")}, {"masked", false}}).ok);
    const Mesh moved = doc.mesh;
    const CommandResult r = reg.execute(doc, "tube_edit_curve", {{"part", std::string("T")}});
    CHECK(r.ok && r.message.find("sculpting") == std::string::npos);
    TubeShape carried = doc.mesh.tube;
    CHECK(carried.points[1].handles);
    carried.curve = false;
    const Mesh again = tubeMesh(carried);
    float worst = 0.0f;
    for (const vec3& p : moved.positions) {
        float best = 1e9f;
        for (const vec3& q : again.positions) best = std::min(best, glm::distance(p, q));
        worst = std::max(worst, best);
    }
    CHECK(worst < 0.5f * carried.points[0].radius);
}

// Invariant: the every-frame refresh reads a tube's mesh only after its Part's history moved or before sweeping over it
// (a 1M-triangle tube must not be hashed each frame), and a hand edit is still never swept over.
TEST(tube_source_invariant_an_idle_refresh_does_not_read_the_mesh) {
    Document doc;
    CommandRegistry reg;
    addTube(doc, reg, "0,0,0 1,1,0 2,0,0", "T");
    CHECK(reg.execute(doc, "tube_bake").ok);
    CHECK_EQ(tubeSourceRefresh(doc), 0);
    doc.mesh.positions[0] += vec3(0.0f, 0.2f, 0.0f); // (no history step: an idle frame does not look)
    const std::vector<vec3> edited = doc.mesh.positions;
    CHECK_EQ(tubeSourceRefresh(doc), 0);
    CHECK(doc.mesh.tubeSource.follow);
    const int curve = doc.partIndex(doc.mesh.tubeSource.curve);
    doc.partMesh(curve).tube.points[1].position.y += 0.5f; // (the curve changed: looked at before any sweep)
    CHECK_EQ(tubeSourceRefresh(doc), 0);
    CHECK(!doc.mesh.tubeSource.follow);
    CHECK(doc.mesh.positions == edited);
}

// Invariant: a sculpt, a paint stroke, a mask and a face-group change each end the following.
TEST(tube_source_invariant_every_hand_edit_ends_the_follow) {
    struct Edit {
        const char* name;
        Args args;
    };
    const Edit edits[] = {
        {"stroke", {{"points", std::string("0,0,0.1")}, {"radius", 0.15}}},
        {"stroke", {{"points", std::string("0,0,0.1")}, {"radius", 0.15}, {"brush", std::string("Paint")}}},
        {"mask_all", {}},
        {"facegroup_by_connectivity", {}},
    };
    for (const Edit& e : edits) {
        Document doc;
        CommandRegistry reg;
        doc.paintColor = vec3(1.0f, 0.0f, 0.0f);
        addTube(doc, reg, "0,0,0 1,1,0 2,0,0", "T");
        CHECK(reg.execute(doc, "tube_bake").ok);
        doc.selectPart(doc.findPart("T"));
        CHECK(doc.mesh.tubeSource.follow);
        CHECK(reg.execute(doc, e.name, e.args).ok);
        CHECK(!doc.partMesh(doc.findPart("T")).tubeSource.follow);
    }
}

// Invariant: a limb anywhere along the drawn line is found, and a line that crosses nothing makes nothing.
TEST(tube_ring_invariant_the_whole_line_is_tested) {
    const float length = 600.0f;
    for (float at = 0.02f; at < 0.97f; at += 0.013f) { // a limb 8 pixels wide anywhere on the line
        int part = -1;
        vec3 hit(0.0f);
        const bool found = tubeRingCross(
            length, 4.0f,
            [&](float f, int& p, vec3& h) {
                if (std::abs(f - at) * length > 4.0f) return false;
                p = 2, h = vec3(f, 0, 0);
                return true;
            },
            part, hit);
        CHECK(found && part == 2 && std::abs(hit.x - at) * length <= 4.0f);
    }
    int part = -1;
    vec3 hit(0.0f);
    CHECK(!tubeRingCross(length, 4.0f, [](float, int&, vec3&) { return false; }, part, hit));
    // Two crossings: the one in the middle of the line.
    CHECK(tubeRingCross(
        length, 4.0f,
        [](float f, int& p, vec3& h) {
            p = f < 0.1f ? 0 : 1;
            h = vec3(f, 0, 0);
            return f < 0.1f || (f > 0.4f && f < 0.55f);
        },
        part, hit));
    CHECK(part == 1 && hit.x > 0.4f && hit.x < 0.55f);
}
