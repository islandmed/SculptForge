// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mannequins (src/core/Mannequins.cpp): every figure inserts as a valid, named, mirror-symmetric armature that
// skins watertight; posing turns a branch rigidly (link lengths and the branch's shape kept, the rest untouched)
// and X symmetry mirrors it; poses round-trip through JSON and files and fit the other bodies; commands and undo.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/ForgeSpheres.h"
#include "core/Mannequins.h"
#include "core/Project.h"

#include <cmath>
#include <filesystem>
#include <map>
#include <set>

using namespace sf;
using glm::vec3;

namespace {

const Symmetry kX{true, false, false}, kNone{false, false, false};

bool watertight(const Mesh& m) {
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k) {
            const uint32_t a = t[k], b = t[(k + 1) % 3];
            ++edges[{std::min(a, b), std::max(a, b)}];
        }
    for (const auto& [e, n] : edges)
        if (n != 2) return false;
    return !edges.empty();
}

// Connected pieces of a mesh (by shared vertices).
int pieces(const Mesh& m) {
    std::vector<uint32_t> up(m.positions.size());
    for (uint32_t i = 0; i < up.size(); ++i) up[i] = i;
    auto find = [&](uint32_t a) {
        while (up[a] != a) a = up[a] = up[up[a]];
        return a;
    };
    for (const glm::uvec3& t : m.triangles) up[find(t[1])] = find(t[0]), up[find(t[2])] = find(t[0]);
    std::set<uint32_t> roots;
    for (const glm::uvec3& t : m.triangles) roots.insert(find(t[0]));
    return int(roots.size());
}

float linkLength(const std::vector<ForgeSphere>& s, size_t i) {
    return glm::distance(s[i].center, s[size_t(s[i].parent)].center);
}

const MannequinFigure& fig(const char* id) {
    const MannequinFigure* f = findMannequinFigure(id);
    CHECK(f != nullptr);
    return *f;
}

} // namespace

TEST(mannequins_every_figure_is_a_named_symmetric_armature) {
    CHECK(mannequinFigures().size() == 7);
    for (const MannequinFigure& f : mannequinFigures()) {
        const std::vector<ForgeSphere> s = mannequinRig(f, 2.0f);
        CHECK(forgespheresValidate(s).empty());
        CHECK(s.size() >= 12);
        std::set<std::string> names;
        for (const ForgeSphere& z : s) {
            CHECK(!z.name.empty());
            names.insert(z.name);
        }
        CHECK(names.size() == s.size()); // unique
        // Standing on y = 0, centred, its longest side 2.
        const AABB b = forgesphereBounds(s);
        const vec3 e = b.max - b.min;
        CHECK(std::abs(b.min.y) < 1e-4f);
        CHECK(std::abs(std::max({e.x, e.y, e.z}) - 2.0f) < 1e-4f);
        CHECK(std::abs(b.min.x + b.max.x) < 1e-4f && std::abs(b.min.z + b.max.z) < 1e-4f);
        // Mirror symmetric (the hand is one hand: no sides).
        for (size_t i = 0; i < s.size(); ++i) {
            const int t = mannequinTwin(s, int(i));
            if (f.id == std::string("hand")) continue;
            CHECK(t >= 0);
            CHECK(glm::distance(s[size_t(t)].center, s[i].center * vec3(-1, 1, 1)) < 1e-5f);
            CHECK(std::abs(s[size_t(t)].radius - s[i].radius) < 1e-6f);
        }
        CHECK(mannequinFamily(s) == f.family);
        CHECK(findMannequinFigure(f.id) == &f && findMannequinFigure(f.name) == &f);
    }
    CHECK(findMannequinFigure("body") == &fig("body-neutral"));
    CHECK(findMannequinFigure("Adult Body (Female)") == &fig("body-female"));
    CHECK(findMannequinFigure("nope") == nullptr);
}

