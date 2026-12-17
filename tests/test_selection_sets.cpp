// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Selection Sets (core/SelectionSets.h): store / restore / rename / delete with undo, compact storage and the
// binary form, combining, the quick set from visible faces, carrying sets across subdivision levels, the Morph
// brush and Morph to Set, projects (round trip, older projects, damaged sets), .sfsets files and USD.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Json.h"
#include "core/Multires.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/SelectionSets.h"
#include "io/UsdIO.h"
#include "io/Zip.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

CommandResult run(Document& d, const std::string& name, const Args& a = {}) {
    CommandResult r = registry().execute(d, name, a);
    if (!r.ok) std::printf("  (%s: %s)\n", name.c_str(), r.message.c_str());
    return r;
}

size_t setCount(const Mesh& m) { return m.selectionSets ? m.selectionSets->sets.size() : 0; }
const SelectionSet* setNamed(const Mesh& m, const std::string& name) {
    const int i = m.selectionSets ? m.selectionSets->find(name) : -1;
    return i < 0 ? nullptr : m.selectionSets->sets[size_t(i)].get();
}

// Mask the vertices above y = cut (soft values when `soft`), hide the triangles left of x = 0, groups by z.
void paintState(Mesh& m, float cut = 0.0f, bool soft = false) {
    m.ensureMask();
    for (size_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > cut ? (soft ? 0.5f : 1.0f) : 0.0f;
    m.ensureHidden();
    m.ensureFaceGroups();
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        const glm::vec3 c = (m.positions[m.triangles[t].x] + m.positions[m.triangles[t].y] + m.positions[m.triangles[t].z]) / 3.0f;
        m.hidden[t] = c.x < 0.0f;
        m.facegroups[t] = c.z > 0.0f ? 7u : 3u;
    }
    m.ensureColors();
    for (size_t v = 0; v < m.vertexCount(); ++v)
        if (m.positions[v].z > 0.5f) m.colors[v] = glm::vec3(0.8f, 0.1f, 0.2f);
}

size_t countHidden(const Mesh& m) {
    size_t n = 0;
    for (size_t t = 0; t < m.triangleCount(); ++t) n += m.triangleHidden(uint32_t(t));
    return n;
}

float maxDistance(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
    if (a.size() != b.size()) return 1e30f;
    float d = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) d = std::max(d, glm::length(a[i] - b[i]));
    return d;
}

} // namespace

TEST(selection_sets_store_restore_undo) {
    Document d = makeDoc(makeIcosphere(4));
    paintState(d.mesh);
    const Mesh before = d.mesh;
    CHECK(run(d, "selection_set_store", {{"name", "Head"}, {"channels", "mask,facegroups,paint,visibility"}}).ok);
    CHECK(setCount(d.mesh) == 1);
    const SelectionSet* s = setNamed(d.mesh, "Head");
    CHECK(s && s->has(kSetMask) && s->has(kSetPaint) && s->has(kSetVisibility) && s->has(kSetFaceGroups) && !s->has(kSetMorph));
    // Compact: a binary mask on half a sphere is a few runs and no values; groups are run-length coded.
    CHECK(s && s->maskValues.empty() && s->maskRuns.size() < s->vertexCount / 4);
    CHECK(s && s->groupRuns.size() < s->triangleCount / 2);
    CHECK(s && s->bytes() * 2 < d.mesh.vertexCount() * 16 + d.mesh.triangleCount() * 5); // under half the plain arrays

    // Change everything, then restore: back exactly; one undo step brings the changes back.
    d.mesh.clearMask();
    d.mesh.clearHidden();
    d.mesh.clearFaceGroups();
    d.mesh.clearColors();
    CHECK(run(d, "selection_set_restore", {{"name", "Head"}}).ok);
    CHECK(d.mesh.mask == before.mask);
    CHECK(d.mesh.hidden == before.hidden);
    CHECK(d.mesh.facegroups == before.facegroups);
    CHECK(d.mesh.colors == before.colors);
    CHECK(run(d, "undo").ok);
    CHECK(!d.mesh.hasMask() || std::all_of(d.mesh.mask.begin(), d.mesh.mask.end(), [](float v) { return v == 0.0f; }));
    CHECK(countHidden(d.mesh) == 0);
    CHECK(run(d, "redo").ok);
    CHECK(d.mesh.mask == before.mask);

    // Only some channels.
    d.mesh.clearHidden();
    d.mesh.clearMask();
    CHECK(run(d, "selection_set_restore", {{"name", "Head"}, {"channels", "visibility"}}).ok);
    CHECK(d.mesh.hidden == before.hidden);
    CHECK(!d.mesh.hasMask() || std::all_of(d.mesh.mask.begin(), d.mesh.mask.end(), [](float v) { return v == 0.0f; }));

    // Storing is undoable too, and so are rename and delete.
    CHECK(run(d, "undo").ok); // the restore
    CHECK(run(d, "undo").ok); // ... and the earlier restore
    CHECK(run(d, "undo").ok); // the store
    CHECK(setCount(d.mesh) == 0);
    CHECK(run(d, "redo").ok);
    CHECK(setCount(d.mesh) == 1);
    CHECK(run(d, "selection_set_rename", {{"name", "Head"}, {"to", "Face"}}).ok);
    CHECK(setNamed(d.mesh, "Face") && !setNamed(d.mesh, "Head"));
    CHECK(run(d, "undo").ok);
    CHECK(setNamed(d.mesh, "Head"));
    CHECK(run(d, "selection_set_delete", {{"name", "Head"}}).ok);
    CHECK(setCount(d.mesh) == 0);
    CHECK(run(d, "undo").ok);
    CHECK(setCount(d.mesh) == 1);
    CHECK(!registry().execute(d, "selection_set_restore", {{"name", "Nope"}}).ok);
    CHECK(!registry().execute(d, "selection_set_store", {{"name", ""}}).ok);
    CHECK(!registry().execute(d, "selection_set_store", {{"name", "X"}, {"channels", "nonsense"}}).ok);
}

TEST(selection_sets_unlimited_and_list) {
    Document d = makeDoc(makeIcosphere(2));
    for (int i = 0; i < 300; ++i) {
        d.mesh.ensureMask();
        std::fill(d.mesh.mask.begin(), d.mesh.mask.end(), 0.0f);
        d.mesh.mask[size_t(i) % d.mesh.vertexCount()] = 1.0f;
        CHECK(run(d, "selection_set_store", {{"name", "S" + std::to_string(i)}, {"channels", "mask"}}).ok);
    }
    CHECK(setCount(d.mesh) == 300);
    CHECK(d.mesh.selectionSets->bytes() < 300 * 1024); // a one-vertex mask is a single run
    // Same name replaces.
    CHECK(run(d, "selection_set_store", {{"name", "S0"}, {"channels", "visibility"}}).ok);
    CHECK(setCount(d.mesh) == 300 && setNamed(d.mesh, "S0")->channels == kSetVisibility);
    const CommandResult list = run(d, "selection_set_list", {{"json", true}});
    Json j;
    std::string err;
    CHECK(list.ok && Json::parse(list.message, j, err) && j["sets"].size() == 300);
    CHECK(j["sets"][0]["name"].asString() == "S0" && j["sets"][0]["fits"].asBool());
}

