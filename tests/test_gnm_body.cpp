// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Parametric Body (core/GnmBody.h): the embedded model parses; the C++ evaluator matches GNM's own float maths
// (tests/data/gnm_body_ref.txt, written by tools/gnm/bake_gnm_body.py from the original model) on vertices and
// joints; the body is all quads with UDIM UVs, closed, mirror-symmetric, standing on the ground at life size; each
// slider does what its name says; the pose presets put the arms where they claim; the sliders reshape it only while
// it is as they left it, and it stays posable once divided; the commands; a damaged file is refused.
#include "TestHarness.h"

#include "core/CloseHoles.h"
#include "core/Commands.h"
#include "core/GnmBody.h"
#include "core/GnmHead.h"
#include "core/Multires.h"
#include "core/Project.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

using namespace sf;

namespace {

struct RefSet {
    float tolerance = 0.0f;
    std::vector<float> sliders;
    std::vector<std::pair<uint32_t, glm::vec3>> vertices, joints;
};

std::vector<RefSet> readReference() {
    std::ifstream f(SF_TEST_DATA_DIR "/gnm_body_ref.txt");
    std::vector<RefSet> sets;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string tag;
        in >> tag;
        if (tag == "set") {
            RefSet s;
            int index = 0;
            in >> index >> s.tolerance;
            for (float c; in >> c;) s.sliders.push_back(c);
            sets.push_back(std::move(s));
        } else if ((tag == "v" || tag == "j") && !sets.empty()) {
            uint32_t i = 0;
            glm::vec3 p;
            in >> i >> p.x >> p.y >> p.z;
            (tag == "v" ? sets.back().vertices : sets.back().joints).push_back({i, p});
        }
    }
    return sets;
}

int slider(const char* name) {
    for (int i = 0; i < kGnmBodyPlainSliders; ++i)
        if (std::string(kGnmBodySliderNames[size_t(i)]) == name) return i;
    return -1;
}

// The unposed body with one slider at `value`: its skin and joints.
struct Shape {
    std::vector<glm::vec3> v, j;
    float height() const {
        float lo = 1e9f, hi = -1e9f;
        const GnmPart& skin = gnmBodyModel()->parts[0];
        for (uint32_t i = 0; i < skin.vertexCount; ++i) lo = std::min(lo, v[i].y), hi = std::max(hi, v[i].y);
        return hi - lo;
    }
    glm::vec3 joint(const char* name) const {
        const auto& joints = gnmBodyModel()->joints;
        for (size_t i = 0; i < joints.size(); ++i)
            if (joints[i].name == name) return j[i];
        return glm::vec3(0.0f);
    }
    float bone(const char* a, const char* b) const { return glm::length(joint(a) - joint(b)); }
};

Shape shaped(const char* name = nullptr, float value = 0.0f) {
    GnmBodyParams p;
    if (name) {
        p.sliders.assign(size_t(slider(name)) + 1, 0.0f);
        p.sliders.back() = value;
    }
    Shape s;
    evaluateGnmBody(*gnmBodyModel(), p, s.v, s.j);
    return s;
}

} // namespace

TEST(gnm_body_model_parses) {
    std::string error;
    const GnmBodyModel* m = gnmBodyModel(&error);
    CHECK(m != nullptr);
    if (!m) {
        std::printf("  %s\n", error.c_str());
        return;
    }
    CHECK(m->parts.size() == size_t(5));
    CHECK(m->parts[0].name == "Body" && m->parts[1].name == "Left Eye" && m->parts[2].name == "Right Eye");
    CHECK(m->parts[3].name == "Teeth" && m->parts[4].name == "Tongue");
    CHECK(m->joints.size() == size_t(64));
    CHECK(m->components.size() == size_t(kGnmBodyPlainSliders + kGnmBodyShapeSliders + kGnmBodyFaceSliders));
    for (int i = 0; i < kGnmBodyPlainSliders && i < int(m->components.size()); ++i)
        CHECK(m->components[size_t(i)].name == kGnmBodySliderNames[size_t(i)]);
    // The expression data is the head's: every vertex it moves points at a head vertex.
    const size_t headVertices = gnmHeadModel()->vertexCount();
    size_t mapped = 0;
    for (uint16_t h : m->headVertex) {
        CHECK(h == 0xFFFF || h < headVertices);
        mapped += h != 0xFFFF;
    }
    CHECK(mapped > 5000);
}

