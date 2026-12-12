// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Skeleton and Pose (core/Skeleton.h): UsdSkel import (io/UsdIO.cpp) of a hand-written rig and of an open CC-BY rig
// (tests/data/CREDITS.md), weights normalised, the bind pose round trip, FK turning only a joint's branch, X symmetry by
// joint name, undo, Apply as a new Part, pose presets, projects, and malformed rigs skipped without losing the mesh.
#include "GeomInvariants.h"
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Json.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Skeleton.h"
#include "core/UndoBatch.h"
#include "io/UsdIO.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>

using namespace sf;

namespace {

const CommandRegistry& registry() {
    static CommandRegistry r;
    return r;
}

CommandResult run(Document& d, const std::string& name, const Args& a = {}) { return registry().execute(d, name, a); }

std::string readText(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

std::string writeTemp(const char* name, const std::string& text) {
    const std::string p = sf::test::tempPath(name);
    std::ofstream(p, std::ios::binary) << text;
    return p;
}

bool loadObjects(const std::string& path, std::vector<MeshObject>& objects, std::string* warnings = nullptr) {
    SplatCloud splats;
    std::string err, w;
    const bool ok = loadUsd(path, objects, splats, err, &w);
    if (warnings) *warnings = w;
    return ok;
}

Document loadDoc(const std::string& path) {
    std::vector<MeshObject> objects;
    std::string warnings;
    if (!loadObjects(path, objects, &warnings) || objects.empty()) return makeDoc(makeIcosphere(1, 1.0f));
    Document d = makeDoc(std::move(objects[0].mesh));
    d.parts[0].name = objects[0].name;
    for (size_t i = 1; i < objects.size(); ++i) d.addPart(std::move(objects[i].mesh), objects[i].name, false);
    return d;
}

const std::string kMinimal = SF_TEST_DATA_DIR "/usdskel_minimal.usda";
const std::string kFigure = SF_TEST_DATA_DIR "/rigged_figure.usda";

template <class V> bool sameBits(const std::vector<V>& a, const std::vector<V>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(V)) == 0);
}

// The vertex nearest `p`.
uint32_t nearest(const Mesh& m, const glm::vec3& p) {
    uint32_t best = 0;
    for (uint32_t v = 1; v < m.vertexCount(); ++v)
        if (glm::distance(m.positions[v], p) < glm::distance(m.positions[best], p)) best = v;
    return best;
}

// The minimal rig with `text` swapped in for `from` (malformed variants).
std::string minimalWith(const std::string& from, const std::string& to) {
    std::string t = readText(kMinimal);
    const size_t at = t.find(from);
    if (at != std::string::npos) t.replace(at, from.size(), to);
    return t;
}

} // namespace

TEST(skeleton_minimal_rig_imports) {
    std::vector<MeshObject> objects;
    std::string warnings;
    CHECK(loadObjects(kMinimal, objects, &warnings));
    CHECK(objects.size() == 1);
    CHECK(warnings.empty());
    const Mesh& m = objects[0].mesh;
    CHECK(m.vertexCount() == 8);
    CHECK(skinFits(m));
    const Skeleton& s = *m.skin->skeleton;
    CHECK(s.joints.size() == 3);
    CHECK(s.joints[0].parent == -1 && s.joints[1].parent == 0 && s.joints[2].parent == 1);
    CHECK(s.joints[2].name == "Hand" && s.joints[2].path == "Root/Elbow/Hand");
    CHECK(glm::distance(glm::vec3(s.joints[1].bind[3]), glm::vec3(1, 0, 0)) < 1e-6f);
    // Weights normalised, at most kSkinInfluences, the file's split kept.
    for (size_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec4 w = m.skin->weights->weights[v];
        CHECK(std::abs(w.x + w.y + w.z + w.w - 1.0f) < 1e-6f);
        CHECK(w.x >= w.y && w.y >= w.z && w.z >= w.w && w.w >= 0.0f);
    }
    const uint32_t mid = nearest(m, {2, -0.1f, 0});
    CHECK(m.skin->weights->joints[mid].x == 2 && std::abs(m.skin->weights->weights[mid].x - 0.75f) < 1e-6f);
    CHECK(m.skin->atBind());
}

TEST(skeleton_weights_pack_and_normalise) {
    SkinWeights w;
    // Vertex 0: five influences, a negative and a NaN; vertex 1: all zero (rigid to the fallback).
    const std::vector<int> j = {0, 1, 2, 3, 4, 5, 1, 2, 3, 4, 5, 0};
    const std::vector<float> wt = {0.1f, 0.4f, -1.0f, std::nanf(""), 0.3f, 0.2f, 0, 0, 0, 0, 0, 0};
    packInfluences(j, wt, 6, 2, 0, w);
    CHECK(w.joints.size() == 2);
    CHECK(w.joints[0] == glm::u16vec4(1, 4, 5, 0));
    CHECK(std::abs(w.weights[0].x - 0.4f / 1.0f) < 1e-6f && std::abs(w.weights[0].w - 0.1f) < 1e-6f);
    CHECK(std::abs(w.weights[0].x + w.weights[0].y + w.weights[0].z + w.weights[0].w - 1.0f) < 1e-6f);
    CHECK(w.joints[1].x == 0 && w.weights[1] == glm::vec4(1, 0, 0, 0));
}

TEST(skeleton_bind_pose_round_trip_is_identical) {
    Document d = loadDoc(kMinimal);
    const std::vector<glm::vec3> before = d.mesh.positions;
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,90")}}).ok);
    CHECK(!sameBits(d.mesh.positions, before));
    CHECK(!d.mesh.skin->atBind());
    CHECK(run(d, "skeleton_reset").ok);
    CHECK(sameBits(d.mesh.positions, before)); // exactly, not nearly
    CHECK(d.mesh.skin->atBind());
    // And by undo.
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Root")}, {"rotate", std::string("30,0,0")}}).ok);
    CHECK(undoStepOrBatch(d));
    CHECK(sameBits(d.mesh.positions, before));
    CHECK(d.mesh.skin->atBind());
    CHECK(redoStepOrBatch(d));
    CHECK(!sameBits(d.mesh.positions, before));
}