TEST(mannequins_proportions_follow_the_canon) {
    // Head height = the figure's height / heads: the crown to the chin.
    struct Want {
        const char* id;
        float heads;
    };
    for (const Want w : {Want{"body-neutral", 7.5f}, Want{"body-male", 7.75f}, Want{"body-female", 7.25f}}) {
        const auto s = mannequinRig(fig(w.id), 1.0f);
        const AABB b = forgesphereBounds(s);
        const float height = b.max.y - b.min.y, head = height / w.heads;
        const ForgeSphere& h = s[size_t(forgesphereNamed(s, "head"))];
        CHECK(std::abs(2.0f * h.radius - head) < 0.12f * head); // the head sphere is about one head tall
        // Knees near a quarter of the height, the crotch near half, the wrists below it.
        const float knee = s[size_t(forgesphereNamed(s, "left_knee"))].center.y / height;
        const float hip = s[size_t(forgesphereNamed(s, "left_hip"))].center.y / height;
        const float wrist = s[size_t(forgesphereNamed(s, "left_wrist"))].center.y / height;
        CHECK(knee > 0.23f && knee < 0.3f);
        CHECK(hip > 0.47f && hip < 0.55f);
        CHECK(wrist < hip);
    }
    // Male shoulders broader than female, female hips wider.
    const auto m = mannequinRig(fig("body-male"), 1.0f), f = mannequinRig(fig("body-female"), 1.0f);
    auto x = [](const std::vector<ForgeSphere>& s, const char* n) { return s[size_t(forgesphereNamed(s, n))].center.x; };
    CHECK(x(m, "left_shoulder") / x(m, "left_hip") > x(f, "left_shoulder") / x(f, "left_hip"));
}

TEST(mannequins_skin_is_watertight_and_one_piece) {
    for (const MannequinFigure& f : mannequinFigures()) {
        const Mesh skin = forgesphereSkin(mannequinRig(f, 2.0f), 160, 2);
        CHECK(skin.triangleCount() > 1000);
        CHECK(watertight(skin));
        CHECK(pieces(skin) == 1);
        if (pieces(skin) != 1) std::printf("  %s: %d pieces\n", f.id, pieces(skin));
    }
}

// The pose promise: turning a joint moves only its branch, rigidly. Every link keeps its length, the branch keeps
// its shape (distances inside it), nothing outside it moves, no radius changes; X symmetry mirrors it exactly.
TEST(mannequins_pose_branch_is_rigid_and_mirrors) {
    const auto rest = mannequinRig(fig("body-neutral"));
    auto s = rest;
    const int elbow = forgesphereNamed(s, "left_elbow"), twin = forgesphereNamed(s, "right_elbow");
    CHECK(mannequinTwin(s, elbow) == twin && mannequinTwin(s, twin) == elbow);
    CHECK(mannequinTwin(s, forgesphereNamed(s, "chest")) == forgesphereNamed(s, "chest"));
    CHECK(forgesphereAim(s, elbow, vec3(1, 0.2f, 0.3f), kX));
    const std::vector<char> branch = forgesphereBranch(rest, elbow), other = forgesphereBranch(rest, twin);
    for (size_t i = 0; i < s.size(); ++i) {
        CHECK(s[i].radius == rest[i].radius);
        if (i > 0) CHECK(std::abs(linkLength(s, i) - linkLength(rest, i)) < 1e-5f);
        if (!branch[i] && !other[i]) CHECK(s[i].center == rest[i].center);
        for (size_t j = 0; j < s.size(); ++j) // the branch keeps its shape
            if (branch[i] && branch[j])
                CHECK(std::abs(glm::distance(s[i].center, s[j].center) - glm::distance(rest[i].center, rest[j].center)) < 1e-5f);
    }
    // The elbow points where asked; its twin the mirrored way; the whole other arm mirrors this one.
    const vec3 d = glm::normalize(s[size_t(elbow)].center - s[size_t(s[size_t(elbow)].parent)].center);
    CHECK(glm::distance(d, glm::normalize(vec3(1, 0.2f, 0.3f))) < 1e-5f);
    for (size_t i = 0; i < s.size(); ++i)
        if (branch[i]) CHECK(glm::distance(s[size_t(mannequinTwin(s, int(i)))].center, s[i].center * vec3(-1, 1, 1)) < 1e-4f);

    // A twist (turn about the link) keeps every length too, and with symmetry mirrors.
    auto t = s;
    const int wrist = forgesphereNamed(t, "left_wrist");
    const vec3 pivot = t[size_t(elbow)].center, axis = t[size_t(wrist)].center - pivot;
    CHECK(forgesphereRotateBranch(t, wrist, pivot, axis, 1.2f, kX));
    for (size_t i = 1; i < t.size(); ++i) CHECK(std::abs(linkLength(t, i) - linkLength(rest, i)) < 1e-5f);
    CHECK(glm::distance(t[size_t(wrist)].center, s[size_t(wrist)].center) < 1e-5f); // on the axis: stays
    const int thumb = forgesphereNamed(t, "left_thumb");
    CHECK(glm::distance(t[size_t(thumb)].center, s[size_t(thumb)].center) > 1e-3f); // off it: turns
    for (size_t i = 0; i < t.size(); ++i)
        CHECK(glm::distance(t[size_t(mannequinTwin(t, int(i)))].center, t[i].center * vec3(-1, 1, 1)) < 1e-4f);
    // Without symmetry the twin stays.
    auto u = s;
    CHECK(forgesphereRotateBranch(u, wrist, pivot, axis, 0.7f, kNone));
    CHECK(u[size_t(forgesphereNamed(u, "right_thumb"))].center == s[size_t(forgesphereNamed(s, "right_thumb"))].center);
    // Bad input leaves the armature alone.
    auto v = s;
    CHECK(!forgesphereAim(v, 0, vec3(1, 0, 0), kX) && !forgesphereAim(v, elbow, vec3(0), kX));
    CHECK(!forgesphereRotateBranch(v, elbow, pivot, vec3(0), 1.0f, kX) && !forgesphereRotateBranch(v, 999, pivot, axis, 1.0f, kX));
    CHECK(!forgesphereRotateBranch(v, elbow, pivot, axis, NAN, kX));
    for (size_t i = 0; i < v.size(); ++i) CHECK(v[i].center == s[i].center);
}