TEST(gnm_body_evaluator_matches_the_reference) {
    const GnmBodyModel* m = gnmBodyModel();
    CHECK(m != nullptr);
    if (!m) return;
    const std::vector<RefSet> sets = readReference();
    CHECK(sets.size() == size_t(4));
    for (const RefSet& s : sets) {
        CHECK(s.sliders.size() == m->components.size());
        CHECK(s.vertices.size() > 50 && s.joints.size() == size_t(64));
        GnmBodyParams p;
        p.sliders = s.sliders;
        std::vector<glm::vec3> out, joints;
        evaluateGnmBody(*m, p, out, joints);
        float worst = 0.0f, worstJoint = 0.0f;
        for (const auto& [v, want] : s.vertices)
            if (v < out.size()) worst = std::max(worst, glm::length(out[v] - want));
        for (const auto& [j, want] : s.joints)
            if (j < joints.size()) worstJoint = std::max(worstJoint, glm::length(joints[j] - want));
        CHECK(worst <= s.tolerance);
        CHECK(worstJoint < 0.05f); // centimetres (joints are stored as floats)
        if (worst > s.tolerance) std::printf("  off by %g cm (tolerance %g)\n", double(worst), double(s.tolerance));
    }
    CHECK(sets[1].vertices[40].second != sets[0].vertices[40].second);
}