TEST(skeleton_fk_turns_only_the_branch) {
    Document d = loadDoc(kMinimal);
    const Mesh before = d.mesh;
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,90")}}).ok);
    const Mesh& m = d.mesh;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        const glm::vec3 p = before.positions[v];
        if (p.x < 0.5f) CHECK(m.positions[v] == p); // weighted to Root only: still
    }
    // The tip (all Hand) turns 90 degrees about the elbow at x = 1: (3, -0.1) -> (1.1, 2).
    const uint32_t tip = nearest(before, {3, -0.1f, 0});
    CHECK(glm::distance(m.positions[tip], glm::vec3(1.1f, 2.0f, 0.0f)) < 1e-5f);
    // Turning the Hand moves only what the Hand weights.
    Document e = loadDoc(kMinimal);
    CHECK(run(e, "skeleton_pose", {{"joint", std::string("Hand")}, {"rotate", std::string("0,0,45")}}).ok);
    for (uint32_t v = 0; v < e.mesh.vertexCount(); ++v) {
        const glm::u16vec4 j = e.mesh.skin->weights->joints[v];
        const glm::vec4 w = e.mesh.skin->weights->weights[v];
        const bool hand = (j.x == 2 && w.x > 0) || (j.y == 2 && w.y > 0);
        if (!hand) CHECK(e.mesh.positions[v] == before.positions[v]);
        else CHECK(e.mesh.positions[v] != before.positions[v]);
    }
    // The joints follow: the Hand joint moved with the Elbow's turn.
    const std::vector<glm::mat4> w = jointTransforms(*m.skin->skeleton, m.skin->pose);
    CHECK(glm::distance(glm::vec3(w[2][3]), glm::vec3(1, 1, 0)) < 1e-5f);
}

TEST(skeleton_rest_pose_from_the_file) {
    // A rig whose Hand rests turned 90 degrees about Z (its restTransforms differ from its bind): it opens at that rest
    // pose, as UsdSkel shows it; Reset pose goes to the bind pose, Rest pose back.
    const std::string bindRest = "((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (1, 0, 0, 1))]\n    }";
    Document d = loadDoc(writeTemp("sf_skel_rest.usda", minimalWith(bindRest, "((0, 1, 0, 0), (-1, 0, 0, 0), (0, 0, 1, 0), (1, 0, 0, 1))]\n    }")));
    CHECK(skinFits(d.mesh));
    CHECK(!d.mesh.skin->atBind());
    auto handAxis = [&] {
        const std::vector<glm::mat4> w = jointTransforms(*d.mesh.skin->skeleton, d.mesh.skin->pose);
        return glm::vec3(w[2][0]);
    };
    CHECK(glm::distance(handAxis(), glm::vec3(0, 1, 0)) < 1e-5f); // its X axis along Y
    const uint32_t tip = nearest(d.mesh, {2.1f, 1.0f, 0.0f});
    CHECK(glm::distance(d.mesh.positions[tip], glm::vec3(2.1f, 1.0f, 0.0f)) < 1e-5f); // the tip turned up
    const std::vector<glm::vec3> atRest = d.mesh.positions;
    CHECK(run(d, "skeleton_reset").ok);
    CHECK(d.mesh.skin->atBind());
    Document bind = loadDoc(kMinimal);
    CHECK(sameBits(d.mesh.positions, bind.mesh.positions)); // exactly the file's points
    CHECK(run(d, "skeleton_rest").ok);
    for (size_t v = 0; v < atRest.size(); ++v) CHECK(glm::distance(d.mesh.positions[v], atRest[v]) < 1e-5f);
    CHECK(glm::distance(handAxis(), glm::vec3(0, 1, 0)) < 1e-5f);
}

TEST(skeleton_mirror_names) {
    CHECK(mirroredJointName("LeftArm") == "RightArm");
    CHECK(mirroredJointName("mixamorig:RightHand") == "mixamorig:LeftHand");
    CHECK(mirroredJointName("arm_l") == "arm_r");
    CHECK(mirroredJointName("L_arm") == "R_arm");
    CHECK(mirroredJointName("hand.R") == "hand.L");
    CHECK(mirroredJointName("Arm_Left") == "Arm_Right");
    CHECK(mirroredJointName("arm_joint_L_1") == "arm_joint_R_1");
    CHECK(mirroredJointName("Spine").empty());
    CHECK(mirroredJointName("Hips").empty());
    CHECK(mirroredJointName("Clavicle").empty());
}

TEST(skeleton_x_symmetry_poses_both_sides) {
    // A T: Root at the origin, arm_l along +X, arm_r along -X, each with a ribbon of its own.
    std::string t = R"(#usda 1.0
def SkelRoot "T"
{
    def Skeleton "Skel"
    {
        uniform token[] joints = ["Root", "Root/arm_l", "Root/arm_r"]
        uniform matrix4d[] bindTransforms = [((1,0,0,0),(0,1,0,0),(0,0,1,0),(0,0,0,1)), ((1,0,0,0),(0,1,0,0),(0,0,1,0),(0.5,0,0,1)), ((1,0,0,0),(0,1,0,0),(0,0,1,0),(-0.5,0,0,1))]
    }
    def Mesh "Body"
    {
        int[] faceVertexCounts = [4, 4]
        int[] faceVertexIndices = [0, 1, 3, 2, 4, 5, 7, 6]
        point3f[] points = [(0.5,-0.1,0.05), (2,-0.1,0.05), (0.5,0.1,0.05), (2,0.1,0.05), (-2,-0.1,0.05), (-0.5,-0.1,0.05), (-2,0.1,0.05), (-0.5,0.1,0.05)]
        int[] primvars:skel:jointIndices = [1, 1, 1, 1, 2, 2, 2, 2] (elementSize = 1
            interpolation = "vertex")
        float[] primvars:skel:jointWeights = [1, 1, 1, 1, 1, 1, 1, 1] (elementSize = 1
            interpolation = "vertex")
        rel skel:skeleton = </T/Skel>
    }
}
)";
    Document d = loadDoc(writeTemp("sf_skel_t.usda", t));
    CHECK(skinFits(d.mesh));
    const Skeleton& s = *d.mesh.skin->skeleton;
    CHECK(s.mirror[1] == 2 && s.mirror[2] == 1 && s.mirror[0] == -1);
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("arm_l")}, {"rotate", std::string("20,35,50")}, {"symmetry", true}}).ok);
    const Mesh& m = d.mesh;
    size_t pairs = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (m.positions[v].x < 0.0f) continue;
        // Its mirror image (found at the bind pose): posed, the two are mirror images still.
        glm::vec3 bindV(0.0f);
        for (uint32_t u = 0; u < m.vertexCount(); ++u)
            if (u != v && m.skin->weights->joints[u].x == 2) {
                const glm::vec3 a = m.positions[v], b = m.positions[u];
                if (glm::distance(a, glm::vec3(-b.x, b.y, b.z)) < 1e-5f) ++pairs;
                (void)bindV;
            }
    }
    CHECK(pairs == 4);
    // Without symmetry only one side moves.
    Document e = loadDoc(writeTemp("sf_skel_t2.usda", t));
    const std::vector<glm::vec3> before = e.mesh.positions;
    CHECK(run(e, "skeleton_pose", {{"joint", std::string("arm_l")}, {"rotate", std::string("0,0,40")}}).ok);
    for (uint32_t v = 0; v < e.mesh.vertexCount(); ++v)
        if (before[v].x < 0.0f) CHECK(e.mesh.positions[v] == before[v]);
}