TEST(mannequins_starter_poses) {
    for (const char* name : {"Standing", "A-pose", "T-pose", "Sitting", "Walking"}) {
        const MannequinPose* p = findStarterPose("body", name);
        CHECK(p != nullptr);
        for (const char* id : {"body-neutral", "body-male", "body-female"}) {
            const auto rest = mannequinRig(fig(id));
            auto s = rest;
            CHECK(mannequinApplyPose(s, *p) >= 20);
            CHECK(forgespheresValidate(s).empty());
            for (size_t i = 1; i < s.size(); ++i) CHECK(std::abs(linkLength(s, i) - linkLength(rest, i)) < 1e-4f);
        }
    }
    CHECK(findStarterPose("body", "tpose") == findStarterPose("body", "T-pose"));
    CHECK(findStarterPose("hand", "fist") != nullptr && findStarterPose("hand", "T-pose") == nullptr);
    // T-pose: both arms straight out to the sides.
    auto s = mannequinRig(fig("body-male"));
    mannequinApplyPose(s, *findStarterPose("body", "T-pose"));
    for (const char* n : {"left_elbow", "left_wrist", "left_fingers"}) {
        const int i = forgesphereNamed(s, n);
        const vec3 d = glm::normalize(s[size_t(i)].center - s[size_t(s[size_t(i)].parent)].center);
        CHECK(d.x > 0.99f);
    }
    CHECK(std::abs(s[size_t(forgesphereNamed(s, "left_fingers"))].center.y -
                   s[size_t(forgesphereNamed(s, "left_shoulder"))].center.y) < 1e-3f);
    CHECK(glm::distance(s[size_t(forgesphereNamed(s, "right_fingers"))].center,
                        s[size_t(forgesphereNamed(s, "left_fingers"))].center * vec3(-1, 1, 1)) < 1e-4f);
    // Sitting: thighs forward, shins down. Walking: one knee forward, the other back.
    mannequinApplyPose(s, *findStarterPose("body", "Sitting"));
    const vec3 hip = s[size_t(forgesphereNamed(s, "left_hip"))].center, knee = s[size_t(forgesphereNamed(s, "left_knee"))].center;
    CHECK(knee.z - hip.z > 0.9f * glm::distance(knee, hip));
    mannequinApplyPose(s, *findStarterPose("body", "Walking"));
    CHECK(s[size_t(forgesphereNamed(s, "left_knee"))].center.z > s[size_t(forgesphereNamed(s, "left_hip"))].center.z);
    CHECK(s[size_t(forgesphereNamed(s, "right_knee"))].center.z < s[size_t(forgesphereNamed(s, "right_hip"))].center.z);
    // Standing puts the rest pose back (exactly on the body the starter poses are made on).
    s = mannequinRig(fig("body-neutral"));
    mannequinApplyPose(s, *findStarterPose("body", "Walking"));
    mannequinApplyPose(s, *findStarterPose("body", "Standing"));
    const auto rest = mannequinRig(fig("body-neutral"));
    for (size_t i = 0; i < s.size(); ++i) CHECK(glm::distance(s[i].center, rest[i].center) < 1e-4f);
    // A fist curls every finger toward the palm side.
    auto h = mannequinRig(fig("hand"));
    CHECK(mannequinApplyPose(h, *findStarterPose("hand", "Fist")) > 10);
    CHECK(h[size_t(forgesphereNamed(h, "middle_tip"))].center.y < h[size_t(forgesphereNamed(h, "middle_2"))].center.y);
}