TEST(selection_sets_pack_roundtrip_and_damage) {
    Mesh m = makePlane(12);
    paintState(m, -0.5f, true);
    const SelectionSet s = captureSelectionSet(m, "All", kSetAllChannels);
    CHECK(s.has(kSetUvs) == m.hasUvs());
    CHECK(!s.maskValues.empty()); // soft values are kept
    const std::vector<uint8_t> packed = packSelectionSet(s);
    SelectionSet back;
    std::string err;
    CHECK(unpackSelectionSet(packed.data(), packed.size(), back, err));
    SelectionSetData a, b;
    decodeSelectionSet(s, kSetAllChannels, a);
    decodeSelectionSet(back, kSetAllChannels, b);
    CHECK(back.name == "All" && back.channels == s.channels);
    CHECK(a.mask == b.mask && a.facegroups == b.facegroups && a.colors == b.colors && a.hidden == b.hidden);
    CHECK(a.uvs == b.uvs && a.positions == b.positions);
    CHECK(a.mask == m.mask && a.hidden == m.hidden && a.positions == m.positions);
    // Every truncation is refused, never read past the end.
    for (size_t n = 0; n + 1 < packed.size(); n += std::max<size_t>(1, packed.size() / 97)) {
        SelectionSet t;
        CHECK(!unpackSelectionSet(packed.data(), n, t, err));
    }
    // A run past the end is refused; a newer set format names itself.
    std::vector<uint8_t> bad = packed;
    bad[4] = 9; // version 9
    CHECK(!unpackSelectionSet(bad.data(), bad.size(), back, err) && err.find("newer") != std::string::npos);
    SelectionSet huge = s;
    huge.hiddenRuns.push_back({uint32_t(m.triangleCount()), 5});
    const std::vector<uint8_t> hp = packSelectionSet(huge);
    CHECK(!unpackSelectionSet(hp.data(), hp.size(), back, err));
}