TEST(skeleton_open_rig_imports_and_poses) {
    std::vector<MeshObject> objects;
    std::string warnings;
    CHECK(loadObjects(kFigure, objects, &warnings));
    CHECK(warnings.empty());
    CHECK(!objects.empty());
    if (objects.empty()) return;
    const Mesh& m = objects[0].mesh;
    CHECK(skinFits(m));
    if (!skinFits(m)) return;
    const Skeleton& s = *m.skin->skeleton;
    CHECK(s.joints.size() == 19);
    for (size_t j = 0; j < s.joints.size(); ++j) CHECK(s.joints[j].parent < int(j));
    for (const glm::vec4& w : m.skin->weights->weights) CHECK(std::abs(w.x + w.y + w.z + w.w - 1.0f) < 1e-5f);
    const int l = s.find("arm_joint_L_1"), r = s.find("arm_joint_R_1");
    CHECK(l >= 0 && r >= 0 && s.mirror[size_t(l)] == r);
    // It opens at its rest pose (the file turns the root from Z up to Y up): standing, taller than deep.
    CHECK(!m.skin->atBind());
    const AABB box = m.bounds();
    CHECK(box.extent().y > 2.0f * box.extent().z);
    // The bind pose deforms nothing (the skinning matrices are the identity to float precision).
    const std::vector<glm::quat> bindPose(s.joints.size(), glm::quat(1, 0, 0, 0));
    const std::vector<glm::mat4> k = skinMatrices(s, bindPose);
    for (const glm::mat4& x : k)
        for (int c = 0; c < 4; ++c)
            for (int rr = 0; rr < 4; ++rr) CHECK(std::abs(x[c][rr] - (c == rr ? 1.0f : 0.0f)) < 1e-4f);
    Document d = loadDoc(kFigure);
    const std::vector<glm::vec3> before = d.mesh.positions;
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("arm_joint_L_2")}, {"rotate", std::string("0,60,0")}, {"symmetry", true}}).ok);
    size_t moved = 0;
    for (size_t v = 0; v < before.size(); ++v) moved += d.mesh.positions[v] != before[v];
    CHECK(moved > 0 && moved < before.size() / 2);
    CHECK(undoStepOrBatch(d));
    CHECK(sameBits(d.mesh.positions, before));
    CHECK(run(d, "skeleton_reset").ok);
    CHECK(d.mesh.skin->atBind());
}

TEST(skeleton_malformed_rigs_keep_the_mesh) {
    struct Case {
        const char* name;
        std::string text;
        const char* warning; // part of the warning expected
    };
    const std::vector<Case> cases = {
        {"index out of range", minimalWith("[0, 1, 0, 1, 1, 2, 2, 0,", "[0, 1, 0, 1, 1, 7, 2, 0,"), "out of range"},
        {"nan weights", minimalWith("[1, 0, 0.5, 0.5,", "[nan, 0, 0.5, 0.5,"), ""},
        {"no joints", minimalWith("[\"Root\", \"Root/Elbow\", \"Root/Elbow/Hand\"]", "[]"), "no joints"},
        {"parent after child", minimalWith("[\"Root\", \"Root/Elbow\", \"Root/Elbow/Hand\"]", "[\"Root/Elbow\", \"Root\", \"Root/Elbow/Hand\"]"),
         "before its parent"},
        {"twice", minimalWith("[\"Root\", \"Root/Elbow\", \"Root/Elbow/Hand\"]", "[\"Root\", \"Root/Elbow\", \"Root/Elbow\"]"), "listed twice"},
        {"bad path", minimalWith("\"Root/Elbow/Hand\"]", "\"Root//Hand\"]"), "malformed path"},
        {"element size", minimalWith("elementSize = 2\n            interpolation = \"vertex\"\n        )\n        float",
                                     "elementSize = 17\n            interpolation = \"vertex\"\n        )\n        float"),
         "elementSize"},
        {"count", minimalWith("[1, 0, 0.5, 0.5,", "[1, 0, 0.5,"), "need 16 values"},
        {"bind count", minimalWith("uniform matrix4d[] bindTransforms = [((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)), ",
                                   "uniform matrix4d[] bindTransforms = ["),
         "one matrix per joint"},
        {"singular", minimalWith("((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (1, 0, 0, 1)), ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (2, 0, 0, 1))]",
                                 "((0, 0, 0, 0), (0, 0, 0, 0), (0, 0, 0, 0), (1, 0, 0, 1)), ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (inf, 0, 0, 1))]"),
         "identity used"},
        {"dangling skeleton", minimalWith("</Arm/Skeleton>", "</Arm/Nothing>"), ""},
    };
    for (const Case& c : cases) {
        std::vector<MeshObject> objects;
        std::string warnings;
        const bool ok = loadObjects(writeTemp("sf_skel_bad.usda", c.text), objects, &warnings);
        CHECK(ok);
        if (!ok || objects.empty()) {
            std::printf("  case %s failed to import\n", c.name);
            continue;
        }
        CHECK(objects[0].mesh.vertexCount() == 8); // the mesh always comes in
        if (*c.warning) {
            const bool said = warnings.find(c.warning) != std::string::npos;
            if (!said) std::printf("  case %s: warnings \"%s\"\n", c.name, warnings.c_str());
            CHECK(said);
        }
        const Mesh& m = objects[0].mesh;
        if (m.skin) { // whatever came through is in bounds and posable
            CHECK(skinFits(m));
            for (size_t v = 0; v < m.vertexCount(); ++v) {
                const glm::vec4 w = m.skin->weights->weights[v];
                CHECK(std::isfinite(w.x + w.y + w.z + w.w));
                for (int k = 0; k < 4; ++k) CHECK(m.skin->weights->joints[v][k] < m.skin->skeleton->joints.size());
            }
            Document d = makeDoc(objects[0].mesh);
            CHECK(run(d, "skeleton_pose", {{"joint", std::string("Root")}, {"rotate", std::string("10,0,0")}}).ok);
            for (const glm::vec3& p : d.mesh.positions) CHECK(std::isfinite(p.x + p.y + p.z));
        }
    }
    // Out of range and wrong counts leave no skin; NaN weights become 0 (that vertex goes rigid to the root).
    std::vector<MeshObject> objects;
    CHECK(loadObjects(writeTemp("sf_skel_bad2.usda", cases[0].text), objects) && !objects[0].mesh.skin);
    CHECK(loadObjects(writeTemp("sf_skel_bad3.usda", cases[1].text), objects) && objects[0].mesh.skin);
}