TEST(mannequins_pose_json_and_file_roundtrip) {
    auto s = mannequinRig(fig("body-female"));
    forgesphereAim(s, forgesphereNamed(s, "left_knee"), vec3(0.1f, -0.5f, 0.8f), kX);
    forgesphereAim(s, forgesphereNamed(s, "head"), vec3(0.2f, 1.0f, 0.1f), kNone);
    const MannequinPose pose = mannequinPoseOf(s, "Kneel test");
    CHECK(pose.family == "body" && pose.joints.size() == s.size() - 1);
    // JSON text and back.
    MannequinPose back;
    std::string err;
    Json j;
    CHECK(Json::parseStrict(mannequinPoseToJson(pose).dump(), j, err));
    CHECK(mannequinPoseFromJson(j, back, err));
    CHECK(back.name == "Kneel test" && back.family == "body" && back.joints.size() == pose.joints.size());
    // A file and back, applied to the rest pose: the same figure as posed.
    const std::string path = tempPath("sf_mannequin_pose.sfpose");
    CHECK(saveMannequinPose(path, pose, err));
    MannequinPose loaded;
    CHECK(loadMannequinPose(path, loaded, err));
    auto r = mannequinRig(fig("body-female"));
    CHECK(mannequinApplyPose(r, loaded) == int(pose.joints.size()));
    for (size_t i = 0; i < r.size(); ++i) CHECK(glm::distance(r[i].center, s[i].center) < 1e-3f);
    // The same pose on another body: every joint points the same way.
    auto m = mannequinRig(fig("body-male"));
    mannequinApplyPose(m, loaded);
    for (size_t i = 1; i < m.size(); ++i) {
        const vec3 d = glm::normalize(m[i].center - m[size_t(m[i].parent)].center);
        CHECK(glm::distance(d, loaded.joints.at(m[i].name)) < 1e-3f);
    }
    std::filesystem::remove(path);
    // Not a pose: refused with a reason.
    for (const char* bad : {"{}", R"({"format":"sculptforge-pose","joints":{}})",
                            R"({"format":"sculptforge-pose","joints":{"a":[0,0,0]}})",
                            R"({"format":"sculptforge-pose","joints":{"a":[1,2]}})",
                            R"({"format":"sculptforge-pose","version":9,"joints":{"a":[1,0,0]}})"}) {
        Json b;
        CHECK(Json::parseStrict(bad, b, err));
        CHECK(!mannequinPoseFromJson(b, back, err) && !err.empty());
    }
    CHECK(!loadMannequinPose(tempPath("sf_no_such_pose.sfpose"), back, err));
}