TEST(selection_sets_combine_and_visible) {
    Document d = makeDoc(makeIcosphere(3));
    Mesh& m = d.mesh;
    auto maskWhere = [&](auto pred) {
        m.ensureMask();
        for (size_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = pred(m.positions[v]) ? 1.0f : 0.0f;
    };
    maskWhere([](const glm::vec3& p) { return p.x > 0.0f; });
    CHECK(run(d, "selection_set_store", {{"name", "Right"}, {"channels", "mask"}}).ok);
    maskWhere([](const glm::vec3& p) { return p.y > 0.0f; });
    CHECK(run(d, "selection_set_store", {{"name", "Top"}, {"channels", "mask"}}).ok);
    auto count = [&](auto pred) {
        size_t n = 0;
        for (size_t v = 0; v < m.vertexCount(); ++v) n += pred(m.positions[v]);
        return n;
    };
    auto masked = [&] {
        size_t n = 0;
        for (float v : m.mask) n += v > 0.5f;
        return n;
    };
    CHECK(run(d, "selection_set_combine", {{"a", "Right"}, {"b", "Top"}, {"op", "intersect"}}).ok);
    CHECK(setNamed(d.mesh, "Right & Top"));
    CHECK(run(d, "selection_set_restore", {{"name", "Right & Top"}}).ok);
    CHECK(masked() == count([](const glm::vec3& p) { return p.x > 0.0f && p.y > 0.0f; }));
    CHECK(run(d, "selection_set_combine", {{"a", "Right"}, {"b", "Top"}, {"op", "subtract"}, {"into", "RightLow"}}).ok);
    CHECK(run(d, "selection_set_restore", {{"name", "RightLow"}}).ok);
    CHECK(masked() == count([](const glm::vec3& p) { return p.x > 0.0f && !(p.y > 0.0f); }));
    // Restore modes combine with the current mask.
    CHECK(run(d, "selection_set_restore", {{"name", "Top"}, {"mode", "union"}}).ok);
    CHECK(masked() == count([](const glm::vec3& p) { return p.x > 0.0f || p.y > 0.0f; }));
    CHECK(!registry().execute(d, "selection_set_combine", {{"a", "Right"}, {"b", "Top"}, {"op", "replace"}}).ok);

    // Quick set from the visible faces; visibility unions and subtracts by the shown faces.
    m.ensureHidden();
    for (size_t t = 0; t < m.triangleCount(); ++t) m.hidden[t] = m.positions[m.triangles[t].x].z < 0.0f;
    const std::vector<uint8_t> front = m.hidden;
    CHECK(run(d, "selection_set_from_visible").ok);
    CHECK(setNamed(d.mesh, "Visible") && setNamed(d.mesh, "Visible")->channels == kSetVisibility);
    CHECK(run(d, "show_all").ok);
    CHECK(run(d, "selection_set_restore", {{"name", "Visible"}}).ok);
    CHECK(m.hidden == front);
    CHECK(run(d, "selection_set_restore", {{"name", "Visible"}, {"mode", "subtract"}}).ok); // shown and not shown
    CHECK(countHidden(m) == m.triangleCount());
    CHECK(run(d, "selection_set_from_visible").ok);
    CHECK(setNamed(d.mesh, "Visible 2"));
}

TEST(selection_sets_across_levels) {
    Document d = makeDoc(makeCube(3));
    CHECK(run(d, "subdiv_divide").ok);
    CHECK(run(d, "subdiv_divide").ok); // levels 1..3, at the top
    Mesh& m = d.mesh;
    // A mask stored at the top restores at the base as the stack itself carries it down.
    m.ensureMask();
    for (size_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > 0.2f ? 1.0f : 0.0f;
    m.markAllDirty();
    CHECK(run(d, "selection_set_store", {{"name", "Top mask"}, {"channels", "mask,facegroups,visibility"}}).ok);
    CHECK(run(d, "subdiv_level", {{"level", 1.0}}).ok);
    const std::vector<float> reference = d.mesh.mask; // what the levels made of it
    CHECK(!reference.empty());
    d.mesh.clearMask();
    CHECK(run(d, "selection_set_restore", {{"name", "Top mask"}}).ok);
    CHECK(d.mesh.mask == reference);
    const CommandResult msg = run(d, "selection_set_restore", {{"name", "Top mask"}, {"channels", "mask"}});
    CHECK(msg.ok && msg.message.find("already matches") != std::string::npos);

    // A mask stored at the base restores at the top as the stack spreads it up.
    std::fill(d.mesh.mask.begin(), d.mesh.mask.end(), 0.0f);
    d.mesh.mask[0] = 1.0f;
    d.mesh.mask[1] = 0.5f;
    d.mesh.markAllDirty();
    CHECK(run(d, "selection_set_store", {{"name", "Base mask"}, {"channels", "mask"}}).ok);
    CHECK(run(d, "subdiv_level", {{"level", 3.0}}).ok);
    const std::vector<float> up = d.mesh.mask;
    d.mesh.clearMask();
    CHECK(run(d, "selection_set_restore", {{"name", "Base mask"}}).ok);
    CHECK(d.mesh.mask.size() == up.size());
    float diff = 0.0f;
    for (size_t v = 0; v < up.size() && v < d.mesh.mask.size(); ++v) diff = std::max(diff, std::abs(up[v] - d.mesh.mask[v]));
    CHECK(diff < 1e-5f);

    // The middle level, both ways; sets also survive stepping (they belong to the Part).
    CHECK(run(d, "subdiv_level", {{"level", 2.0}}).ok);
    CHECK(setCount(d.mesh) == 2);
    CHECK(run(d, "selection_set_restore", {{"name", "Top mask"}}).ok);
    CHECK(run(d, "selection_set_restore", {{"name", "Base mask"}}).ok);
    CHECK(d.mesh.mask.size() == d.mesh.vertexCount());
    // Undo across a level step brings the list along unchanged.
    CHECK(run(d, "undo").ok);
    CHECK(setCount(d.mesh) == 2);

    // A set that fits no level is refused with a message.
    Document other = makeDoc(makeIcosphere(2));
    CHECK(run(other, "selection_set_store", {{"name", "Other"}}).ok);
    SelectionSetData data;
    std::string err;
    CHECK(!selectionSetAt(d.mesh, *setNamed(other.mesh, "Other"), kSetMask, data, err) && !err.empty());
}

TEST(selection_sets_morph_brush_and_morph_to_set) {
    Document d = makeDoc(makeIcosphere(4));
    const std::vector<glm::vec3> original = d.mesh.positions;
    CHECK(!registry().execute(d, "selection_set_morph_target", {{"name", "Rest"}}).ok);
    CHECK(run(d, "selection_set_store", {{"name", "Rest"}, {"channels", "morph"}}).ok);
    // Sculpt: a bump.
    for (int i = 0; i < 3; ++i)
        CHECK(run(d, "stroke", {{"points", "-0.3,0,2 0.3,0,2"}, {"brush", "Standard"}, {"radius", 0.5}, {"strength", 1.0}}).ok);
    const float sculpted = maxDistance(d.mesh.positions, original);
    CHECK(sculpted > 0.01f);
    // Without a target the Morph brush leaves the surface alone.
    const std::vector<glm::vec3> bumped = d.mesh.positions;
    run(d, "stroke", {{"points", "-0.3,0,2 0.3,0,2"}, {"brush", "Morph"}, {"radius", 0.6}, {"strength", 1.0}});
    CHECK(d.mesh.positions == bumped);
    // With one it pulls the bump back.
    CHECK(run(d, "selection_set_morph_target", {{"name", "Rest"}}).ok);
    for (int i = 0; i < 4; ++i)
        CHECK(run(d, "stroke", {{"points", "-0.3,0,2 0.3,0,2"}, {"brush", "Morph"}, {"radius", 0.6}, {"strength", 1.0}}).ok);
    CHECK(maxDistance(d.mesh.positions, original) < sculpted * 0.5f);
    // Morph to Set: halfway, then all of the way, within the mask; undo puts it back.
    CHECK(run(d, "undo").ok);
    const std::vector<glm::vec3> start = d.mesh.positions;
    d.mesh.ensureMask();
    for (size_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].x > 0.1f ? 1.0f : 0.0f;
    CHECK(run(d, "selection_set_morph", {{"name", "Rest"}, {"amount", 1.0}}).ok);
    for (size_t v = 0; v < d.mesh.vertexCount(); ++v) {
        if (d.mesh.mask[v] == 1.0f) CHECK(d.mesh.positions[v] == start[v]);
        else CHECK(glm::length(d.mesh.positions[v] - original[v]) < 1e-5f);
    }
    CHECK(run(d, "undo").ok);
    CHECK(d.mesh.positions == start);
    d.mesh.clearMask();
    // Restoring the shape needs asking for it.
    CHECK(run(d, "selection_set_restore", {{"name", "Rest"}, {"channels", "morph"}}).ok);
    CHECK(maxDistance(d.mesh.positions, original) < 1e-5f);
    // The target goes with a delete (and comes back with its undo).
    CHECK(run(d, "selection_set_delete", {{"name", "Rest"}}).ok);
    CHECK(!d.mesh.selectionSets);
    CHECK(run(d, "undo").ok);
    CHECK(d.mesh.selectionSets && d.mesh.selectionSets->morphTarget == "Rest");
}

// Tool > Morph: Store / Delete / Apply, the Morph slider (live blend), the per-axis sliders and Project Morph.
TEST(morph_panel_store_apply_slider_axes_project) {
    Document d = makeDoc(makeIcosphere(4));
    const std::vector<glm::vec3> stored = d.mesh.positions;
    CHECK(!registry().execute(d, "morph_apply", {{"amount", 1.0}}).ok); // no target yet
    CHECK(!registry().execute(d, "morph_delete").ok);
    CHECK(run(d, "morph_store").ok);
    CHECK(d.mesh.selectionSets && d.mesh.selectionSets->morphTarget == kMorphTargetName);
    CHECK(setCount(d.mesh) == 1);
    // One undo step: set and target together.
    CHECK(run(d, "undo").ok);
    CHECK(!d.mesh.selectionSets);
    CHECK(run(d, "redo").ok);
    CHECK(d.mesh.selectionSets && d.mesh.selectionSets->morphTarget == kMorphTargetName);
    for (int i = 0; i < 1; ++i)
        CHECK(run(d, "stroke", {{"points", "-0.3,0,2 0.3,0,2"}, {"brush", "Standard"}, {"radius", 0.5}, {"strength", 1.0}}).ok);
    const std::vector<glm::vec3> current = d.mesh.positions;
    CHECK(maxDistance(current, stored) > 0.01f);
    // The slider's two ends: 0 is the current shape, 1 the stored one.
    CHECK(run(d, "morph_apply", {{"amount", 0.0}}).ok);
    CHECK(d.mesh.positions == current);
    MorphBlend blend;
    std::string msg;
    CHECK(blend.begin(d, MorphAxes{}, msg));
    blend.set(d, 1.0f);
    CHECK(maxDistance(d.mesh.positions, stored) < 1e-5f);
    blend.set(d, 0.5f);
    for (size_t v = 0; v < current.size(); ++v) CHECK(glm::length(d.mesh.positions[v] - (current[v] + stored[v]) * 0.5f) < 1e-5f);
    blend.set(d, 0.0f); // dragging back is exact
    CHECK(d.mesh.positions == current);
    blend.set(d, 1.0f);
    CHECK(blend.commit(d, msg));
    CHECK(maxDistance(d.mesh.positions, stored) < 1e-5f);
    CHECK(run(d, "undo").ok); // the whole drag is one step
    CHECK(d.mesh.positions == current);
    CHECK(run(d, "redo").ok);
    CHECK(maxDistance(d.mesh.positions, stored) < 1e-5f);
    CHECK(run(d, "undo").ok);
    // Cancel puts the surface back and leaves no undo step.
    CHECK(blend.begin(d, MorphAxes{}, msg));
    blend.set(d, 0.7f);
    blend.cancel(d);
    CHECK(d.mesh.positions == current);
    // Axes: Width 0 keeps every x, Height and Distance move.
    CHECK(run(d, "morph_apply", {{"amount", 1.0}, {"width", 0.0}}).ok);
    for (size_t v = 0; v < current.size(); ++v) {
        CHECK(d.mesh.positions[v].x == current[v].x);
        CHECK(std::abs(d.mesh.positions[v].y - stored[v].y) < 1e-5f);
        CHECK(std::abs(d.mesh.positions[v].z - stored[v].z) < 1e-5f);
    }
    CHECK(run(d, "undo").ok);
    CHECK(d.mesh.positions == current);
    // The mask holds vertices back.
    d.mesh.ensureMask();
    for (size_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = d.mesh.positions[v].x > 0.1f ? 1.0f : 0.0f;
    CHECK(run(d, "morph_apply").ok);
    for (size_t v = 0; v < current.size(); ++v) {
        if (d.mesh.mask[v] == 1.0f) CHECK(d.mesh.positions[v] == current[v]);
        else CHECK(glm::length(d.mesh.positions[v] - stored[v]) < 1e-5f);
    }
    CHECK(run(d, "undo").ok);
    d.mesh.clearMask();
    // Project Morph: the surface ends on the stored shape's surface (here the bump goes back).
    CHECK(run(d, "morph_project", {{"distance", 0.2}}).ok);
    // (Vertices slide along their normals onto the sphere, so judge the radius, not the distance to their own stored place.)
    float bumpHeight = 0.0f, offSphere = 0.0f;
    for (size_t v = 0; v < current.size(); ++v) {
        bumpHeight = std::max(bumpHeight, std::abs(glm::length(current[v]) - glm::length(stored[v])));
        offSphere = std::max(offSphere, std::abs(glm::length(d.mesh.positions[v]) - glm::length(stored[v])));
    }
    CHECK(bumpHeight > 0.05f);
    CHECK(offSphere < bumpHeight * 0.5f);
    CHECK(run(d, "undo").ok);
    CHECK(d.mesh.positions == current);
    // The pull fades toward Reach: with a Reach that ends inside the bump, the move is continuous across its edge (no step
    // between neighbouring vertices anywhere near the size of the move itself; a hard edge made a cliff, artist-qa 11-30).
    CHECK(run(d, "morph_project", {{"distance", 0.04}}).ok);
    const float reach = 0.04f * glm::length(d.mesh.bounds().extent());
    auto radial = [&](uint32_t v) { return std::abs(glm::length(current[v]) - glm::length(stored[v])); };
    auto move = [&](uint32_t v) { return d.mesh.positions[v] - current[v]; };
    float maxMove = 0.0f, nearEdge = 0.0f, edgeStep = 0.0f;
    for (uint32_t v = 0; v < current.size(); ++v) {
        maxMove = std::max(maxMove, glm::length(move(v)));
        if (radial(v) > 0.85f * reach) nearEdge = std::max(nearEdge, glm::length(move(v))); // a hard edge moved these all the way
    }
    // Across the edge of what projects the move changes by a small part of Reach from one neighbour to the next (a hard edge:
    // by the whole move).
    for (const glm::uvec3& t : d.mesh.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = t[k], b = t[(k + 1) % 3];
            if (radial(a) > 0.7f * reach || radial(b) > 0.7f * reach) edgeStep = std::max(edgeStep, glm::length(move(a) - move(b)));
        }
    CHECK(maxMove > 0.02f);
    CHECK(nearEdge < 0.3f * reach);
    CHECK(edgeStep < 0.3f * reach);
    CHECK(run(d, "undo").ok);
    CHECK(d.mesh.positions == current);
    // Delete takes the set and the target; undo brings both back; the project keeps them.
    CHECK(run(d, "morph_delete").ok);
    CHECK(!d.mesh.selectionSets);
    CHECK(run(d, "undo").ok);
    CHECK(d.mesh.selectionSets && d.mesh.selectionSets->morphTarget == kMorphTargetName);
}

// Tool > Morph > Switch: the surface and the stored shape trade places (one undo step), again returns, the Morph brush pulls
// toward the new target, a different mesh refuses, a sculpt layer takes the move.
TEST(morph_switch_swaps_surface_and_target) {
    Document d = makeDoc(makeIcosphere(4));
    CHECK(!morphSwitchBlocker(d).empty());
    CHECK(!registry().execute(d, "morph_switch").ok); // no target yet
    const std::vector<glm::vec3> original = d.mesh.positions;
    CHECK(run(d, "morph_store").ok);
    CHECK(morphSwitchBlocker(d).empty());
    CHECK(run(d, "stroke", {{"points", "-0.3,0,2 0.3,0,2"}, {"brush", "Standard"}, {"radius", 0.5}, {"strength", 1.0}}).ok);
    const std::vector<glm::vec3> detailed = d.mesh.positions;
    CHECK(maxDistance(detailed, original) > 0.01f);

    // A mask and a hidden face hold nothing back: it is a swap, not a blend.
    d.mesh.ensureMask();
    for (size_t v = 0; v < d.mesh.vertexCount(); ++v) d.mesh.mask[v] = v % 3 == 0 ? 1.0f : 0.0f;
    CHECK(run(d, "morph_switch").ok);
    CHECK(maxDistance(d.mesh.positions, original) < 1e-6f);
    {
        // The target is now the detailed shape.
        SelectionSetData data;
        std::string err;
        const SelectionSetList* list = d.mesh.selectionSets.get();
        CHECK(list && list->morphTarget == kMorphTargetName && setCount(d.mesh) == 1);
        CHECK(selectionSetAt(d.mesh, *list->sets[size_t(list->find(kMorphTargetName))], kSetMorph, data, err));
        CHECK(maxDistance(data.positions, detailed) < 1e-6f);
    }
    // Switch again returns both; every step is one undo step.
    CHECK(run(d, "morph_switch").ok);
    CHECK(maxDistance(d.mesh.positions, detailed) < 1e-6f);
    CHECK(run(d, "undo").ok);
    CHECK(maxDistance(d.mesh.positions, original) < 1e-6f);
    CHECK(run(d, "undo").ok); // (the first Switch)
    CHECK(maxDistance(d.mesh.positions, detailed) < 1e-6f);
    CHECK(run(d, "redo").ok);
    CHECK(maxDistance(d.mesh.positions, original) < 1e-6f);
    d.mesh.clearMask();

    // The Morph brush pulls toward the detailed shape now: reintroduce it selectively (a stroke moves part of the way).
    {
        Sculptor probe;
        const std::vector<glm::vec3>* t = probe.morphTarget(d.mesh);
        CHECK(t && maxDistance(*t, detailed) < 1e-6f);
    }
    CHECK(run(d, "stroke", {{"points", "-0.3,0,2 0.3,0,2"}, {"brush", "Morph"}, {"radius", 0.6}, {"strength", 1.0}}).ok);
    CHECK(maxDistance(d.mesh.positions, original) > 0.005f);
    CHECK(run(d, "undo").ok);
    CHECK(maxDistance(d.mesh.positions, original) < 1e-6f);

    // With a sculpt layer the move goes into the active layer's offsets and the evaluated surface still lands on the target.
    CHECK(run(d, "layer_add").ok);
    CHECK(run(d, "morph_switch").ok);
    CHECK(maxDistance(d.mesh.positions, detailed) < 1e-4f);
    CHECK(run(d, "undo").ok);
    CHECK(maxDistance(d.mesh.positions, original) < 1e-4f);

    // A different mesh refuses with a clear line and changes nothing: a target stored on 4 subdivisions put onto a coarser Part.
    Document small = makeDoc(makeIcosphere(1));
    auto list = std::make_shared<SelectionSetList>(*d.mesh.selectionSets);
    small.mesh.selectionSets = std::shared_ptr<const SelectionSetList>(list);
    const std::vector<glm::vec3> coarse = small.mesh.positions;
    const std::string why = morphSwitchBlocker(small);
    CHECK(!why.empty() && why.find("topology") != std::string::npos);
    const CommandResult refused = registry().execute(small, "morph_switch");
    CHECK(!refused.ok && refused.message.find("topology") != std::string::npos);
    CHECK(small.mesh.positions == coarse);
}

// Project Morph on the two shapes artist-qa found rough: a ring-shaped bump and a bump cut with crease lines. Whatever Reach, the move
// changes by a small part of itself from one vertex to its neighbour (no saw-toothed ring, no torn lines).
TEST(morph_project_ring_and_creased_bump_move_is_smooth) {
    for (const bool creased : {false, true}) {
        Document d = makeDoc(makeIcosphere(5));
        CHECK(run(d, "morph_store").ok);
        std::string ring;
        for (int k = 0; k <= 24; ++k) {
            const float a = 6.2831853f * float(k) / 24.0f;
            char buf[64];
            std::snprintf(buf, sizeof buf, "%s%.3f,%.3f,2", k ? " " : "", double(0.45f * std::cos(a)), double(0.45f * std::sin(a)));
            ring += buf;
        }
        for (int i = 0; i < 2; ++i) CHECK(run(d, "stroke", {{"points", ring}, {"brush", "Inflate"}, {"radius", 0.3}, {"strength", 1.0}}).ok);
        if (creased)
            for (const char* line : {"-0.5,-0.4,2 0.5,0.4,2", "-0.5,0.4,2 0.5,-0.4,2", "0,-0.6,2 0,0.6,2"})
                CHECK(run(d, "stroke", {{"points", line}, {"brush", "Crease"}, {"radius", 0.08}, {"strength", 1.0}}).ok);
        const std::vector<glm::vec3> current = d.mesh.positions;
        CHECK(maxDistance(current, d.mesh.selectionSets->sets[0]->positions) > 0.05f);
        for (const double distance : {0.05, 0.15}) {
            CHECK(run(d, "morph_project", {{"distance", distance}}).ok);
            float maxMove = 0.0f, maxStep = 0.0f;
            for (size_t v = 0; v < current.size(); ++v) maxMove = std::max(maxMove, glm::length(d.mesh.positions[v] - current[v]));
            for (const glm::uvec3& t : d.mesh.triangles)
                for (int k = 0; k < 3; ++k) {
                    const uint32_t a = t[k], b = t[(k + 1) % 3];
                    maxStep = std::max(maxStep, glm::length((d.mesh.positions[a] - current[a]) - (d.mesh.positions[b] - current[b])));
                }
            const float reach = float(distance) * glm::length(d.mesh.bounds().extent());
            CHECK(maxMove > 0.01f);
            CHECK(maxStep < 0.15f * reach); // (a per-vertex fade without smoothing: 0.26 at Reach 0.05)
            CHECK(run(d, "undo").ok);
            CHECK(d.mesh.positions == current);
        }
    }
}

TEST(selection_sets_morph_across_levels) {
    Document d = makeDoc(makeCube(3));
    CHECK(run(d, "subdiv_divide").ok); // levels 1..2, at the top
    const std::vector<glm::vec3> topRest = d.mesh.positions;
    CHECK(run(d, "subdiv_level", {{"level", 1.0}}).ok);
    CHECK(run(d, "selection_set_store", {{"name", "Rest"}, {"channels", "morph"}}).ok); // stored at the base
    // Reshape the base, step up: the top moved too.
    for (glm::vec3& p : d.mesh.positions) p *= 1.3f;
    d.mesh.recomputeAllNormals();
    d.mesh.markAllDirty();
    d.bvhDirty = true;
    CHECK(run(d, "subdiv_level", {{"level", 2.0}}).ok);
    const float moved = maxDistance(d.mesh.positions, topRest);
    CHECK(moved > 0.1f);
    // Morph to Set at the top, from a set stored at the base: back to (nearly) the old top.
    CHECK(run(d, "selection_set_morph", {{"name", "Rest"}}).ok);
    CHECK(maxDistance(d.mesh.positions, topRest) < moved * 0.05f);
    // The Morph brush resolves the target at this level too.
    CHECK(run(d, "selection_set_morph_target", {{"name", "Rest"}}).ok);
    Sculptor probe;
    const std::vector<glm::vec3>* target = probe.morphTarget(d.mesh);
    CHECK(target && target->size() == d.mesh.vertexCount());
}

TEST(selection_sets_project_roundtrip) {
    Document d = makeDoc(makeIcosphere(3));
    paintState(d.mesh, 0.0f, true);
    CHECK(run(d, "selection_set_store", {{"name", "Everything"}, {"channels", "all"}}).ok);
    CHECK(run(d, "selection_set_store", {{"name", "Mask only"}, {"channels", "mask"}}).ok);
    CHECK(run(d, "selection_set_morph_target", {{"name", "Everything"}}).ok);
    const Mesh saved = d.mesh;
    // A second Part with its own set.
    d.addPart(makeCube(2), "Box");
    CHECK(run(d, "selection_set_from_visible", {{"name", "Box visible"}}).ok);
    const std::string path = tempPath("sf_selection_sets.sfproj");
    std::string err;
    CHECK(saveProject(path, d, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.partCount() == 2);
    back.selectPart(0);
    CHECK(setCount(back.mesh) == 2);
    CHECK(back.mesh.selectionSets && back.mesh.selectionSets->morphTarget == "Everything");
    SelectionSetData a, b;
    decodeSelectionSet(*setNamed(saved, "Everything"), kSetAllChannels, a);
    decodeSelectionSet(*setNamed(back.mesh, "Everything"), kSetAllChannels, b);
    CHECK(a.mask == b.mask && a.colors == b.colors && a.hidden == b.hidden && a.facegroups == b.facegroups &&
          a.positions == b.positions && a.uvs == b.uvs);
    back.selectPart(1);
    CHECK(setNamed(back.mesh, "Box visible"));
    // Undo isn't carried by projects: the loaded list is simply there.
    CHECK(!back.undo.canUndo());
    std::filesystem::remove(path);
}

TEST(selection_sets_old_projects) {
    // A project saved before selection sets existed loads without any, and gains them.
    Document d;
    std::string err;
    CHECK(loadProject(SF_TEST_DATA_DIR "/levels_v5_sphere.sfproj", d, err));
    CHECK(!d.mesh.selectionSets);
    CHECK(subdivLevelCount(d.mesh) > 1);
    CHECK(run(d, "selection_set_store", {{"name", "At level"}, {"channels", "mask,morph"}}).ok);
    const std::string path = tempPath("sf_selection_sets_levels.sfproj");
    CHECK(saveProject(path, d, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(setCount(back.mesh) == 1 && setNamed(back.mesh, "At level")->level == subdivCurrentLevel(back.mesh));
    CHECK(run(back, "subdiv_level", {{"level", 1.0}}).ok);
    CHECK(run(back, "selection_set_restore", {{"name", "At level"}}).ok);
    std::filesystem::remove(path);
}

TEST(selection_sets_file_export_import) {
    Document d = makeDoc(makeIcosphere(3));
    paintState(d.mesh);
    CHECK(run(d, "selection_set_store", {{"name", "A"}, {"channels", "mask,visibility"}}).ok);
    CHECK(run(d, "selection_set_store", {{"name", "B"}, {"channels", "facegroups"}}).ok);
    const std::string path = tempPath("sf_sets.sfsets");
    CHECK(run(d, "selection_sets_export", {{"path", path}}).ok);
    Document other = makeDoc(makeIcosphere(3));
    CHECK(run(other, "selection_sets_import", {{"path", path}}).ok);
    CHECK(setCount(other.mesh) == 2);
    CHECK(run(other, "selection_set_restore", {{"name", "A"}}).ok);
    CHECK(other.mesh.mask == d.mesh.mask && other.mesh.hidden == d.mesh.hidden);
    CHECK(run(other, "undo").ok);
    CHECK(run(other, "undo").ok);
    CHECK(setCount(other.mesh) == 0);
    // One set only; a mesh it doesn't fit says so.
    CHECK(run(d, "selection_sets_export", {{"path", path}, {"name", "B"}}).ok);
    Document small = makeDoc(makeIcosphere(1));
    const CommandResult r = run(small, "selection_sets_import", {{"path", path}});
    CHECK(r.ok && r.message.find("don't fit") != std::string::npos && setCount(small.mesh) == 1);
    CHECK(!registry().execute(small, "selection_set_restore", {{"name", "B"}}).ok);
    CHECK(!registry().execute(small, "selection_sets_import", {{"path", tempPath("sf_sets_missing.sfsets")}}).ok);
    std::filesystem::remove(path);
}

TEST(selection_sets_usd_roundtrip) {
    Document d = makeDoc(makeIcosphere(3));
    paintState(d.mesh, 0.0f, true);
    CHECK(run(d, "selection_set_store", {{"name", "Front half"}, {"channels", "mask,facegroups,visibility,paint"}}).ok);
    const Mesh expected = d.mesh;
    const std::string path = tempPath("sf_sets.usda");
    std::string err;
    CHECK(saveUsd(path, &d.mesh, nullptr, "Sculpt", err));
    Mesh back;
    SplatCloud splats;
    CHECK(loadUsd(path, back, splats, err));
    CHECK(back.vertexCount() == expected.vertexCount() && back.triangleCount() == expected.triangleCount());
    const SelectionSet* s = setNamed(back, "Front half");
    CHECK(s && s->has(kSetMask) && s->has(kSetVisibility) && s->has(kSetFaceGroups) && s->has(kSetPaint));
    if (s) {
        SelectionSetData a;
        decodeSelectionSet(*s, kSetAllChannels, a);
        CHECK(a.hidden == expected.hidden);
        CHECK(a.facegroups == expected.facegroups);
        float diff = 0.0f;
        for (size_t v = 0; v < a.mask.size() && v < expected.mask.size(); ++v) diff = std::max(diff, std::abs(a.mask[v] - expected.mask[v]));
        CHECK(a.mask.size() == expected.mask.size() && diff < 1e-5f);
    }
    std::filesystem::remove(path);
}

// Stored masks (Tool > Stored Masks): store-load round trip, reorder, merge = per-vertex max, flatten, wipe, project.
TEST(stored_masks_roundtrip_merge_flatten_wipe_order) {
    Document d = makeDoc(makeIcosphere(3));
    Mesh& m = d.mesh;
    m.ensureMask();
    // Mask A: top half soft (0.5); mask B: right half (x > 0) with a graded 0.25 band; mask C: nothing.
    for (size_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].y > 0.0f ? 0.5f : 0.0f;
    CHECK(run(d, "selection_set_store", {{"name", "A"}, {"channels", "mask"}}).ok);
    const std::vector<float> maskA = m.mask;
    for (size_t v = 0; v < m.vertexCount(); ++v) m.mask[v] = m.positions[v].x > 0.2f ? 1.0f : (m.positions[v].x > 0.0f ? 0.25f : 0.0f);
    CHECK(run(d, "selection_set_store", {{"name", "B"}, {"channels", "mask"}}).ok);
    const std::vector<float> maskB = m.mask;
    m.clearMask();
    CHECK(run(d, "selection_set_store", {{"name", "C"}, {"channels", "mask"}}).ok);
    CHECK(setCount(m) == 3);

    // Store-load round trip: clear, load, identical.
    CHECK(run(d, "selection_set_restore", {{"name", "A"}, {"channels", "mask"}}).ok);
    CHECK(m.mask == maskA);

    // Merge = max of the masks at every vertex; sources stay; one undo step.
    CHECK(run(d, "selection_set_merge", {{"names", "A|B"}, {"into", "AB"}, {"channels", "mask"}}).ok);
    CHECK(setCount(m) == 4);
    SelectionSetData ab;
    decodeSelectionSet(*setNamed(m, "AB"), kSetMask, ab);
    bool allMax = ab.mask.size() == maskA.size();
    for (size_t v = 0; allMax && v < maskA.size(); ++v) allMax = ab.mask[v] == std::max(maskA[v], maskB[v]);
    CHECK(allMax);
    CHECK(setNamed(m, "A") && setNamed(m, "B"));
    CHECK(run(d, "undo").ok);
    CHECK(setCount(m) == 3);
    CHECK(run(d, "redo").ok);
    CHECK(!registry().execute(d, "selection_set_merge", {{"names", "A"}}).ok);      // needs two
    CHECK(!registry().execute(d, "selection_set_merge", {{"names", "A|Nope"}}).ok); // unknown

    // Flatten: soft values go hard (>= 0.5 -> 1), in place, and only the mask sets change.
    CHECK(run(d, "selection_set_flatten", {{"names", "A|B"}}).ok);
    SelectionSetData fa, fb;
    decodeSelectionSet(*setNamed(m, "A"), kSetMask, fa);
    decodeSelectionSet(*setNamed(m, "B"), kSetMask, fb);
    bool hard = true;
    for (size_t v = 0; v < fa.mask.size(); ++v) hard = hard && fa.mask[v] == (maskA[v] >= 0.5f ? 1.0f : 0.0f);
    for (size_t v = 0; v < fb.mask.size(); ++v) hard = hard && fb.mask[v] == (maskB[v] >= 0.5f ? 1.0f : 0.0f);
    CHECK(hard);
    CHECK(setCount(m) == 4);
    CHECK(run(d, "undo").ok);
    SelectionSetData ua;
    decodeSelectionSet(*setNamed(m, "A"), kSetMask, ua);
    CHECK(ua.mask == maskA);
    CHECK(run(d, "redo").ok);

    // Reorder: move C to the front, and the order stays through undo and a saved project.
    CHECK(run(d, "selection_set_move", {{"name", "C"}, {"position", 1.0}}).ok);
    CHECK(m.selectionSets->sets.front()->name == "C");
    CHECK(run(d, "undo").ok);
    CHECK(m.selectionSets->sets.front()->name == "A");
    CHECK(run(d, "redo").ok);
    CHECK(run(d, "selection_set_move", {{"name", "C"}, {"position", 99.0}}).ok); // clamps to the end
    CHECK(m.selectionSets->sets.back()->name == "C");
    CHECK(run(d, "selection_set_move", {{"name", "C"}, {"position", 2.0}}).ok);
    std::vector<std::string> order;
    for (const auto& s : m.selectionSets->sets) order.push_back(s->name);
    const std::string path = tempPath("sf_stored_masks.sfproj");
    std::string err;
    CHECK(saveProject(path, d, err));
    Document back;
    CHECK(loadProject(path, back, err));
    std::vector<std::string> loaded;
    if (back.mesh.selectionSets)
        for (const auto& s : back.mesh.selectionSets->sets) loaded.push_back(s->name);
    CHECK(loaded == order);
    SelectionSetData la;
    if (setNamed(back.mesh, "AB")) decodeSelectionSet(*setNamed(back.mesh, "AB"), kSetMask, la);
    CHECK(la.mask == ab.mask); // merged before flatten: soft values survive the project
    std::filesystem::remove(path);

    // Wipe: some by name, then the mask-only ones, never the sets holding more.
    CHECK(run(d, "selection_set_store", {{"name", "Big"}, {"channels", "mask,visibility"}}).ok);
    CHECK(run(d, "selection_set_wipe", {{"names", "C"}}).ok);
    CHECK(!setNamed(m, "C") && setCount(m) == 4);
    CHECK(run(d, "selection_set_wipe", {{"mask_only", true}}).ok);
    CHECK(setCount(m) == 1 && setNamed(m, "Big"));
    CHECK(run(d, "undo").ok); // one step brings every wiped mask back
    CHECK(setCount(m) == 4);
    CHECK(run(d, "selection_set_wipe").ok);
    CHECK(setCount(m) == 0);
    CHECK(!m.selectionSets);
    CHECK(run(d, "selection_set_wipe").ok); // nothing left: harmless
}

// A set is sized for one topology: Decimate (or any op that rebuilds the mesh) clears the sets it no longer fits, with
// a note and an undo step; the saved project doesn't carry them.
TEST(selection_sets_invariant_cleared_when_the_mesh_changes) {
    Document d = makeDoc(makeIcosphere(5)); // 10k triangles
    paintState(d.mesh);
    CHECK(run(d, "selection_set_store", {{"name", "Big A"}, {"channels", "all"}}).ok);
    CHECK(run(d, "selection_set_store", {{"name", "Big B"}, {"channels", "mask,morph"}}).ok);
    CHECK(run(d, "selection_set_morph_target", {{"name", "Big B"}}).ok);
    CHECK(setCount(d.mesh) == 2);
    const std::string path = tempPath("sf_stale_sets_big.sfproj");
    std::string err;
    CHECK(saveProject(path, d, err));
    const auto withSets = std::filesystem::file_size(path);

    const CommandResult r = run(d, "decimate", {{"triangles", 200.0}});
    CHECK(r.ok);
    CHECK(r.message.find("2 selection sets cleared: the mesh changed") != std::string::npos);
    CHECK(setCount(d.mesh) == 0 && !d.mesh.selectionSets);
    const std::string small = tempPath("sf_stale_sets_small.sfproj");
    CHECK(saveProject(small, d, err));
    CHECK(std::filesystem::file_size(small) * 10 < withSets);
    Document back;
    CHECK(loadProject(small, back, err));
    CHECK(setCount(back.mesh) == 0);

    // Undo brings the sets (and the target) back with the mesh; redo clears them again.
    CHECK(run(d, "undo").ok);
    CHECK(setCount(d.mesh) == 2 && d.mesh.selectionSets->morphTarget == "Big B");
    CHECK(run(d, "redo").ok);
    CHECK(setCount(d.mesh) == 0);
    std::filesystem::remove(path);
    std::filesystem::remove(small);
}

TEST(selection_sets_invariant_survive_levels_but_not_removed_levels) {
    Document d = makeDoc(makeCube(3));
    CHECK(run(d, "selection_set_store", {{"name", "Base"}, {"channels", "mask,visibility"}}).ok);
    CHECK(run(d, "subdiv_divide").ok); // maps between the levels: stays
    CHECK(setCount(d.mesh) == 1);
    const CommandResult r = run(d, "subdiv_delete_lower"); // the level it was stored on goes
    CHECK(r.ok && r.message.find("1 selection set cleared") != std::string::npos);
    CHECK(setCount(d.mesh) == 0);
    CHECK(run(d, "undo").ok);
    CHECK(setCount(d.mesh) == 1 && subdivLevelCount(d.mesh) == 2);
    CHECK(run(d, "redo").ok);
    CHECK(setCount(d.mesh) == 0);
}

// A list that holds a set for another mesh (a file from before this) never reaches a saved project, and one that
// does reach a loaded project is dropped with a note.
TEST(selection_sets_invariant_for_another_mesh_are_not_saved_or_loaded) {
    Document d = makeDoc(makeIcosphere(3));
    CHECK(run(d, "selection_set_store", {{"name", "Fits"}, {"channels", "mask"}}).ok);
    Mesh other = makeIcosphere(5);
    paintState(other);
    auto list = std::make_shared<SelectionSetList>(*d.mesh.selectionSets);
    list->sets.push_back(std::make_shared<const SelectionSet>(captureSelectionSet(other, "Stale", kSetAllChannels)));
    list->morphTarget = "Stale";
    d.mesh.selectionSets = list;
    CHECK(!selectionSetFits(d.mesh, *list->sets[1]));
    const std::string path = tempPath("sf_stale_sets_guard.sfproj");
    std::string err;
    CHECK(saveProject(path, d, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(setCount(back.mesh) == 1 && setNamed(back.mesh, "Fits") && back.mesh.selectionSets->morphTarget.empty());
    CHECK(back.notice.find("selection set") == std::string::npos);

    // An older file that carries one: swap a set's packed data for one sized for a bigger mesh.
    std::vector<ZipEntry> entries;
    CHECK(readStoredZip(path, entries, err));
    const std::vector<uint8_t> stale = packSelectionSet(*list->sets[1]);
    bool swapped = false;
    for (ZipEntry& e : entries)
        if (e.name == "parts/0/sets/0.bin") {
            e.external = nullptr;
            e.externalSize = 0;
            e.data = stale;
            swapped = true;
        }
    CHECK(swapped);
    bool patched = false;
    for (ZipEntry& e : entries)
        if (e.name == "manifest.json") {
            std::string manifest(reinterpret_cast<const char*>(e.bytes()), e.size());
            const size_t file = manifest.find("\"parts/0/sets/0.bin\""); // its descriptor: file, type, components, count
            const std::string key = "\"count\":";
            const size_t at = file == std::string::npos ? file : manifest.find(key, file);
            if (at != std::string::npos) {
                const size_t from = at + key.size();
                manifest.replace(from, manifest.find_first_of(",}", from) - from, std::to_string(stale.size()));
                e.external = nullptr;
                e.externalSize = 0;
                e.data.assign(manifest.begin(), manifest.end());
                patched = true;
            }
        }
    CHECK(patched);
    const std::string old = tempPath("sf_stale_sets_old.sfproj");
    CHECK(writeStoredZip(old, entries, 1, err));
    Document loaded;
    CHECK(loadProject(old, loaded, err)); // no crash
    CHECK(setCount(loaded.mesh) == 0);
    CHECK(loaded.notice.find("1 selection set cleared") != std::string::npos);
    std::filesystem::remove(path);
    std::filesystem::remove(old);
}

// The invariant behind all of it: whatever rebuilds the mesh, no set the Part holds is sized for another mesh, and
// undo / redo keep it true.
TEST(selection_sets_invariant_every_set_fits_after_any_topology_change) {
    auto allFit = [](const Mesh& m) {
        if (!m.selectionSets) return true;
        for (const auto& s : m.selectionSets->sets)
            if (!selectionSetFits(m, *s)) return false;
        return m.selectionSets->morphTarget.empty() || m.selectionSets->find(m.selectionSets->morphTarget) >= 0;
    };
    const std::vector<std::pair<std::string, Args>> ops = {
        {"decimate", {{"ratio", 0.4}}}, {"remesh", {{"resolution", 24.0}}}, {"subdivide", {}}, {"mirror", {}}};
    for (const auto& [op, args] : ops) {
        Document d = makeDoc(makeIcosphere(3));
        paintState(d.mesh);
        CHECK(run(d, "selection_set_store", {{"name", "A"}, {"channels", "all"}}).ok);
        CHECK(run(d, "selection_set_morph_target", {{"name", "A"}}).ok);
        const CommandResult r = registry().execute(d, op, args);
        if (!r.ok) std::printf("  (%s unavailable here: %s)\n", op.c_str(), r.message.c_str());
        CHECK(allFit(d.mesh));
        if (r.ok && d.undo.canUndo()) {
            CHECK(run(d, "undo").ok);
            CHECK(allFit(d.mesh));
            CHECK(run(d, "redo").ok);
            CHECK(allFit(d.mesh));
        }
    }
}

// The Morph panel's stored shape is a set like the others (the "Morph Target" set): Decimate clears it and the target
// pointer, a project never holds it for a mesh it doesn't fit, and a stale one in a file is dropped on load.
TEST(selection_sets_invariant_morph_target_follows_the_mesh) {
    Document d = makeDoc(makeIcosphere(5));
    CHECK(run(d, "morph_store").ok);
    CHECK(d.mesh.selectionSets && d.mesh.selectionSets->morphTarget == kMorphTargetName);
    const std::string big = tempPath("sf_stale_morph_big.sfproj"), small = tempPath("sf_stale_morph_small.sfproj");
    std::string err;
    CHECK(saveProject(big, d, err));
    CHECK(run(d, "decimate", {{"triangles", 200.0}}).ok);
    CHECK(!d.mesh.selectionSets); // the target and its shape are gone together
    CHECK(saveProject(small, d, err));
    CHECK(std::filesystem::file_size(small) * 4 < std::filesystem::file_size(big)); // (200 triangles and no 10k-vertex shape)
    Document back;
    CHECK(loadProject(small, back, err));
    CHECK(!back.mesh.selectionSets);
    // The Morph panel's stored shape of a mesh that then changed under it (a list put back by hand): not saved either.
    d.mesh.selectionSets = std::make_shared<SelectionSetList>(*[&] {
        Document o = makeDoc(makeIcosphere(5));
        run(o, "morph_store");
        return o.mesh.selectionSets;
    }());
    CHECK(saveProject(small, d, err));
    Document again;
    CHECK(loadProject(small, again, err));
    CHECK(!again.mesh.selectionSets);
    std::filesystem::remove(big);
    std::filesystem::remove(small);
}