TEST(skeleton_apply_as_part_and_remove) {
    Document d = loadDoc(kMinimal);
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,90")}}).ok);
    const std::vector<glm::vec3> posed = d.mesh.positions;
    CHECK(run(d, "skeleton_apply").ok);
    CHECK(d.partCount() == 2);
    CHECK(d.parts[1].name == "Arm posed");
    CHECK(!d.partMesh(1).skin);
    CHECK(sameBits(d.partMesh(1).positions, posed));
    CHECK(d.mesh.skin); // the source keeps its pose
    CHECK(undoStepOrBatch(d));
    CHECK(d.partCount() == 1);
    CHECK(run(d, "skeleton_remove").ok);
    CHECK(!d.mesh.skin && sameBits(d.mesh.positions, posed));
    CHECK(!run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,10")}}).ok);
    CHECK(undoStepOrBatch(d));
    CHECK(skinFits(d.mesh));
}

TEST(skeleton_pose_presets_round_trip) {
    Document d = loadDoc(kMinimal);
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,60")}}).ok);
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Hand")}, {"rotate", std::string("15,0,0")}}).ok);
    const std::vector<glm::vec3> posed = d.mesh.positions;
    const std::vector<glm::quat> pose = d.mesh.skin->pose;
    const std::string path = sf::test::tempPath("sf_pose_preset.json");
    CHECK(run(d, "skeleton_pose_save", {{"path", path}}).ok);
    CHECK(run(d, "skeleton_reset").ok);
    CHECK(run(d, "skeleton_pose_load", {{"path", path}}).ok);
    for (size_t j = 0; j < pose.size(); ++j) CHECK(std::abs(glm::dot(pose[j], d.mesh.skin->pose[j])) > 0.999999f);
    for (size_t v = 0; v < posed.size(); ++v) CHECK(glm::distance(posed[v], d.mesh.positions[v]) < 1e-5f);
    // A preset naming no joint of this skeleton is refused; damaged numbers are skipped.
    Json bad;
    std::string err;
    CHECK(Json::parse(R"({"joints": {"Nope": [1, 0, 0, 0]}})", bad, err));
    std::vector<glm::quat> out;
    CHECK(!poseFromJson(*d.mesh.skin->skeleton, bad, out, err));
    CHECK(Json::parse(R"({"joints": {"Elbow": [1e300, 0, 0, 0], "Hand": [0, 0, 0, 0], "Root": "x"}})", bad, err));
    size_t matched = 9;
    CHECK(poseFromJson(*d.mesh.skin->skeleton, bad, out, err, &matched) || matched == 0);
    CHECK(matched == 0);
}

TEST(skeleton_survives_a_project_round_trip) {
    Document d = loadDoc(kMinimal);
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,70")}}).ok);
    const std::vector<glm::vec3> posed = d.mesh.positions;
    const std::vector<glm::quat> pose = d.mesh.skin->pose;
    const std::string path = sf::test::tempPath("sf_skeleton.sfproj");
    std::string err;
    CHECK(saveProject(path, d, err));
    Document e;
    CHECK(loadProject(path, e, err));
    CHECK(skinFits(e.mesh));
    if (!skinFits(e.mesh)) return;
    CHECK(sameBits(e.mesh.positions, posed));
    CHECK(e.mesh.skin->skeleton->joints.size() == 3 && e.mesh.skin->skeleton->joints[2].path == "Root/Elbow/Hand");
    for (size_t j = 0; j < pose.size(); ++j) CHECK(e.mesh.skin->pose[j] == pose[j]);
    // Reset after loading: back to the bind shape (the rest shape came back from the file).
    CHECK(run(e, "skeleton_reset").ok);
    Document f = loadDoc(kMinimal);
    for (size_t v = 0; v < posed.size(); ++v) CHECK(glm::distance(e.mesh.positions[v], f.mesh.positions[v]) < 1e-6f);
}

TEST(skeleton_sculpting_a_posed_part_is_kept) {
    Document d = loadDoc(kMinimal);
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,90")}}).ok);
    // A "stroke": the tip pushed along +Z while posed.
    const uint32_t tip = nearest(d.mesh, {1.1f, 2.0f, 0.0f});
    d.mesh.positions[tip].z += 0.25f;
    CHECK(run(d, "skeleton_reset").ok);
    // Back at the bind pose the push is still there, turned with the arm (Z is the turn's axis: unchanged).
    Document f = loadDoc(kMinimal);
    const uint32_t bindTip = nearest(f.mesh, {3, -0.1f, 0});
    CHECK(glm::distance(d.mesh.positions[bindTip], f.mesh.positions[bindTip] + glm::vec3(0, 0, 0.25f)) < 1e-5f);
}

// Floor-tier interactivity: one pose change of a ~1M triangle Part (the timing is printed; SF_SKELETON_BENCH=1 runs the
// 1M case, else a 300k one keeps the suite quick).
TEST(skeleton_pose_dense_mesh_timing) {
    const char* env = std::getenv("SF_SKELETON_BENCH");
    const int level = env && *env == '1' ? 8 : 7; // icosphere: 8 -> 1.3M triangles, 7 -> 328k
    Mesh m = makeIcosphere(level, 1.0f);
    // Two joints: the lower half bound to Root, the upper to Top, blended across the middle.
    auto skel = std::make_shared<Skeleton>();
    skel->name = "Bench";
    skel->joints.push_back({"Root", "Root", -1, glm::mat4(1.0f), glm::mat4(1.0f)});
    skel->joints.push_back({"Top", "Root/Top", 0, glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.2f, 0)), glm::mat4(1.0f)});
    skel->finalize();
    std::vector<int> ji;
    std::vector<float> jw;
    for (const glm::vec3& p : m.positions) {
        const float t = std::clamp((p.y + 0.2f) / 0.6f, 0.0f, 1.0f);
        ji.insert(ji.end(), {0, 1});
        jw.insert(jw.end(), {1.0f - t, t});
    }
    auto weights = std::make_shared<SkinWeights>();
    packInfluences(ji, jw, 2, m.vertexCount(), 0, *weights);
    auto rig = std::make_shared<SkinRig>();
    rig->skeleton = skel;
    rig->weights = weights;
    rig->pose.assign(2, glm::quat(1, 0, 0, 0));
    m.skin = rig;
    Document d = makeDoc(std::move(m));
    using Clock = std::chrono::steady_clock;
    PoseSession s;
    const auto t0 = Clock::now();
    CHECK(s.begin(d.mesh, std::vector<int>{1}));
    const auto t1 = Clock::now();
    double worst = 0.0;
    for (int f = 1; f <= 10; ++f) {
        std::vector<glm::quat> pose = s.startPose();
        pose[1] = glm::angleAxis(glm::radians(4.0f * float(f)), glm::vec3(0, 0, 1));
        const auto a = Clock::now();
        s.apply(d.mesh, pose);
        worst = std::max(worst, std::chrono::duration<double, std::milli>(Clock::now() - a).count());
    }
    const auto t2 = Clock::now();
    UndoRecord r = s.finish(d.mesh, d.bvh, "Pose");
    const auto t3 = Clock::now();
    const auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    std::printf("  skeleton pose: %zu triangles, %zu moving vertices: begin %.1f ms, drag frame worst %.1f ms, release %.1f ms\n",
                d.mesh.triangleCount(), r.positions.indices.size(), ms(t0, t1), worst, ms(t2, t3));
    CHECK(!r.empty());
    CHECK(worst < sf::test::timeLimit(1000.0));
}