TEST(gnm_body_topology_symmetry_uvs_and_size) {
    Document d;
    std::string error;
    CHECK(newGnmBody(d, {}, 0, error));
    CHECK(d.partCount() == 5);
    CHECK(isGnmBodyScene(d));
    glm::vec3 lo(1e9f), hi(-1e9f);
    float uLo = 1e9f, uHi = -1e9f;
    for (int i = 0; i < d.partCount(); ++i) {
        const Mesh& m = d.partMesh(i);
        CHECK(m.hasUvs());
        CHECK(skinFits(m));
        CHECK(m.quadCount() * 2 == m.triangleCount()); // all quads
        BoundaryInfo info;
        CHECK(boundaryLoops(m, &info).empty()); // closed
        CHECK(info.openEdges == 0 && info.nonManifoldEdges == 0);
        std::map<std::pair<uint32_t, uint32_t>, int> directed;
        for (const glm::uvec3& t : m.triangles)
            for (int k = 0; k < 3; ++k) ++directed[{t[k], t[(k + 1) % 3]}];
        int flipped = 0;
        for (const auto& [e, n] : directed) flipped += n != 1 || !directed.count({e.second, e.first});
        CHECK(flipped == 0);
        for (const glm::vec3& p : m.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
        for (const glm::vec2& uv : m.uvs) uLo = std::min(uLo, uv.x), uHi = std::max(uHi, uv.x);
    }
    CHECK(uLo >= 0.0f && uLo < 1.0f && uHi > 6.0f && uHi <= 7.0f); // UDIM 1001..1007
    CHECK(std::abs(lo.y) < 0.5f);                       // standing on the ground
    CHECK(std::abs(lo.x + hi.x) < 1e-2f);               // centred in X
    CHECK(hi.y - lo.y > 165.0f && hi.y - lo.y < 176.0f); // life size, in centimetres
    const GnmBodyModel& model = *gnmBodyModel();
    std::vector<float> sliders(model.components.size());
    for (size_t i = 0; i < sliders.size(); ++i) sliders[i] = (i % 2 ? -1.0f : 1.0f) * float(1 + i % 3) * 0.6f;
    GnmBodyParams p;
    p.sliders = sliders;
    p.expression = "Smile";
    std::vector<glm::vec3> out, joints;
    evaluateGnmBody(model, p, out, joints);
    float asym = 0.0f;
    for (size_t v = 0; v < out.size(); ++v) {
        const glm::vec3 b = out[model.mirror[v]];
        asym = std::max(asym, glm::length(out[v] - glm::vec3(-b.x, b.y, b.z)));
    }
    CHECK(asym < 0.25f); // centimetres (int8 rounding over 36 sliders)
    if (asym >= 0.25f) std::printf("  asymmetry %g cm\n", double(asym));
}

// Each plain slider changes what its name says, in the direction it says, and keeps the height unless it is a length.
TEST(gnm_body_sliders_do_what_they_say) {
    const Shape base = shaped();
    CHECK(shaped("Height", 2.0f).height() > base.height() + 10.0f);
    CHECK(shaped("Height", -2.0f).height() < base.height() - 10.0f);
    for (const char* n : {"Build", "Shoulders", "Hips", "Limb Length", "Head Size", "Hands", "Waist", "Arm Length",
                          "Leg Length", "Neck Length", "Feet"}) {
        const float off = std::abs(shaped(n, 2.0f).height() - base.height());
        CHECK(off < 2.5f);
        if (off >= 2.5f) std::printf("  %s changes the height by %g cm\n", n, double(off));
    }
    const auto shoulders = [](const Shape& s) { return s.bone("left_arm", "right_arm"); };
    CHECK(shoulders(shaped("Shoulders", 2.0f)) > shoulders(shaped("Shoulders", -2.0f)) + 2.0f);
    const auto arm = [](const Shape& s) { return s.bone("left_arm", "left_elbow") + s.bone("left_elbow", "left_hand"); };
    const auto leg = [](const Shape& s) { return s.bone("left_leg", "left_knee") + s.bone("left_knee", "left_foot"); };
    CHECK(arm(shaped("Arm Length", 2.0f)) > arm(base) + 2.0f);
    CHECK(leg(shaped("Leg Length", 2.0f)) > leg(base) + 2.0f);
    CHECK(arm(shaped("Limb Length", 2.0f)) > arm(base) + 1.0f && leg(shaped("Limb Length", 2.0f)) > leg(base) + 1.0f);
    CHECK(shaped("Neck Length", 2.0f).bone("neck", "head") > base.bone("neck", "head") + 0.5f);
    // Girths and sizes, on the mesh: the mean distance of a part's vertices from a joint it moves with.
    const GnmBodyModel& m = *gnmBodyModel();
    const auto around = [&](const Shape& s, const char* joint) {
        uint16_t j = 0;
        for (size_t i = 0; i < m.joints.size(); ++i)
            if (m.joints[i].name == joint) j = uint16_t(i);
        float sum = 0.0f;
        int n = 0;
        for (size_t v = 0; v < m.parts[0].vertexCount; ++v)
            if (m.skin.joints[v].x == j && m.skin.weights[v].x > 0.8f) sum += glm::length(s.v[v] - s.j[j]), ++n;
        return n ? sum / float(n) : 0.0f;
    };
    CHECK(around(shaped("Head Size", 2.0f), "head") > around(base, "head") * 1.03f);
    CHECK(around(shaped("Hands", 2.0f), "left_hand") > around(base, "left_hand") * 1.02f);
    CHECK(around(shaped("Build", 2.0f), "spine_1") > around(base, "spine_1") * 1.03f);
    CHECK(around(shaped("Hips", 2.0f), "hips") > around(base, "hips") * 1.02f);
    CHECK(around(shaped("Waist", 2.0f), "spine_1") > around(base, "spine_1") * 1.02f);
    // The sliders stop at +-kGnmBodyLimit.
    CHECK(shaped("Height", 9.0f).v == shaped("Height", kGnmBodyLimit).v);
}

TEST(gnm_body_poses) {
    Document d;
    std::string error;
    const auto joint = [&](const char* name) {
        const Mesh& m = d.partMesh(0);
        const Skeleton& s = *m.skin->skeleton;
        const auto world = jointTransforms(s, m.skin->pose);
        const int j = s.find(name);
        CHECK(j >= 0);
        return glm::vec3(world[size_t(std::max(j, 0))][3]);
    };
    GnmBodyParams p;
    CHECK(newGnmBody(d, p, 0, error));
    const std::vector<glm::vec3> aPose = d.partMesh(0).positions;
    CHECK(d.partMesh(0).skin->atBind());
    p.pose = "T-Pose";
    CHECK(setGnmBodyShape(d, p));
    for (const char* side : {"left", "right"}) {
        const glm::vec3 arm = joint((std::string(side) + "_arm").c_str()), hand = joint((std::string(side) + "_hand").c_str());
        CHECK(std::abs(hand.y - arm.y) < 0.5f && std::abs(hand.x - arm.x) > 40.0f);
    }
    CHECK(d.partMesh(0).positions != aPose);
    p.pose = "Relaxed";
    CHECK(setGnmBodyShape(d, p));
    CHECK(joint("left_hand").y < joint("left_elbow").y - 15.0f);
    CHECK(joint("left_hand").x < joint("left_arm").x + 18.0f);
    CHECK(joint("left_hand").x > joint("left_arm").x); // beside the body, not through it
    // Back to the A-Pose is the model's own shape again, exactly.
    p.pose = "A-Pose";
    CHECK(setGnmBodyShape(d, p));
    CHECK(d.partMesh(0).positions == aPose);
    p.pose = "Lotus";
    CHECK(!newGnmBody(d, p, 0, error));
    CHECK(!error.empty());
}

// The hidden twist helpers: a forearm or upper arm turned about its own bone keeps its girth, where the 64 joints
// alone would pinch it (no helper joint appears in the skeleton), and a saved project keeps them.
TEST(gnm_body_twisted_limbs_keep_their_girth) {
    Document d;
    std::string error;
    CHECK(newGnmBody(d, {}, 0, error));
    const Mesh& body = d.partMesh(0);
    const Skeleton& s = *body.skin->skeleton;
    CHECK(s.joints.size() == size_t(64) && s.twists.size() > 20);
    const std::vector<glm::vec3> rest = body.positions;
    Skeleton plain = s; // the same rig, its helpers not turning
    for (SkelTwist& t : plain.twists) t.scale = 0.0f;
    const auto posed = [&](const Skeleton& skel, const std::vector<glm::quat>& pose) {
        const std::vector<glm::mat4> k = skinMatrices(skel, pose);
        std::vector<glm::vec3> out(rest.size());
        for (size_t v = 0; v < rest.size(); ++v) {
            glm::vec3 p(0.0f);
            for (int i = 0; i < 4; ++i)
                p += body.skin->weights->weights[v][i] * glm::vec3(k[body.skin->weights->joints[v][i]] * glm::vec4(rest[v], 1.0f));
            out[v] = p;
        }
        return out;
    };
    // `turn` is the joint turned about the bone `from`-`to`; the ring is `lo`..`hi` of the way along that bone.
    const auto check = [&](const char* turn, const char* from, const char* to, float lo, float hi, float degrees) {
        const glm::vec3 a = glm::vec3(s.joints[size_t(s.find(from))].bind[3]);
        const glm::vec3 b = glm::vec3(s.joints[size_t(s.find(to))].bind[3]);
        const glm::vec3 axis = glm::normalize(b - a);
        std::vector<glm::quat> pose(s.joints.size(), glm::quat(1, 0, 0, 0));
        pose[size_t(s.find(turn))] = glm::angleAxis(glm::radians(degrees), axis);
        std::vector<size_t> ring;
        for (size_t v = 0; v < rest.size(); ++v) {
            const float along = glm::dot(rest[v] - a, axis) / glm::length(b - a);
            const float off = glm::length(glm::cross(rest[v] - a, axis));
            if (along > lo && along < hi && off < 8.0f && rest[v].x > 10.0f) ring.push_back(v);
        }
        CHECK(ring.size() > 40);
        // The narrowest the limb gets: the mean radius of thin slices against the same slices at rest.
        const auto pinch = [&](const std::vector<glm::vec3>& now) {
            float worst = 1.0f;
            for (int slice = 0; slice < 8; ++slice) {
                float before = 0.0f, after = 0.0f;
                for (size_t v : ring) {
                    const float t = (glm::dot(rest[v] - a, axis) / glm::length(b - a) - lo) / (hi - lo);
                    if (int(t * 8.0f) != slice) continue;
                    before += glm::length(glm::cross(rest[v] - a, axis));
                    after += glm::length(glm::cross(now[v] - a, axis));
                }
                if (before > 0.0f) worst = std::min(worst, after / before);
            }
            return worst;
        };
        const float with = pinch(posed(s, pose)), without = pinch(posed(plain, pose));
        std::printf("  %s turned %g degrees: narrowest %.0f%% with helpers, %.0f%% without\n", turn, double(degrees),
                    double(with * 100.0f), double(without * 100.0f));
        CHECK(with > 0.85f);
        CHECK(with > without + 0.08f);
        // The app's own pose step moves the mesh the same way.
        std::string message;
        CHECK(setSkeletonPose(d, pose, "twist", message));
        const std::vector<glm::vec3> want = posed(s, pose);
        float off = 0.0f;
        for (size_t v = 0; v < rest.size(); ++v) off = std::max(off, glm::length(d.partMesh(0).positions[v] - want[v]));
        CHECK(off < 0.01f);
        CHECK(setSkeletonPose(d, std::vector<glm::quat>(s.joints.size(), glm::quat(1, 0, 0, 0)), "rest", message));
    };
    check("left_hand", "left_elbow", "left_hand", 0.7f, 1.1f, 140.0f); // the wrist
    check("left_arm", "left_arm", "left_elbow", 0.1f, 0.6f, 100.0f);

    const std::string path = "gnm_body_twists.sfproj";
    CHECK(saveProject(path, d, error));
    Document back;
    CHECK(loadProject(path, back, error));
    CHECK(skinFits(back.partMesh(0)));
    CHECK(back.partMesh(0).skin->skeleton->twists.size() == s.twists.size());
    std::remove(path.c_str());
}

TEST(gnm_body_reshape_until_sculpted_and_posable_after) {
    Document d;
    std::string error;
    CHECK(newGnmBody(d, {}, 0, error));
    const std::vector<glm::vec3> before = d.partMesh(0).positions;
    const uint64_t hash = gnmBodySceneHash(d);
    GnmBodyParams p;
    p.sliders = {1.5f, -1.0f, 1.0f};
    p.pose = "Relaxed";
    p.expression = "Smile";
    const auto start = std::chrono::steady_clock::now();
    CHECK(setGnmBodyShape(d, p));
    std::printf("  one slider step: %.1f ms\n",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    CHECK(gnmBodySceneHash(d) != hash);
    Document fresh;
    CHECK(newGnmBody(fresh, p, 0, error));
    for (int i = 0; i < 5; ++i) CHECK(fresh.partMesh(i).positions == d.partMesh(i).positions);
    CHECK(setGnmBodyShape(d, {}));
    CHECK(d.partMesh(0).positions == before);
    CHECK(gnmBodySceneHash(d) == hash);
    // A stroke changes the hash (the panel then leaves the sculpt alone).
    d.partMesh(0).positions[100].x += 0.5f;
    CHECK(gnmBodySceneHash(d) != hash);
    // Divided: a sculpt, the sliders leave it alone, and the skeleton still poses it.
    CHECK(newGnmBody(d, {}, 1, error));
    CHECK(!isGnmBodyScene(d));
    CHECK(!setGnmBodyShape(d, p));
    CHECK(skinFits(d.partMesh(0)));
    CHECK(skeletonParts(d).size() == size_t(5));
}

TEST(gnm_body_commands) {
    CommandRegistry reg;
    Document d;
    CommandResult r = reg.execute(d, "new_parametric_body", {{"seed", 7.0}});
    CHECK(r.ok);
    CHECK(d.path.empty());
    const std::vector<glm::vec3> seeded = d.partMesh(0).positions;
    r = reg.execute(d, "new_parametric_body", {{"seed", 7.0}});
    CHECK(d.partMesh(0).positions == seeded); // deterministic
    CHECK(reg.execute(d, "parametric_body_shape", {{"shape", std::string("1, -1 0.5")}, {"pose", std::string("T-Pose")}}).ok);
    CHECK(d.partMesh(0).positions != seeded);
    CHECK(reg.execute(d, "parametric_body_shape", {{"expression", std::string("Smile")}}).ok);
    CHECK(!reg.execute(d, "parametric_body_shape", {{"expression", std::string("Grin")}}).ok);
    CHECK(!reg.execute(d, "parametric_body_shape", {{"pose", std::string("Lotus")}}).ok);
    CHECK(!reg.execute(d, "parametric_body_shape", {{"shape", std::string("tall")}}).ok);
    r = reg.execute(d, "new_parametric_body", {{"levels", 1.0}});
    CHECK(r.ok);
    CHECK(subdivLevelCount(d.partMesh(0)) == 2);
    CHECK(!reg.execute(d, "parametric_body_shape", {{"shape", std::string("1")}}).ok);
}

TEST(gnm_body_refuses_damaged_data) {
    GnmBodyModel m;
    std::string error;
    const uint8_t junk[] = {0x78, 0x9c, 1, 2, 3, 4, 5, 6};
    CHECK(!parseGnmBody(junk, sizeof junk, m, error));
    CHECK(!error.empty());
    CHECK(!parseGnmBody(nullptr, 0, m, error));
}

// A saved project reopens with the sliders where they were and still live; once sculpted or posed, it does not.
TEST(gnm_body_sliders_survive_a_reopen) {
    Document d;
    std::string error;
    CHECK(newGnmBody(d, {}, 0, error));
    GnmBodyParams p;
    p.sliders = {1.25f, -0.5f, 0.75f};
    p.pose = "Relaxed";
    CHECK(setGnmBodyShape(d, p));
    const float height = d.parametricBody->heightCm;
    const std::string path = "gnm_body_reopen.sfproj";
    CHECK(saveProject(path, d, error));
    Document back;
    CHECK(loadProject(path, back, error));
    CHECK(gnmBodySlidersLive(back));
    CHECK(back.parametricBody->params.pose == "Relaxed" && back.parametricBody->params.sliders[0] == 1.25f);
    CHECK(std::abs(back.parametricBody->heightCm - height) < 0.01f);
    // The first slider after reopening changes that body, not the average one.
    GnmBodyParams next = back.parametricBody->params;
    CHECK(setGnmBodyShape(back, next));
    CHECK(glm::length(back.partMesh(0).positions[100] - d.partMesh(0).positions[100]) < 0.01f);
    // The Height readout: one slider step is this many centimetres.
    next.sliders[0] -= 1.0f; // (1.25 up would pass the slider's end)
    CHECK(setGnmBodyShape(back, next));
    CHECK(std::abs(height - back.parametricBody->heightCm - gnmBodyHeightPerStep()) < 1.0f);
    // Sculpted: the sliders are gone, in this scene and in the saved file.
    back.partMesh(0).positions[100].x += 3.0f;
    CHECK(!gnmBodySlidersLive(back));
    CHECK(!setGnmBodyShape(back, next));
    CHECK(saveProject(path, back, error));
    Document sculpted;
    CHECK(loadProject(path, sculpted, error));
    CHECK(!sculpted.parametricBody);
    std::remove(path.c_str());
}

// Random Body, 50 seeds: finite, a believable height, standing on the same floor, mirrored, and no patch of skin
// stretched or crushed the way a broken mix would.
TEST(gnm_body_random_bodies_are_plausible) {
    const GnmBodyModel& m = *gnmBodyModel();
    std::vector<glm::vec3> base, joints;
    evaluateGnmBody(m, {}, base, joints);
    const auto lowest = [](const std::vector<glm::vec3>& v) {
        float y = v[0].y;
        for (const glm::vec3& p : v) y = std::min(y, p.y);
        return y;
    };
    float minHeight = 1e9f, maxHeight = 0.0f, floorOff = 0.0f, squash = 1.0f, stretch = 1.0f, asym = 0.0f;
    int broken = 0;
    for (uint32_t seed = 1; seed <= 50; ++seed) {
        std::vector<glm::vec3> v;
        evaluateGnmBody(m, randomGnmBodyParams(seed), v, joints);
        float top = -1e9f;
        for (size_t i = 0; i < v.size(); ++i) {
            if (!std::isfinite(v[i].x + v[i].y + v[i].z)) ++broken;
            top = std::max(top, v[i].y);
            const glm::vec3 other = v[m.mirror[i]];
            asym = std::max(asym, glm::length(v[i] - glm::vec3(-other.x, other.y, other.z)));
        }
        const float height = top - lowest(v);
        minHeight = std::min(minHeight, height);
        maxHeight = std::max(maxHeight, height);
        floorOff = std::max(floorOff, std::abs(lowest(v) - lowest(base)));
        const GnmPart& skin = m.parts[0];
        for (uint32_t q = skin.firstQuad; q < skin.firstQuad + skin.quadCount; ++q)
            for (int c = 0; c < 4; ++c) {
                const uint32_t a = m.quads[q][c], b = m.quads[q][(c + 1) % 4];
                const float before = glm::length(base[a] - base[b]);
                if (before < 0.5f) continue; // (lids and lips: millimetre edges)
                const float ratio = glm::length(v[a] - v[b]) / before;
                squash = std::min(squash, ratio);
                stretch = std::max(stretch, ratio);
            }
    }
    std::printf("  50 seeds: %.0f to %.0f cm, floor moves %.1f cm, edges %.2f to %.2f of the average, asymmetry %.2f cm\n",
                double(minHeight), double(maxHeight), double(floorOff), double(squash), double(stretch), double(asym));
    CHECK(broken == 0);
    CHECK(minHeight > 140.0f && maxHeight < 210.0f);
    CHECK(floorOff < 5.0f);
    CHECK(squash > 0.3f && stretch < 2.5f); // (50 good seeds: 0.34 to 2.07)
    CHECK(asym < 0.25f);
}