TEST(mannequins_commands_undo_and_project) {
    Document doc;
    CommandRegistry reg;
    CHECK(!reg.execute(doc, "pose_set", {{"pose", std::string("T-pose")}}).ok); // not a Forge Sphere Part
    CHECK(!reg.execute(doc, "mannequin_insert", {{"figure", std::string("dragon")}}).ok);
    CHECK(reg.execute(doc, "new_sphere").ok);
    const int before = doc.partCount();
    const AABB scene = doc.visibleBounds();
    CHECK(scene.valid());
    CommandResult r = reg.execute(doc, "mannequin_insert", {{"figure", std::string("body-male")}});
    CHECK(r.ok && r.message.find("left_elbow") != std::string::npos);
    CHECK(doc.partCount() == before + 1 && doc.parts[size_t(doc.activePart)].name == "Adult Body (Male)");
    // Beside the scene, as tall as it, standing on its floor.
    AABB own = forgesphereBounds(doc.mesh.forgespheres);
    CHECK(std::abs(own.min.x + own.max.x) < 1e-4f); // centred on its own x = 0 (the mirror plane)
    const glm::vec3 at(doc.activePartInfo().transform[3]);
    own.min += at, own.max += at;
    CHECK(own.min.x >= scene.max.x);
    CHECK(std::abs((own.max.y - own.min.y) - (scene.max.y - scene.min.y)) < 1e-3f);
    CHECK(std::abs(own.min.y - scene.min.y) < 1e-4f);
    CHECK(reg.execute(doc, "mannequin_list").message.find("A-pose") != std::string::npos);

    const auto rest = doc.mesh.forgespheres;
    CHECK(reg.execute(doc, "pose_set", {{"pose", std::string("t pose")}}).ok);
    const auto posed = doc.mesh.forgespheres;
    CHECK(posed[size_t(forgesphereNamed(posed, "left_fingers"))].center != rest[size_t(forgesphereNamed(rest, "left_fingers"))].center);
    CHECK(reg.execute(doc, "pose_set", {{"joint", std::string("left_knee")}, {"dx", 0.0}, {"dy", -0.3}, {"dz", 1.0},
                                        {"symmetry", std::string("x")}}).ok);
    CHECK(reg.execute(doc, "pose_set", {{"joint", std::string("head")}, {"turn", 30.0}, {"ax", 0.0}, {"ay", 1.0}, {"az", 0.0}}).ok);
    // Exactly one source; numbers finite and not zero; turn bounded; direction and turn only with joint.
    const std::vector<Args> refused = {
        {{"pose", std::string("T-pose")}, {"joint", std::string("head")}},
        {},
        {{"pose", std::string("T-pose")}, {"dx", 1.0}},
        {{"joint", std::string("head")}},
        {{"joint", std::string("head")}, {"dx", 1.0}, {"turn", 10.0}},
        {{"joint", std::string("head")}, {"dx", 0.0}, {"dy", 0.0}, {"dz", 0.0}},
        {{"joint", std::string("head")}, {"dx", double(NAN)}, {"dy", 1.0}},
        {{"joint", std::string("head")}, {"turn", 4000.0}},
        {{"joint", std::string("head")}, {"turn", double(INFINITY)}},
        {{"joint", std::string("head")}, {"turn", 10.0}, {"ax", 0.0}},
        {{"json", std::string(kPoseMaxBytes + 1, ' ')}},
    };
    const auto keep = doc.mesh.forgespheres;
    for (const Args& args : refused) CHECK(!reg.execute(doc, "pose_set", args).ok);
    for (size_t i = 0; i < keep.size(); ++i) CHECK(doc.mesh.forgespheres[i].center == keep[i].center);
    // Unknown joints are counted; another family's pose is refused, naming it.
    CommandResult partial = reg.execute(doc, "pose_set", {{"json", std::string(R"({"format":"sculptforge-pose","family":"body",)"
                                                                                  R"("joints":{"head":[0,1,0],"tail_9":[1,0,0],"wing":[0,0,1]}})")}});
    CHECK(partial.ok && partial.message.find("2 joints not in this figure") != std::string::npos);
    CHECK(reg.execute(doc, "undo").ok);
    CommandResult other = reg.execute(doc, "pose_set", {{"json", std::string(R"({"format":"sculptforge-pose","family":"hand",)"
                                                                                R"("joints":{"index_2":[0,0,1]}})")}});
    CHECK(!other.ok && other.message.find("hand") != std::string::npos);
    CHECK(!reg.execute(doc, "pose_set", {{"joint", std::string("tail")}, {"turn", 30.0}}).ok);
    CHECK(!reg.execute(doc, "pose_set", {{"joint", std::string("pelvis")}, {"direction", std::string("1,0,0")}}).ok);
    CHECK(!reg.execute(doc, "pose_set", {{"pose", std::string("fist")}}).ok);
    // pose_save gives JSON pose_set takes back; a file too.
    const std::string text = reg.execute(doc, "pose_save", {{"name", std::string("Mine")}}).message;
    CHECK(text.find("sculptforge-pose") != std::string::npos);
    const auto mine = doc.mesh.forgespheres;
    const std::string path = tempPath("sf_mannequin_cmd.sfpose");
    CHECK(reg.execute(doc, "pose_save", {{"name", std::string("Mine")}, {"path", path}}).ok);
    CHECK(!reg.execute(doc, "pose_save", {{"name", std::string("Mine")}, {"path", path}}).ok); // there: refused
    CHECK(reg.execute(doc, "pose_save", {{"name", std::string("Mine")}, {"path", path}, {"overwrite", true}}).ok);

    // Each pose step is one undo step.
    CHECK(doc.undo.undo(doc.mesh, doc.bvh) && doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(doc.mesh.forgespheres[size_t(forgesphereNamed(posed, "head"))].center == posed[size_t(forgesphereNamed(posed, "head"))].center);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    for (size_t i = 0; i < rest.size(); ++i) CHECK(doc.mesh.forgespheres[i].center == rest[i].center);
    CHECK(doc.mesh.forgespheres[3].name == rest[3].name); // undo keeps the names
    CHECK(reg.execute(doc, "pose_set", {{"json", text}}).ok);
    for (size_t i = 0; i < mine.size(); ++i) CHECK(glm::distance(doc.mesh.forgespheres[i].center, mine[i].center) < 1e-3f);
    CHECK(reg.execute(doc, "pose_set", {{"pose", std::string("Standing")}}).ok);
    CHECK(reg.execute(doc, "pose_set", {{"path", path}}).ok);
    for (size_t i = 0; i < mine.size(); ++i) CHECK(glm::distance(doc.mesh.forgespheres[i].center, mine[i].center) < 1e-3f);
    CHECK(!reg.execute(doc, "pose_set", {{"json", std::string("{nope")}}).ok);
    std::filesystem::remove(path);

    // Projects keep the joint names.
    const std::string proj = tempPath("sf_mannequin.sfproj");
    std::string err;
    CHECK(saveProject(proj, doc, err));
    Document back;
    CHECK(loadProject(proj, back, err));
    const Mesh& m = back.partMesh(back.partCount() - 1);
    CHECK(m.forgespheres.size() == mine.size());
    for (size_t i = 0; i < mine.size(); ++i) CHECK(m.forgespheres[i].name == mine[i].name);
    std::filesystem::remove(proj);

    // Make Mesh: the posed figure becomes a watertight sculptable Part.
    CHECK(reg.execute(doc, "forgesphere_make_mesh", {{"resolution", 128.0}}).ok);
    CHECK(doc.mesh.forgespheres.empty() && watertight(doc.mesh) && pieces(doc.mesh) == 1);

    // An empty scene: at the centre, 2 tall; a starter pose on insert.
    Document empty;
    empty.setMesh(Mesh(), "Empty");
    CHECK(reg.execute(empty, "mannequin_insert", {{"figure", std::string("hand")}, {"pose", std::string("Fist")}}).ok);
    const AABB h = forgesphereBounds(empty.mesh.forgespheres);
    const float lift = empty.activePartInfo().transform[3].y;
    CHECK(std::abs(h.min.y + h.max.y + 2.0f * lift) < 0.05f);
    CHECK(!reg.execute(empty, "mannequin_insert", {{"figure", std::string("bird")}, {"pose", std::string("Fist")}}).ok);
    CHECK(!reg.execute(empty, "mannequin_insert", {{"size", -1.0}}).ok);
}

// Inserted joints, deletions and set-root keep the names (they travel with the spheres).
TEST(mannequins_names_survive_edits) {
    auto s = mannequinRig(fig("body-neutral"));
    const int elbow = forgesphereNamed(s, "left_elbow");
    int added = -1;
    CHECK(forgesphereInsert(s, elbow, kX, &added));
    CHECK(s[size_t(added)].name.empty() && forgesphereNamed(s, "left_elbow") == elbow);
    // A pose still applies: the unnamed joint follows its parent.
    CHECK(mannequinApplyPose(s, *findStarterPose("body", "T-pose")) > 20);
    CHECK(forgesphereDelete(s, forgesphereNamed(s, "left_heel"), kX));
    CHECK(forgesphereNamed(s, "left_heel") < 0 && forgesphereNamed(s, "right_heel") < 0 && forgesphereNamed(s, "left_toes") >= 0);
    const int head = forgesphereNamed(s, "head");
    CHECK(forgesphereSetRoot(s, head));
    CHECK(s[0].name == "head" && forgesphereNamed(s, "pelvis") == head);
    CHECK(forgespheresValidate(s).empty());
    // JSON names: a list of another length is ignored.
    std::vector<ForgeSphere> t = forgespheresFromJson(forgespheresToJson(s));
    forgesphereNamesFromJson(t, forgesphereNamesToJson(s));
    for (size_t i = 0; i < s.size(); ++i) CHECK(t[i].name == s[i].name);
    Json shortList = Json::array();
    shortList.push("x");
    forgesphereNamesFromJson(t, shortList);
    CHECK(t[0].name == "head");
    CHECK(forgesphereNamesToJson(std::vector<ForgeSphere>{{vec3(0), 1.0f, -1}}).isNull());
}

TEST(mannequins_library_files) {
    const std::string dir = tempPath("sf_mannequin_lib");
    std::filesystem::remove_all(dir);
    std::string err;
    CHECK(writeMannequinFiles(dir, err));
    for (const MannequinFigure& f : mannequinFigures()) {
        const std::string path = mannequinFilePath(dir, f);
        CHECK(mannequinForPath(dir, path) == &f);
        CHECK(mannequinForPath(dir + "/", path) == &f);
        Document doc;
        CHECK(loadProject(path, doc, err));
        CHECK(doc.partCount() == 1 && doc.mesh.forgespherePreview && doc.mesh.triangleCount() > 0);
        CHECK(mannequinFamily(doc.mesh.forgespheres) == f.family);
    }
    CHECK(mannequinForPath(dir, dir + "/other.sfproj") == nullptr);
    CHECK(mannequinForPath(tempPath("elsewhere"), mannequinFilePath(dir, mannequinFigures()[0])) == nullptr);
    CHECK(writeMannequinFiles(dir, err)); // present: left alone
    std::filesystem::remove_all(dir);
}

// A damaged or hostile project: names only when the list matches the spheres; strings only, 64 bytes at most, no
// control characters.
TEST(mannequins_damaged_project_names) {
    std::vector<ForgeSphere> s = mannequinRig(fig("bird"));
    const size_t n = s.size();
    auto load = [&](const Json& names) {
        std::vector<ForgeSphere> t = forgespheresFromJson(forgespheresToJson(s));
        forgesphereNamesFromJson(t, names);
        return t;
    };
    Json shortList = Json::array();
    for (size_t i = 0; i + 1 < n; ++i) shortList.push("x");
    for (const ForgeSphere& z : load(shortList)) CHECK(z.name.empty());
    Json mixed = Json::array();
    mixed.push(42.0);
    mixed.push(std::string(10240, 'a'));
    mixed.push(std::string("le\x01" "ft\n_\x7f" "wing"));
    mixed.push(std::string(63, 'b') + "\xc3\xa9"); // a 2-byte character across byte 64
    for (size_t i = 4; i < n; ++i) mixed.push(Json());
    const auto t = load(mixed);
    CHECK(t[0].name.empty() && t[1].name == std::string(64, 'a') && t[2].name == "left_wing");
    CHECK(t[3].name == std::string(63, 'b'));
    for (size_t i = 4; i < n; ++i) CHECK(t[i].name.empty());
    // Through a real project file.
    Document doc;
    doc.setMesh(forgesphereMesh(s, false), "Bird");
    const std::string path = tempPath("sf_mannequin_damaged.sfproj");
    std::string err;
    CHECK(saveProject(path, doc, err));
    Document back;
    CHECK(loadProject(path, back, err));
    CHECK(back.mesh.forgespheres.size() == n && back.mesh.forgespheres[4].name == s[4].name);
    std::filesystem::remove(path);
}