namespace {

Document icosphereDoc(int level) {
    Mesh sphere = makeIcosphere(level);
    BVH bvh;
    bvh.build(sphere);
    Document d;
    d.setMesh(std::move(sphere), "Sculpt", &bvh);
    return d;
}

// The dense sphere (1.3M triangles) skinned to three joints: Root at the centre holding the middle band, arm_l at x =
// 0.4 holding x > 0.25 and arm_r at x = -0.4 holding x < -0.25, blended smoothly over 0.3 between them.
// `level`: the icosphere's (8 = the shared dense sphere; the levels test takes 7, one Divide of which is the 1.3M triangles).
Document skinnedSphere(int level = 8) {
    Document d = level == 8 ? sf::geom::denseSphere() : icosphereDoc(level);
    auto skel = std::make_shared<Skeleton>();
    skel->name = "Sphere";
    skel->joints.push_back({"Root", "Root", -1, glm::mat4(1.0f), glm::mat4(1.0f)});
    skel->joints.push_back({"arm_l", "Root/arm_l", 0, glm::translate(glm::mat4(1.0f), glm::vec3(0.4f, 0, 0)), glm::mat4(1.0f)});
    skel->joints.push_back({"arm_r", "Root/arm_r", 0, glm::translate(glm::mat4(1.0f), glm::vec3(-0.4f, 0, 0)), glm::mat4(1.0f)});
    skel->finalize();
    std::vector<int> ji;
    std::vector<float> jw;
    for (const glm::vec3& p : d.mesh.positions) {
        const float t = glm::smoothstep(0.1f, 0.4f, std::abs(p.x));
        ji.insert(ji.end(), {0, p.x >= 0.0f ? 1 : 2});
        jw.insert(jw.end(), {1.0f - t, t});
    }
    auto weights = std::make_shared<SkinWeights>();
    packInfluences(ji, jw, 2, d.mesh.vertexCount(), 0, *weights);
    auto rig = std::make_shared<SkinRig>();
    rig->skeleton = skel;
    rig->weights = weights;
    rig->pose.assign(3, glm::quat(1, 0, 0, 0));
    d.mesh.skin = rig;
    return d;
}

} // namespace

// Posing promises (Pose joints): what only the turned joint weights moves rigidly about the joint (distances to it
// kept), what it doesn't weight stays exactly still, nothing folds or turns non-finite in the blend, X symmetry leaves a
// mirror-symmetric mesh mirror-symmetric, and Reset pose is bit-identical.
TEST(skeleton_pose_invariants_dense_sphere) {
    Document d = skinnedSphere();
    const std::vector<glm::vec3> before = d.mesh.positions;
    const std::vector<uint32_t> mirror = sf::geom::mirrorMapX(d.mesh);
    CHECK(sf::geom::symmetryError(d.mesh, mirror) < 1e-6f);
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("arm_l")}, {"rotate", std::string("25,-30,55")}, {"symmetry", true}}).ok);
    const Mesh& m = d.mesh;
    const SkinWeights& w = *m.skin->weights;
    const glm::vec3 joint(0.4f, 0, 0);
    float rigidErr = 0.0f, stillErr = 0.0f;
    size_t rigid = 0, still = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (w.weights[v].x == 1.0f && w.joints[v].x == 1) { // all arm_l: turns about the joint, rigidly
            rigidErr = std::max(rigidErr, std::abs(glm::distance(m.positions[v], joint) - glm::distance(before[v], joint)));
            ++rigid;
        }
        if (w.weights[v] == glm::vec4(1, 0, 0, 0) && w.joints[v].x == 0) { // all Root, nothing else: still
            stillErr = std::max(stillErr, glm::distance(m.positions[v], before[v]));
            ++still;
        }
    }
    const float sym = sf::geom::symmetryError(m, mirror);
    const size_t inverted = sf::geom::invertedFaces(before, m), bad = sf::geom::nonFinite(m);
    std::printf("  pose invariants: %zu rigid (err %.2g), %zu still (err %.2g), symmetry %.2g, inverted %zu, non-finite %zu\n", rigid,
                double(rigidErr), still, double(stillErr), double(sym), inverted, bad);
    CHECK(rigid > 1000 && still > 1000);
    CHECK(rigidErr < 1e-5f);
    CHECK(stillErr == 0.0f);
    CHECK(sym < 1e-5f);
    CHECK(inverted == 0);
    CHECK(bad == 0);
    CHECK(run(d, "skeleton_reset").ok);
    CHECK(sameBits(d.mesh.positions, before));
}

// A subdivision level has other vertices than the weights, so they are carried through the levels' topology (up: a new
// vertex blends its parents' skins; down: a coarse vertex takes its child's): the skeleton works at every level, posed
// or not, undo and redo bring the skin that fits, and Lower, Higher, Divide and Subdivide never lose a joint or a weight.
TEST(skeleton_follows_the_subdivision_levels) {
    Document d = loadDoc(kMinimal);
    const size_t joints = d.mesh.skin->skeleton->joints.size();
    const size_t base = d.mesh.vertexCount();
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,30")}}).ok);
    CHECK(run(d, "subdiv_divide").ok);
    CHECK(d.mesh.vertexCount() > base);
    CHECK(skinFits(d.mesh) && d.mesh.skin->skeleton->joints.size() == joints);
    const SkinWeights& w = *d.mesh.skin->weights;
    for (size_t v = 0; v < d.mesh.vertexCount(); ++v) {
        CHECK(std::abs(w.weights[v].x + w.weights[v].y + w.weights[v].z + w.weights[v].w - 1.0f) < 1e-5f);
        CHECK(w.joints[v].x < joints);
    }
    CHECK(!d.mesh.skin->atBind()); // the pose carried along
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,50")}}).ok);
    CHECK(run(d, "subdiv_lower").ok);
    CHECK(d.mesh.vertexCount() == base && skinFits(d.mesh));
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,20")}}).ok);
    CHECK(run(d, "subdiv_higher").ok);
    CHECK(skinFits(d.mesh) && d.mesh.skin->skeleton->joints.size() == joints);
    // Undo and redo bring the skin that fits each state.
    CHECK(run(d, "undo").ok);
    CHECK(skinFits(d.mesh));
    CHECK(run(d, "redo").ok);
    CHECK(skinFits(d.mesh));
    // Subdivide (Loop, no levels kept): the skeleton and the pose stay, and the vertices at an end of an old edge keep theirs.
    Document e = loadDoc(kMinimal);
    CHECK(run(e, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,30")}}).ok);
    const std::vector<glm::vec3> posedBefore = e.mesh.positions;
    const SkinWeights before = *e.mesh.skin->weights;
    CHECK(run(e, "subdivide").ok);
    CHECK(e.mesh.vertexCount() > posedBefore.size());
    CHECK(skinFits(e.mesh) && e.mesh.skin->skeleton->joints.size() == joints && !e.mesh.skin->atBind());
    for (size_t v = 0; v < before.joints.size(); ++v) CHECK(e.mesh.skin->weights->joints[v] == before.joints[v] && e.mesh.skin->weights->weights[v] == before.weights[v]);
    // The rest shape is the bind pose of the finer mesh: Bind pose puts every vertex where the bind pose has it, and a pose
    // again moves the arm (not the mesh as a whole).
    CHECK(run(e, "skeleton_reset").ok);
    CHECK(e.mesh.skin->atBind());
    CHECK(run(e, "skeleton_pose", {{"joint", std::string("Elbow")}, {"rotate", std::string("0,0,30")}}).ok);
    CHECK(!e.mesh.skin->atBind() && sf::geom::nonFinite(e.mesh) == 0);
    CHECK(run(e, "undo").ok); // the pose
    CHECK(run(e, "undo").ok); // Bind pose
    CHECK(run(e, "undo").ok); // Subdivide
    CHECK(e.mesh.vertexCount() == posedBefore.size() && skinFits(e.mesh));
}

// The posing promises hold on the finer mesh too (a skeleton carried through a level): what only the turned joint weights
// still moves rigidly about the joint, what it doesn't weight stays exactly still, nothing folds or turns non-finite, X
// symmetry keeps a mirror-symmetric mesh mirror-symmetric, and Reset pose is bit-identical, at the new level and back on
// the coarse one.
TEST(skeleton_subdivision_levels_invariant_dense_sphere) {
    Document d = skinnedSphere(7); // (level 8 divided once is 5.2M triangles: 22-35 s on the PC; level 7 divided is the 1.3M of the dense sphere)
    const size_t coarse = d.mesh.vertexCount();
    CHECK(run(d, "subdiv_divide").ok);
    CHECK(d.mesh.vertexCount() > coarse && skinFits(d.mesh));
    const std::vector<glm::vec3> before = d.mesh.positions;
    const std::vector<uint32_t> mirror = sf::geom::mirrorMapX(d.mesh);
    CHECK(sf::geom::symmetryError(d.mesh, mirror) < 1e-4f);
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("arm_l")}, {"rotate", std::string("25,-30,55")}, {"symmetry", true}}).ok);
    const Mesh& m = d.mesh;
    const SkinWeights& w = *m.skin->weights;
    const glm::vec3 joint(0.4f, 0, 0);
    float rigidErr = 0.0f, stillErr = 0.0f;
    size_t rigid = 0, still = 0;
    for (uint32_t v = 0; v < m.vertexCount(); ++v) {
        if (w.weights[v].x > 0.99999f && w.joints[v].x == 1) {
            rigidErr = std::max(rigidErr, std::abs(glm::distance(m.positions[v], joint) - glm::distance(before[v], joint)));
            ++rigid;
        }
        if (w.weights[v].x > 0.99999f && w.joints[v].x == 0) {
            stillErr = std::max(stillErr, glm::distance(m.positions[v], before[v]));
            ++still;
        }
    }
    std::printf("  level invariants: %zu rigid (err %.2g), %zu still (err %.2g), symmetry %.2g\n", rigid, double(rigidErr), still,
                double(stillErr), double(sf::geom::symmetryError(m, mirror)));
    CHECK(rigid > 1000 && still > 1000);
    CHECK(rigidErr < 1e-4f);
    CHECK(stillErr < 1e-4f);
    CHECK(sf::geom::symmetryError(m, mirror) < 1e-4f);
    CHECK(sf::geom::invertedFaces(before, m) == 0);
    CHECK(sf::geom::nonFinite(m) == 0);
    CHECK(run(d, "skeleton_reset").ok);
    CHECK(sameBits(d.mesh.positions, before));
    CHECK(run(d, "subdiv_lower").ok);
    CHECK(d.mesh.vertexCount() == coarse && skinFits(d.mesh));
    CHECK(run(d, "skeleton_pose", {{"joint", std::string("arm_l")}, {"rotate", std::string("25,-30,55")}}).ok);
    CHECK(sf::geom::nonFinite(d.mesh) == 0);
}

// A rig with quads (the open RiggedFigure: Catmull-Clark levels): Divide twice, step down and up, every level keeps all its
// joints and the weights stay normalised; the vertex that stayed has its weights unchanged at every level.
TEST(skeleton_open_rig_follows_the_levels) {
    Document d = loadDoc(kFigure);
    CHECK(d.mesh.skin);
    const size_t joints = d.mesh.skin->skeleton->joints.size();
    const SkinWeights w0 = *d.mesh.skin->weights;
    CHECK(run(d, "subdiv_divide").ok);
    CHECK(run(d, "subdiv_divide").ok);
    CHECK(skinFits(d.mesh) && d.mesh.skin->skeleton->joints.size() == joints);
    for (int level = 0; level < 3; ++level) {
        CHECK(run(d, "subdiv_level", {{"level", double(level + 1)}}).ok);
        CHECK(skinFits(d.mesh));
        CHECK(d.mesh.skin->skeleton->joints.size() == joints);
        for (size_t v = 0; v < d.mesh.vertexCount(); ++v) {
            const glm::vec4& w = d.mesh.skin->weights->weights[v];
            CHECK(std::abs(w.x + w.y + w.z + w.w - 1.0f) < 1e-5f);
        }
    }
    CHECK(run(d, "subdiv_level", {{"level", 1.0}}).ok);
    CHECK(d.mesh.skin->weights->joints.size() == w0.joints.size());
    for (size_t v = 0; v < w0.joints.size(); ++v)
        for (int k = 0; k < 4; ++k) { // (the same weight on each joint, whatever the order of equal weights)
            float got = 0.0f;
            for (int i = 0; i < 4; ++i)
                if (d.mesh.skin->weights->joints[v][i] == w0.joints[v][k]) got += d.mesh.skin->weights->weights[v][i];
            CHECK(w0.weights[v][k] == 0.0f || std::abs(got - w0.weights[v][k]) < 1e-5f);
        }
}

// A face count so large that cursor + count wrapped past the reader's bounds check (found by the sanitizer fuzz of this
// branch): refused, never read out of bounds.
TEST(usd_huge_face_count_is_refused) {
    for (const char* count : {"18446744073709551615", "1e300", "inf", "-5", "nan"}) {
        const std::string text = minimalWith("int[] faceVertexCounts = [4, 4, 4]", std::string("int[] faceVertexCounts = [4, ") + count + ", 4]");
        std::vector<MeshObject> objects;
        loadObjects(writeTemp("sf_usd_huge_count.usda", text), objects); // (read or refused; the sanitizer job checks the reads)
        for (const MeshObject& o : objects)
            for (const glm::uvec3& t : o.mesh.triangles) CHECK(t.x < o.mesh.vertexCount() && t.y < o.mesh.vertexCount() && t.z < o.mesh.vertexCount());
    }
}

// Review fixes: a figure's Parts never drift apart (a Part the turned joint doesn't weight still takes the turn); two
// imports of one character pose on their own; set + symmetry mirrors through the joints' frames.
TEST(skeleton_figure_parts_stay_in_step) {
    // Two copies of the minimal rig in one scene: same skeleton name, different imports.
    Document d = loadDoc(kMinimal);
    std::vector<MeshObject> again;
    CHECK(loadObjects(kMinimal, again));
    d.addPart(std::move(again[0].mesh), "Arm 2", false);
    CHECK(skeletonParts(d).size() == 1); // the other import is another figure
    // One import's two Parts: a ribbon on the Hand only and the whole arm.
    const std::string twoMeshes = minimalWith("        rel skel:skeleton = </Arm/Skeleton>\n    }\n}",
                                              R"(        rel skel:skeleton = </Arm/Skeleton>
    }
    def Mesh "Ring" (
        prepend apiSchemas = ["SkelBindingAPI"]
    )
    {
        int[] faceVertexCounts = [3]
        int[] faceVertexIndices = [0, 1, 2]
        point3f[] points = [(2.5, 0, 0.2), (2.8, 0, 0.2), (2.6, 0.2, 0.2)]
        int[] primvars:skel:jointIndices = [0] (
            elementSize = 1
            interpolation = "constant"
        )
        float[] primvars:skel:jointWeights = [1] (
            elementSize = 1
            interpolation = "constant"
        )
        rel skel:skeleton = </Arm/Skeleton>
    }
})");
    Document e = loadDoc(writeTemp("sf_skel_two.usda", twoMeshes));
    CHECK(e.partCount() == 2);
    CHECK(skeletonParts(e).size() == 2);
    // The Ring is rigid to Root: turning the Hand moves none of its points, yet its skeleton takes the turn.
    CHECK(run(e, "skeleton_pose", {{"joint", std::string("Hand")}, {"rotate", std::string("0,0,40")}}).ok);
    CHECK(e.partMesh(1).skin->pose[2] == e.mesh.skin->pose[2]);
    e.selectPart(1);
    CHECK(run(e, "skeleton_pose", {{"joint", std::string("Root")}, {"rotate", std::string("10,0,0")}}).ok);
    e.selectPart(0);
    for (size_t j = 0; j < 3; ++j) CHECK(e.partMesh(1).skin->pose[j] == e.mesh.skin->pose[j]);
    CHECK(run(e, "skeleton_reset").ok);
    Document f = loadDoc(writeTemp("sf_skel_two2.usda", twoMeshes));
    CHECK(sameBits(e.mesh.positions, f.mesh.positions));
    CHECK(sameBits(e.partMesh(1).positions, f.partMesh(1).positions));
}

TEST(skeleton_set_symmetry_mirrors_through_frames) {
    // arm_r's bind is turned 180 degrees about Y (a mirrored joint orientation): a set turn of arm_l mirrors onto it
    // as the same world mirror image a gizmo drag gives.
    const std::string t = R"(#usda 1.0
def SkelRoot "T"
{
    def Skeleton "Skel"
    {
        uniform token[] joints = ["Root", "Root/arm_l", "Root/arm_r"]
        uniform matrix4d[] bindTransforms = [((1,0,0,0),(0,1,0,0),(0,0,1,0),(0,0,0,1)), ((1,0,0,0),(0,1,0,0),(0,0,1,0),(0.5,0,0,1)), ((-1,0,0,0),(0,1,0,0),(0,0,-1,0),(-0.5,0,0,1))]
    }
    def Mesh "Body"
    {
        int[] faceVertexCounts = [4, 4]
        int[] faceVertexIndices = [0, 1, 3, 2, 4, 5, 7, 6]
        point3f[] points = [(0.5,-0.1,0.05), (2,-0.1,0.05), (0.5,0.1,0.05), (2,0.1,0.05), (-2,-0.1,0.05), (-0.5,-0.1,0.05), (-2,0.1,0.05), (-0.5,0.1,0.05)]
        int[] primvars:skel:jointIndices = [1, 1, 1, 1, 2, 2, 2, 2] (elementSize = 1
            interpolation = "vertex")
        float[] primvars:skel:jointWeights = [1, 1, 1, 1, 1, 1, 1, 1] (elementSize = 1
            interpolation = "vertex")
        rel skel:skeleton = </T/Skel>
    }
}
)";
    for (const bool set : {false, true}) {
        Document d = loadDoc(writeTemp("sf_skel_tf.usda", t));
        CHECK(run(d, "skeleton_pose", {{"joint", std::string("arm_l")}, {"rotate", std::string("20,35,50")}, {"set", set}, {"symmetry", true}}).ok);
        size_t pairs = 0;
        const Mesh& m = d.mesh;
        for (uint32_t v = 0; v < m.vertexCount(); ++v)
            for (uint32_t u = 0; u < m.vertexCount(); ++u)
                if (m.skin->weights->joints[v].x == 1 && m.skin->weights->joints[u].x == 2 &&
                    glm::distance(m.positions[v], glm::vec3(-m.positions[u].x, m.positions[u].y, m.positions[u].z)) < 1e-5f)
                    ++pairs;
        CHECK(pairs == 4);
    }
}

// cto review: skel:joints (inherited by every mesh under the SkelRoot) maps to the skeleton through a hash lookup, so
// a file with the most joints and many meshes imports in moments, and the mapping is right (the list is reversed).
TEST(skeleton_large_joint_order_over_many_meshes) {
    constexpr size_t kJoints = kMaxJoints, kMeshes = 200;
    std::string t = "#usda 1.0\ndef SkelRoot \"Big\"\n{\n    uniform token[] skel:joints = [";
    for (size_t j = kJoints; j-- > 0;) t += "\"j" + std::to_string(j) + (j ? "\", " : "\"");
    t += "]\n    def Skeleton \"Skel\"\n    {\n        uniform token[] joints = [";
    for (size_t j = 0; j < kJoints; ++j) t += "\"j" + std::to_string(j) + (j + 1 < kJoints ? "\", " : "\"");
    t += "]\n        uniform matrix4d[] bindTransforms = [";
    for (size_t j = 0; j < kJoints; ++j) t += std::string("((1,0,0,0),(0,1,0,0),(0,0,1,0),(0,0,0,1))") + (j + 1 < kJoints ? ", " : "");
    t += "]\n    }\n";
    for (size_t m = 0; m < kMeshes; ++m)
        t += "    def Mesh \"M" + std::to_string(m) + "\"\n    {\n        int[] faceVertexCounts = [3]\n        int[] faceVertexIndices = [0, 1, 2]\n"
             "        point3f[] points = [(0,0," + std::to_string(m) + "), (1,0," + std::to_string(m) + "), (0,1," + std::to_string(m) +
             ")]\n        int[] primvars:skel:jointIndices = [0] (\n            elementSize = 1\n            interpolation = \"constant\"\n        )\n"
             "        float[] primvars:skel:jointWeights = [1] (\n            elementSize = 1\n            interpolation = \"constant\"\n        )\n"
             "        rel skel:skeleton = </Big/Skel>\n    }\n";
    t += "}\n";
    const std::string path = writeTemp("sf_skel_big.usda", t);
    std::vector<MeshObject> objects;
    std::string warnings;
    const auto t0 = std::chrono::steady_clock::now();
    CHECK(loadObjects(path, objects, &warnings));
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  %zu joints, %zu meshes: imported in %.2f s\n", kJoints, kMeshes, seconds);
    CHECK(objects.size() == kMeshes);
    CHECK(seconds < sf::test::timeLimit(1.5)); // (the nested scan took 3.3 s here, the lookup 0.17 s)
    for (const MeshObject& o : objects) {
        CHECK(skinFits(o.mesh));
        if (skinFits(o.mesh)) CHECK(o.mesh.skin->weights->joints[0].x == kJoints - 1); // index 0 of the reversed list
    }
}
