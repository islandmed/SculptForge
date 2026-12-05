// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Mannequins.h"

#include "core/Commands.h"
#include "core/FileReplace.h"
#include "core/ForgeSpheres.h"
#include "core/PathStroke.h"
#include "core/Project.h"
#include "core/Utf8Path.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <tuple>

namespace sf {

using glm::vec3;

namespace {

std::string lowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// Lower-case letters and digits only: "T-pose" and "t pose" both read "tpose".
std::string squashed(std::string_view s) {
    std::string out;
    for (char c : s)
        if (std::isalnum(static_cast<unsigned char>(c))) out += char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// Builds an armature from named joints; a "left_" joint gets its "right_" twin across x = 0 (its parent's twin as
// parent) unless `mirror` is false.
class RigBuilder {
public:
    void add(const std::string& name, const std::string& parent, const vec3& at, float radius, bool mirror = true) {
        put(name, parent, at, radius);
        if (mirror && name.rfind("left_", 0) == 0) {
            const std::string p = parent.rfind("left_", 0) == 0 ? "right_" + parent.substr(5) : parent;
            put("right_" + name.substr(5), p, at * vec3(-1, 1, 1), radius);
        }
    }
    vec3 at(const std::string& name) const {
        const int i = forgesphereNamed(s, name);
        return i >= 0 ? s[size_t(i)].center : vec3(0.0f);
    }
    std::vector<ForgeSphere> s;

private:
    void put(const std::string& name, const std::string& parent, const vec3& at, float radius) {
        ForgeSphere z;
        z.center = at;
        z.radius = radius;
        z.parent = parent.empty() ? -1 : forgesphereNamed(s, parent);
        z.name = name;
        s.push_back(std::move(z));
    }
};

// An adult body after the heads-tall canon: drawn on an 8-head grid (chin at 7, nipples 6, navel 5, crotch 4,
// knees 2), then the part below the chin squeezed to the figure's head count.
struct BodyShape {
    float heads;
    float pelvis, waist, chest, neck, head;
    float shoulderX, shoulder, elbow, wrist;
    float hipX, hip, knee, ankle;
    bool breasts;
};

std::vector<ForgeSphere> bodyRig(const BodyShape& b) {
    const float below = (b.heads - 1.0f) / 7.0f;
    auto Y = [&](float y8) { return y8 <= 7.0f ? y8 * below : y8 - 7.0f + (b.heads - 1.0f); };
    auto P = [&](float x, float y8, float z) { return vec3(x, Y(y8), z); };
    RigBuilder r;
    r.add("pelvis", "", P(0, 4.4f, -0.1f), b.pelvis);
    r.add("spine", "pelvis", P(0, 5.15f, -0.03f), b.waist);
    r.add("chest", "spine", P(0, 5.85f, 0), b.chest);
    r.add("neck", "chest", P(0, 6.8f, -0.06f), b.neck);
    r.add("head", "neck", P(0, 7.45f, 0.02f), b.head);
    r.add("jaw", "head", P(0, 7.12f, 0.24f), b.head * 0.58f);
    if (b.breasts) r.add("left_breast", "chest", P(0.34f, 5.88f, 0.5f), 0.29f);
    // Arms hang a few degrees out from the sides, palms in, thumbs forward.
    const float sx = b.shoulderX;
    r.add("left_shoulder", "chest", P(sx, 6.45f, -0.04f), b.shoulder);
    r.add("left_elbow", "left_shoulder", P(sx + 0.2f, 4.97f, -0.08f), b.elbow);
    r.add("left_wrist", "left_elbow", P(sx + 0.33f, 3.79f, -0.01f), b.wrist);
    r.add("left_hand", "left_wrist", P(sx + 0.36f, 3.41f, 0.01f), b.wrist * 1.15f);
    r.add("left_fingers", "left_hand", P(sx + 0.37f, 3.05f, 0.03f), b.wrist * 0.65f);
    r.add("left_thumb", "left_wrist", P(sx + 0.27f, 3.57f, 0.16f), b.wrist * 0.55f);
    const float hx = b.hipX;
    r.add("left_hip", "pelvis", P(hx, 4.12f, 0), b.hip);
    r.add("left_knee", "left_hip", P(hx - 0.03f, 2.08f, 0.05f), b.knee);
    r.add("left_ankle", "left_knee", P(hx - 0.05f, 0.38f, -0.06f), b.ankle);
    r.add("left_heel", "left_ankle", P(hx - 0.05f, 0.16f, -0.2f), b.ankle * 0.75f);
    r.add("left_foot", "left_ankle", P(hx - 0.02f, 0.14f, 0.55f), b.ankle * 0.9f);
    r.add("left_toes", "left_foot", P(hx - 0.01f, 0.1f, 0.82f), b.ankle * 0.6f);
    return r.s;
}

// A right hand, fingers up, palm facing +z, one wrist-to-middle-fingertip long.
std::vector<ForgeSphere> handRig() {
    RigBuilder r;
    r.add("wrist", "", vec3(0, 0, 0), 0.14f);
    r.add("palm", "wrist", vec3(0, 0.22f, 0), 0.15f);
    struct Finger {
        const char* name;
        float x, base, len1, len2, len3, scale;
    };
    const Finger fingers[] = {{"index", 0.13f, 0.44f, 0.23f, 0.14f, 0.12f, 1.0f},
                              {"middle", 0.04f, 0.45f, 0.25f, 0.16f, 0.14f, 1.0f},
                              {"ring", -0.05f, 0.43f, 0.23f, 0.15f, 0.13f, 0.95f},
                              {"pinky", -0.13f, 0.39f, 0.18f, 0.11f, 0.1f, 0.82f}};
    for (const Finger& f : fingers) {
        const std::string n = f.name;
        // A relaxed hand: each joint bends a little towards the palm side.
        const vec3 k1(f.x, f.base, 0), k2 = k1 + vec3(0, f.len1, 0.02f), k3 = k2 + vec3(0, f.len2, 0.03f),
                   tip = k3 + vec3(0, f.len3 * 0.97f, 0.035f);
        r.add(n + "_1", "palm", k1, 0.055f * f.scale);
        r.add(n + "_2", n + "_1", k2, 0.048f * f.scale);
        r.add(n + "_3", n + "_2", k3, 0.042f * f.scale);
        r.add(n + "_tip", n + "_3", tip, 0.036f * f.scale);
    }
    r.add("thumb_1", "palm", vec3(0.09f, 0.1f, 0.05f), 0.07f);
    r.add("thumb_2", "thumb_1", vec3(0.18f, 0.21f, 0.09f), 0.055f);
    r.add("thumb_3", "thumb_2", vec3(0.24f, 0.32f, 0.11f), 0.046f);
    r.add("thumb_tip", "thumb_3", vec3(0.28f, 0.41f, 0.12f), 0.038f);
    return r.s;
}

// A head on its neck, about one unit chin to crown, facing +z.
std::vector<ForgeSphere> headRig() {
    RigBuilder r;
    r.add("neck_base", "", vec3(0, -0.62f, -0.1f), 0.22f);
    r.add("neck", "neck_base", vec3(0, -0.3f, -0.08f), 0.19f);
    r.add("cranium", "neck", vec3(0, 0.12f, -0.04f), 0.44f);
    r.add("jaw", "cranium", vec3(0, -0.2f, 0.16f), 0.25f);
    r.add("chin", "jaw", vec3(0, -0.34f, 0.28f), 0.13f);
    r.add("nose", "cranium", vec3(0, -0.02f, 0.4f), 0.075f);
    r.add("brow", "cranium", vec3(0, 0.14f, 0.3f), 0.16f);
    r.add("left_eye", "cranium", vec3(0.15f, 0.05f, 0.32f), 0.085f);
    r.add("left_cheek", "cranium", vec3(0.2f, -0.08f, 0.22f), 0.15f);
    r.add("left_ear", "cranium", vec3(0.42f, 0.0f, -0.05f), 0.1f);
    return r.s;
}

// A four-legged animal (a medium dog's build), facing +z, about one unit long nose to rump.
std::vector<ForgeSphere> quadrupedRig() {
    RigBuilder r;
    r.add("pelvis", "", vec3(0, 0.62f, -0.45f), 0.17f);
    r.add("spine", "pelvis", vec3(0, 0.66f, -0.05f), 0.17f);
    r.add("chest", "spine", vec3(0, 0.64f, 0.35f), 0.21f);
    r.add("neck", "chest", vec3(0, 0.86f, 0.55f), 0.12f);
    r.add("head", "neck", vec3(0, 1.02f, 0.66f), 0.13f);
    r.add("muzzle", "head", vec3(0, 0.97f, 0.84f), 0.07f);
    r.add("left_ear", "head", vec3(0.07f, 1.14f, 0.62f), 0.05f);
    r.add("tail_1", "pelvis", vec3(0, 0.67f, -0.63f), 0.07f);
    r.add("tail_2", "tail_1", vec3(0, 0.63f, -0.81f), 0.05f);
    r.add("tail_3", "tail_2", vec3(0, 0.56f, -0.98f), 0.035f);
    r.add("left_shoulder", "chest", vec3(0.13f, 0.58f, 0.38f), 0.1f);
    r.add("left_elbow", "left_shoulder", vec3(0.13f, 0.36f, 0.31f), 0.07f);
    r.add("left_wrist", "left_elbow", vec3(0.12f, 0.12f, 0.34f), 0.05f);
    r.add("left_paw", "left_wrist", vec3(0.12f, 0.05f, 0.4f), 0.055f);
    r.add("left_hip", "pelvis", vec3(0.13f, 0.6f, -0.45f), 0.12f);
    r.add("left_knee", "left_hip", vec3(0.13f, 0.37f, -0.35f), 0.08f);
    r.add("left_hock", "left_knee", vec3(0.13f, 0.2f, -0.53f), 0.06f);
    r.add("left_hind_paw", "left_hock", vec3(0.13f, 0.05f, -0.48f), 0.055f);
    return r.s;
}

// A perching bird with folded wings, facing +z.
std::vector<ForgeSphere> birdRig() {
    RigBuilder r;
    r.add("body", "", vec3(0, 0.45f, 0), 0.2f);
    r.add("chest", "body", vec3(0, 0.49f, 0.15f), 0.19f);
    r.add("neck", "chest", vec3(0, 0.66f, 0.22f), 0.1f);
    r.add("head", "neck", vec3(0, 0.8f, 0.26f), 0.11f);
    r.add("beak", "head", vec3(0, 0.78f, 0.43f), 0.035f);
    r.add("tail_1", "body", vec3(0, 0.41f, -0.22f), 0.1f);
    r.add("tail", "tail_1", vec3(0, 0.36f, -0.44f), 0.05f);
    r.add("left_shoulder", "chest", vec3(0.17f, 0.56f, 0.12f), 0.07f);
    r.add("left_elbow", "left_shoulder", vec3(0.22f, 0.5f, -0.02f), 0.055f);
    r.add("left_wrist", "left_elbow", vec3(0.2f, 0.52f, -0.2f), 0.045f);
    r.add("left_wing_tip", "left_wrist", vec3(0.15f, 0.44f, -0.42f), 0.03f);
    r.add("left_hip", "body", vec3(0.08f, 0.32f, 0.02f), 0.07f);
    r.add("left_ankle", "left_hip", vec3(0.08f, 0.16f, 0.0f), 0.035f);
    r.add("left_foot", "left_ankle", vec3(0.08f, 0.04f, 0.05f), 0.03f);
    r.add("left_toes", "left_foot", vec3(0.08f, 0.025f, 0.16f), 0.02f);
    r.add("left_back_toe", "left_foot", vec3(0.08f, 0.025f, -0.07f), 0.02f);
    return r.s;
}

constexpr BodyShape kNeutral{7.5f, 0.6f, 0.56f, 0.78f, 0.25f, 0.47f, 0.93f, 0.29f, 0.19f, 0.14f, 0.48f, 0.45f, 0.275f, 0.155f, false};
constexpr BodyShape kMale{7.75f, 0.57f, 0.6f, 0.84f, 0.27f, 0.48f, 1.0f, 0.32f, 0.21f, 0.15f, 0.45f, 0.42f, 0.28f, 0.16f, false};
constexpr BodyShape kFemale{7.25f, 0.64f, 0.5f, 0.72f, 0.22f, 0.46f, 0.85f, 0.26f, 0.17f, 0.13f, 0.52f, 0.47f, 0.27f, 0.15f, true};

std::vector<ForgeSphere> rawRig(const MannequinFigure& f) {
    const std::string id = f.id;
    if (id == "body-male") return bodyRig(kMale);
    if (id == "body-female") return bodyRig(kFemale);
    if (id == "hand") return handRig();
    if (id == "head") return headRig();
    if (id == "quadruped") return quadrupedRig();
    if (id == "bird") return birdRig();
    return bodyRig(kNeutral);
}

// The rotation taking unit direction a to unit direction b by the smallest angle, as an axis and an angle.
void rotationBetween(const vec3& a, const vec3& b, vec3& axis, float& angle) {
    const vec3 c = glm::cross(a, b);
    const float s = glm::length(c), d = glm::dot(a, b);
    angle = std::atan2(s, d);
    if (s > 1e-7f) {
        axis = c / s;
        return;
    }
    // Parallel: no turn, or half a turn about any line across a.
    const vec3 helper = std::abs(a.x) < 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0);
    axis = glm::normalize(glm::cross(a, helper));
}

vec3 rotateAbout(const vec3& p, const vec3& pivot, const vec3& axis, float angle) {
    // Rodrigues' rotation formula.
    const vec3 v = p - pivot;
    const float c = std::cos(angle), s = std::sin(angle);
    return pivot + v * c + glm::cross(axis, v) * s + axis * glm::dot(axis, v) * (1.0f - c);
}

void rotateBranchOnce(std::vector<ForgeSphere>& s, int i, const vec3& pivot, const vec3& axis, float angle) {
    const std::vector<char> branch = forgesphereBranch(s, i);
    for (size_t j = 0; j < s.size(); ++j)
        if (branch[j]) s[j].center = rotateAbout(s[j].center, pivot, axis, angle);
}

bool finite3(const vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

bool aimOnce(std::vector<ForgeSphere>& s, int i, const vec3& dir) {
    if (i <= 0 || size_t(i) >= s.size()) return false;
    const vec3 pivot = s[size_t(s[size_t(i)].parent)].center;
    const vec3 cur = s[size_t(i)].center - pivot;
    const float len = glm::length(cur), dl = glm::length(dir);
    if (!(dl > 1e-9f) || !finite3(dir)) return false;
    if (len < 1e-9f) return true; // on its parent: no direction to turn
    vec3 axis;
    float angle;
    rotationBetween(cur / len, dir / dl, axis, angle);
    if (angle > 1e-7f) rotateBranchOnce(s, i, pivot, axis, angle);
    return true;
}

// The spheres, parents before children (an inserted joint may sit after its children in the list).
std::vector<int> parentsFirst(const std::vector<ForgeSphere>& s) {
    std::vector<int> depth(s.size(), 0);
    for (size_t i = 1; i < s.size(); ++i) {
        size_t at = i;
        int d = 0;
        while (at != 0 && d <= int(s.size())) at = size_t(s[at].parent), ++d;
        depth[i] = d;
    }
    std::vector<int> order(s.size());
    for (size_t i = 0; i < s.size(); ++i) order[i] = int(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return depth[size_t(a)] < depth[size_t(b)]; });
    return order;
}

std::string fmt3(const vec3& v) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "%.4g,%.4g,%.4g", v.x, v.y, v.z);
    return buf;
}

} // namespace

const std::vector<MannequinFigure>& mannequinFigures() {
    static const std::vector<MannequinFigure> all = {
        {"body-neutral", "Adult Body (Neutral)", "body",
         "A standing adult, 7.5 heads tall, between the male and female builds: named joints from the pelvis out."},
        {"body-male", "Adult Body (Male)", "body", "A standing adult man, 7.75 heads tall, broad shoulders and narrow hips."},
        {"body-female", "Adult Body (Female)", "body", "A standing adult woman, 7.25 heads tall, wider hips and a narrower waist."},
        {"hand", "Hand", "hand", "A right hand, palm forward: a wrist, a palm and three joints per finger and thumb."},
        {"head", "Head", "head", "A head on its neck with a jaw that opens, eyes, nose, brow, cheeks and ears to place."},
        {"quadruped", "Four-legged Animal", "quadruped",
         "A medium four-legged animal: spine, neck, head, ears, a three-joint tail and four legs down to the paws."},
        {"bird", "Bird", "bird", "A perching bird with folded wings, a tail, and legs with three toes forward and one back."},
    };
    return all;
}

const MannequinFigure* findMannequinFigure(std::string_view idOrName) {
    const std::string want = squashed(idOrName);
    if (want.empty()) return nullptr;
    for (const MannequinFigure& f : mannequinFigures())
        if (squashed(f.id) == want || squashed(f.name) == want) return &f;
    for (const MannequinFigure& f : mannequinFigures()) // a family: its first figure ("body": the neutral one)
        if (squashed(f.family) == want) return &f;
    return nullptr;
}

AABB forgesphereBounds(const std::vector<ForgeSphere>& s) {
    AABB b;
    for (const ForgeSphere& z : s) {
        b.expand(z.center - vec3(z.radius));
        b.expand(z.center + vec3(z.radius));
    }
    return b;
}

std::vector<char> forgesphereBranch(const std::vector<ForgeSphere>& s, int i) {
    std::vector<char> in(s.size(), 0);
    if (i < 0 || size_t(i) >= s.size()) return in;
    in[size_t(i)] = 1;
    for (bool changed = true; changed;) { // parents may come after children (an inserted sphere), so until stable
        changed = false;
        for (size_t j = 1; j < s.size(); ++j)
            if (!in[j] && s[j].parent >= 0 && in[size_t(s[j].parent)]) in[j] = 1, changed = true;
    }
    return in;
}

std::vector<ForgeSphere> mannequinRig(const MannequinFigure& figure, float size) {
    std::vector<ForgeSphere> s = rawRig(figure);
    const AABB b = forgesphereBounds(s);
    const vec3 ext = b.max - b.min;
    const float longest = std::max({ext.x, ext.y, ext.z, 1e-6f});
    const float k = (size > 0.0f && std::isfinite(size) ? size : 2.0f) / longest;
    const vec3 base((b.min.x + b.max.x) * 0.5f, b.min.y, (b.min.z + b.max.z) * 0.5f);
    for (ForgeSphere& z : s) {
        z.center = (z.center - base) * k;
        z.radius *= k;
    }
    return s;
}

std::string mannequinFamily(const std::vector<ForgeSphere>& s) {
    auto has = [&](const char* n) { return forgesphereNamed(s, n) >= 0; };
    if (has("left_hind_paw")) return "quadruped"; // (before the body: it has a pelvis, knees and elbows too)
    if (has("pelvis") && has("left_knee") && has("left_fingers")) return "body";
    if (has("index_1") && has("thumb_1")) return "hand";
    if (has("cranium") && has("jaw")) return "head";
    if (has("beak")) return "bird";
    return {};
}

int mannequinTwin(const std::vector<ForgeSphere>& s, int i) {
    if (i < 0 || size_t(i) >= s.size()) return -1;
    const std::string& n = s[size_t(i)].name;
    if (!n.empty()) {
        if (n.rfind("left_", 0) == 0) return forgesphereNamed(s, "right_" + n.substr(5));
        if (n.rfind("right_", 0) == 0) return forgesphereNamed(s, "left_" + n.substr(6));
        if (forgesphereNamed(s, "left_" + n) < 0 && std::any_of(s.begin(), s.end(), [](const ForgeSphere& z) {
                return z.name.rfind("left_", 0) == 0;
            }))
            return i; // a named joint on a mirrored armature without a side: it sits on the centre line
    }
    return forgesphereMirror(s, i, vec3(-1, 1, 1));
}

bool forgesphereRotateBranch(std::vector<ForgeSphere>& s, int i, const vec3& pivot, const vec3& axis, float angle,
                             Symmetry sym) {
    if (i < 0 || size_t(i) >= s.size() || !finite3(pivot) || !std::isfinite(angle)) return false;
    const float al = glm::length(axis);
    if (!(al > 1e-9f) || !finite3(axis)) return false;
    const int twin = sym.x ? mannequinTwin(s, i) : -1;
    const bool mirrored = twin >= 0 && twin != i && !forgesphereBranch(s, i)[size_t(twin)] && !forgesphereBranch(s, twin)[size_t(i)];
    rotateBranchOnce(s, i, pivot, axis / al, angle);
    // A reflection turns a rotation about a into one about -Ma: (a.x, -a.y, -a.z) by the same angle.
    if (mirrored) rotateBranchOnce(s, twin, pivot * vec3(-1, 1, 1), vec3(axis.x, -axis.y, -axis.z) / al, angle);
    return true;
}

bool forgesphereAim(std::vector<ForgeSphere>& s, int i, const vec3& dir, Symmetry sym) {
    if (i <= 0 || size_t(i) >= s.size()) return false;
    const int twin = sym.x ? mannequinTwin(s, i) : -1;
    if (!aimOnce(s, i, dir)) return false;
    if (twin > 0 && twin != i && !forgesphereBranch(s, i)[size_t(twin)]) aimOnce(s, twin, dir * vec3(-1, 1, 1));
    return true;
}

MannequinPose mannequinPoseOf(const std::vector<ForgeSphere>& s, const std::string& name) {
    MannequinPose p;
    p.name = name;
    p.family = mannequinFamily(s);
    for (size_t i = 1; i < s.size(); ++i) {
        if (s[i].name.empty()) continue;
        const vec3 d = s[i].center - s[size_t(s[i].parent)].center;
        if (glm::length(d) > 1e-9f) p.joints[s[i].name] = glm::normalize(d);
    }
    return p;
}

int mannequinApplyPose(std::vector<ForgeSphere>& s, const MannequinPose& pose) {
    int set = 0;
    for (int i : parentsFirst(s)) {
        if (i == 0 || s[size_t(i)].name.empty()) continue;
        auto it = pose.joints.find(s[size_t(i)].name);
        if (it == pose.joints.end()) continue;
        set += aimOnce(s, i, it->second);
    }
    return set;
}

Json mannequinPoseToJson(const MannequinPose& p) {
    Json out = Json::object();
    out.set("format", kPoseFormat);
    out.set("version", 1);
    out.set("name", p.name);
    if (!p.family.empty()) out.set("family", p.family);
    Json joints = Json::object();
    for (const auto& [name, d] : p.joints) {
        Json v = Json::array();
        for (int k = 0; k < 3; ++k) v.push(std::round(double(d[k]) * 1e5) / 1e5);
        joints.set(name, std::move(v));
    }
    out.set("joints", std::move(joints));
    return out;
}

bool mannequinPoseFromJson(const Json& j, MannequinPose& pose, std::string& error) {
    if (!j.isObject() || !j["format"].isString() || j["format"].asString() != kPoseFormat)
        return error = "not a SculptForge pose (format \"sculptforge-pose\")", false;
    if (j["version"].asNumber(0) > 1) return error = "the pose was saved by a newer SculptForge", false;
    const Json& joints = j["joints"];
    if (!joints.isObject() || joints.members().empty()) return error = "the pose has no joints", false;
    if (joints.members().size() > kPoseMaxJoints) return error = "the pose has too many joints", false;
    MannequinPose p;
    p.name = j["name"].isString() ? j["name"].asString().substr(0, 80) : std::string("Pose");
    p.family = j["family"].isString() ? j["family"].asString().substr(0, 32) : std::string();
    for (const auto& [name, v] : joints.members()) {
        if (name.empty() || name.size() > 64) return error = "a joint name is empty or too long", false;
        if (!v.isArray() || v.size() != 3) return error = "joint " + name + ": a direction is three numbers", false;
        const vec3 d(float(v[0].asNumber(NAN)), float(v[1].asNumber(NAN)), float(v[2].asNumber(NAN)));
        if (!finite3(d) || !(glm::length(d) > 1e-6f)) return error = "joint " + name + ": a bad direction", false;
        p.joints[name] = glm::normalize(d);
    }
    pose = std::move(p);
    return true;
}

bool saveMannequinPose(const std::string& path, const MannequinPose& pose, std::string& error) {
    namespace fs = std::filesystem;
    const fs::path target = pathFromUtf8(path);
    std::error_code ec;
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    const fs::path tmp = fs::path(target).concat(".part");
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        const std::string text = mannequinPoseToJson(pose).dump(true) + "\n";
        if (!f || !f.write(text.data(), std::streamsize(text.size())) || !f.flush())
            return error = "Cannot write " + path, false;
    }
    return replaceFile(tmp, target, error);
}

bool loadMannequinPose(const std::string& path, MannequinPose& pose, std::string& error) {
    std::ifstream f(pathFromUtf8(path), std::ios::binary);
    if (!f) return error = "Cannot open " + path, false;
    std::string text;
    char buf[4096];
    while (f.read(buf, sizeof buf) || f.gcount() > 0) {
        text.append(buf, size_t(f.gcount()));
        if (text.size() > kPoseMaxBytes) return error = path + " is too big for a pose", false;
    }
    Json j;
    if (!Json::parseStrict(text, j, error)) return error = path + ": " + error, false;
    if (!mannequinPoseFromJson(j, pose, error)) return error = path + ": " + error, false;
    return true;
}

namespace {

std::vector<MannequinPose> makeStarterPoses(const std::string& family) {
    std::vector<MannequinPose> out;
    const Symmetry sx{true, false, false}, none{false, false, false};
    if (family == "body") {
        const MannequinFigure* f = findMannequinFigure("body-neutral");
        const std::vector<ForgeSphere> rest = mannequinRig(*f);
        auto pose = [&](const char* name, const std::vector<std::tuple<const char*, vec3, bool>>& aims) {
            std::vector<ForgeSphere> s = rest;
            for (const auto& [joint, dir, mirror] : aims) forgesphereAim(s, forgesphereNamed(s, joint), dir, mirror ? sx : none);
            out.push_back(mannequinPoseOf(s, name));
        };
        pose("Standing", {});
        const vec3 a = glm::normalize(vec3(0.64f, -0.77f, 0.0f));
        pose("A-pose", {{"left_elbow", a, true}, {"left_wrist", a, true}, {"left_hand", a, true}, {"left_fingers", a, true}});
        const vec3 t(1, 0, 0);
        pose("T-pose", {{"left_elbow", t, true}, {"left_wrist", t, true}, {"left_hand", t, true}, {"left_fingers", t, true}});
        pose("Sitting", {{"left_knee", vec3(0.04f, -0.08f, 1.0f), true},
                         {"left_ankle", vec3(0.0f, -1.0f, 0.08f), true},
                         {"left_elbow", vec3(0.05f, -1.0f, 0.12f), true},
                         {"left_wrist", vec3(0.03f, -0.25f, 1.0f), true}});
        pose("Walking", {{"left_knee", vec3(0.02f, -0.94f, 0.33f), false},
                         {"left_ankle", vec3(0.0f, -0.99f, 0.12f), false},
                         {"right_knee", vec3(-0.02f, -0.97f, -0.24f), false},
                         {"right_ankle", vec3(0.0f, -0.86f, -0.5f), false},
                         {"right_foot", vec3(0.0f, -0.55f, 0.83f), false},
                         {"right_elbow", vec3(-0.06f, -0.95f, 0.3f), false},
                         {"right_wrist", vec3(-0.03f, -0.75f, 0.66f), false},
                         {"left_elbow", vec3(0.08f, -0.95f, -0.28f), false},
                         {"left_wrist", vec3(0.06f, -0.97f, -0.2f), false}});
    } else if (family == "hand") {
        const std::vector<ForgeSphere> rest = mannequinRig(*findMannequinFigure("hand"));
        auto curl = [&](std::vector<ForgeSphere>& s, const std::string& n) {
            forgesphereAim(s, forgesphereNamed(s, n + "_2"), vec3(0, 0.05f, 1), none);
            forgesphereAim(s, forgesphereNamed(s, n + "_3"), vec3(0, -1, 0.1f), none);
            forgesphereAim(s, forgesphereNamed(s, n + "_tip"), vec3(0, -0.5f, -0.85f), none);
        };
        auto thumbIn = [&](std::vector<ForgeSphere>& s) {
            forgesphereAim(s, forgesphereNamed(s, "thumb_3"), vec3(-0.6f, 0.3f, 0.75f), none);
            forgesphereAim(s, forgesphereNamed(s, "thumb_tip"), vec3(-0.9f, -0.2f, 0.3f), none);
        };
        out.push_back(mannequinPoseOf(rest, "Open"));
        std::vector<ForgeSphere> fist = rest;
        for (const char* n : {"index", "middle", "ring", "pinky"}) curl(fist, n);
        thumbIn(fist);
        out.push_back(mannequinPoseOf(fist, "Fist"));
        std::vector<ForgeSphere> point = rest;
        for (const char* n : {"middle", "ring", "pinky"}) curl(point, n);
        thumbIn(point);
        out.push_back(mannequinPoseOf(point, "Point"));
    }
    for (MannequinPose& p : out) p.family = family;
    return out;
}

} // namespace

const std::vector<MannequinPose>& mannequinStarterPoses(const std::string& family) {
    static std::map<std::string, std::vector<MannequinPose>> cache; // (a map's elements never move)
    static std::mutex lock;
    std::lock_guard<std::mutex> guard(lock);
    auto it = cache.find(family);
    if (it == cache.end()) it = cache.emplace(family, makeStarterPoses(family)).first;
    return it->second;
}

const MannequinPose* findStarterPose(const std::string& family, std::string_view name) {
    const std::string want = squashed(name);
    for (const MannequinPose& p : mannequinStarterPoses(family))
        if (squashed(p.name) == want) return &p;
    return nullptr;
}

std::string mannequinFilePath(const std::string& dir, const MannequinFigure& f) {
    return pathToUtf8(pathFromUtf8(dir) / pathFromUtf8(std::string(f.id) + kProjectExtension));
}

bool writeMannequinFiles(const std::string& dir, std::string& error) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(pathFromUtf8(dir), ec);
    if (ec) return error = "Cannot create " + dir + ": " + ec.message(), false;
    for (const MannequinFigure& f : mannequinFigures()) {
        const std::string path = mannequinFilePath(dir, f);
        if (fs::exists(pathFromUtf8(path), ec)) continue;
        Document doc;
        doc.setMesh(forgesphereMesh(mannequinRig(f), true), f.name);
        // Written next to it and renamed, so a thumbnail worker never reads half a file.
        const std::string tmp = path + ".part" + kProjectExtension;
        if (!saveProject(tmp, doc, error)) return false;
        if (!replaceFile(pathFromUtf8(tmp), pathFromUtf8(path), error)) return false;
    }
    return true;
}

const MannequinFigure* mannequinForPath(const std::string& dir, const std::string& path) {
    if (dir.empty() || path.empty()) return nullptr;
    const auto p = pathFromUtf8(path).lexically_normal();
    auto d = pathFromUtf8(dir).lexically_normal();
    if (!d.has_filename()) d = d.parent_path(); // a trailing separator
    if (p.parent_path() != d) return nullptr;
    for (const MannequinFigure& f : mannequinFigures())
        if (pathToUtf8(p.filename()) == std::string(f.id) + kProjectExtension) return &f;
    return nullptr;
}

namespace {

constexpr const char* kNotForgeSphere = "The active Part is not a Forge Sphere Part (mannequin_insert adds a mannequin)";

int jointArg(const std::vector<ForgeSphere>& s, const std::string& text) {
    if (text.empty()) return -1;
    if (std::all_of(text.begin(), text.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); })) {
        const long i = std::strtol(text.c_str(), nullptr, 10);
        return i >= 0 && size_t(i) < s.size() ? int(i) : -1;
    }
    return forgesphereNamed(s, text);
}

std::string jointList(const std::vector<ForgeSphere>& s) {
    std::string out;
    for (const ForgeSphere& z : s)
        if (!z.name.empty()) out += (out.empty() ? "" : ", ") + z.name;
    return out;
}

std::string poseList(const std::string& family) {
    std::string out;
    for (const MannequinPose& p : mannequinStarterPoses(family)) out += (out.empty() ? "" : ", ") + p.name;
    return out;
}

} // namespace

void registerMannequinCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    std::string figures;
    for (const MannequinFigure& f : mannequinFigures()) figures += (figures.empty() ? "" : ", ") + std::string(f.id);
    reg.add({"mannequin_insert",
             "Mannequins: add a ready-made posable figure as a new Forge Sphere Part with named joints, and make it "
             "active. Pose it with pose_set, see the skin with forgesphere_preview, and forgesphere_make_mesh turns "
             "it into a sculptable Part.",
             {{"figure", T::String, "Which figure: " + figures + " (default body-neutral).", false},
              {"size", T::Number,
               "Its longest side in scene units (default: as tall as the visible scene, or 2 in an empty one).", false},
              {"pose", T::String, "A starter pose to put it in (body: A-pose, T-pose, Standing, Sitting, Walking; hand: Open, Fist, Point).",
               false},
              {"name", T::String, "Part name (default: the figure's name).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const MannequinFigure* f = findMannequinFigure(argString(a, "figure", "body-neutral"));
                 if (!f) return {false, "Unknown figure; use one of the figures mannequin_list names"};
                 // Placed beside what is shown, as tall as it; an empty scene gets it at the centre.
                 const AABB shown = doc.visibleBounds();
                 const bool scene = shown.valid() && shown.max.y - shown.min.y > 1e-6f;
                 float size = float(argNumber(a, "size", scene ? double(shown.max.y - shown.min.y) : 2.0));
                 if (!(size > 0.0f) || !std::isfinite(size)) return {false, "size must be above 0"};
                 std::vector<ForgeSphere> s = mannequinRig(*f, size);
                 if (a.contains("pose")) {
                     const MannequinPose* p = findStarterPose(f->family, argString(a, "pose"));
                     if (!p) return {false, "No starter pose by that name for this figure (" + poseList(f->family) + ")"};
                     mannequinApplyPose(s, *p);
                 }
                 const AABB own = forgesphereBounds(s);
                 vec3 by(0.0f, -(own.max.y - own.min.y) * 0.5f, 0.0f);
                 if (scene)
                     by = vec3(shown.max.x - own.min.x + 0.1f * size, shown.min.y - own.min.y, (shown.min.z + shown.max.z) * 0.5f);
                 // The armature stays centred on its own x = 0 (Symmetry mirrors there); the Part's transform places it.
                 const std::string name = doc.uniquePartName(argString(a, "name", f->name));
                 doc.addPart(forgesphereMesh(s, false), name);
                 doc.activePartInfo().transform = glm::translate(glm::mat4(1.0f), by);
                 return {true, "Added mannequin \"" + name + "\" (" + std::to_string(s.size()) + " joints: " + jointList(s) + ")"};
             }});
    reg.add({"mannequin_list",
             "Mannequins: list the figures mannequin_insert adds, and for the active Part (a mannequin) its joints and "
             "the starter poses that fit it.",
             {},
             [](Document& doc, const Args&) -> CommandResult {
                 std::string out = "Figures:";
                 for (const MannequinFigure& f : mannequinFigures())
                     out += "\n" + std::string(f.id) + " (" + f.name + "): " + f.description;
                 const auto& s = doc.mesh.forgespheres;
                 if (!s.empty()) {
                     const std::string family = mannequinFamily(s);
                     out += "\nActive Part joints: " + (jointList(s).empty() ? std::string("none named") : jointList(s));
                     if (!family.empty()) out += "\nStarter poses (" + family + "): " + poseList(family);
                 }
                 return {true, out};
             }});
    reg.add({"pose_set",
             "Mannequins: pose the active Forge Sphere Part. Give exactly one of `pose` (a starter pose), `path` (a pose "
             "file), `json` (pose text) to apply a whole pose, or `joint`: with dx,dy,dz to point it that way from its "
             "parent, or with `turn` to turn it (and everything growing from it) about its parent. Link lengths stay; "
             "children follow. One undo step.",
             {{"pose", T::String, "Starter pose name (body: A-pose, T-pose, Standing, Sitting, Walking; hand: Open, Fist, Point).", false},
              {"path", T::String, "A pose file (.sfpose) to apply.", false},
              {"json", T::String, "A pose as JSON text (what pose_save gives).", false},
              {"joint", T::String, "Joint name (\"left_elbow\") or sphere index.", false},
              {"dx", T::Number, "With dy, dz: the direction the joint points from its parent.", false},
              {"dy", T::Number, "See dx.", false},
              {"dz", T::Number, "See dx.", false},
              {"turn", T::Number, "Degrees (at most 3600 either way) to turn the joint's branch about its parent.", false},
              {"ax", T::Number, "With ay, az: the axis for `turn` (default: along the joint's link, a twist).", false},
              {"ay", T::Number, "See ax.", false},
              {"az", T::Number, "See ax.", false},
              {"symmetry", T::String, "\"x\": the joint's left/right twin mirrors it.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 std::vector<ForgeSphere> s = doc.mesh.forgespheres;
                 if (s.empty()) return {false, kNotForgeSphere};
                 const int sources = int(a.contains("pose")) + int(a.contains("path")) + int(a.contains("json")) + int(a.contains("joint"));
                 if (sources != 1) return {false, "Give exactly one of pose, path, json or joint"};
                 const bool dir = a.contains("dx") || a.contains("dy") || a.contains("dz");
                 const bool turn = a.contains("turn"), axisGiven = a.contains("ax") || a.contains("ay") || a.contains("az");
                 if (!a.contains("joint") && (dir || turn || axisGiven)) return {false, "dx/dy/dz and turn go with joint"};
                 // A vector from three number arguments: finite and not of zero length, else refused (never normalised).
                 auto vecArg = [&](const char* x, const char* y, const char* z, vec3& out) {
                     out = vec3(float(argNumber(a, x, 0.0)), float(argNumber(a, y, 0.0)), float(argNumber(a, z, 0.0)));
                     return finite3(out) && glm::length(out) > 1e-9f;
                 };
                 std::string message;
                 if (!a.contains("joint")) {
                     MannequinPose pose;
                     std::string err;
                     const std::string family = mannequinFamily(s);
                     if (a.contains("pose")) {
                         const MannequinPose* p = findStarterPose(family, argString(a, "pose"));
                         if (!p) return {false, "No starter pose by that name for this figure (" + poseList(family) + ")"};
                         pose = *p;
                     } else if (a.contains("path")) {
                         if (!loadMannequinPose(argString(a, "path"), pose, err)) return {false, err};
                     } else {
                         const std::string text = argString(a, "json");
                         if (text.size() > kPoseMaxBytes) return {false, "json: too big for a pose"};
                         Json j;
                         if (!Json::parseStrict(text, j, err) || !mannequinPoseFromJson(j, pose, err)) return {false, "json: " + err};
                     }
                     if (!pose.family.empty() && !family.empty() && pose.family != family)
                         return {false, "That pose is for a " + pose.family + " figure; this one is a " + family};
                     int unknown = 0;
                     for (const auto& [name, d] : pose.joints) unknown += forgesphereNamed(s, name) < 0;
                     const int set = mannequinApplyPose(s, pose);
                     if (set == 0) return {false, "None of the pose's joints is in this figure (its joints: " + jointList(s) + ")"};
                     message = "Posed \"" + pose.name + "\": " + std::to_string(set) + " joints";
                     if (unknown > 0) message += " (" + std::to_string(unknown) + " joints not in this figure)";
                 } else {
                     const int i = jointArg(s, argString(a, "joint"));
                     if (i < 0) return {false, "joint must be a joint name or index (" + jointList(s) + ")"};
                     const std::string sym = argString(a, "symmetry");
                     const Symmetry symmetry{sym.find_first_of("xX") != std::string::npos, false, false};
                     const std::string label = s[size_t(i)].name.empty() ? "sphere " + std::to_string(i) : s[size_t(i)].name;
                     if (dir == turn) return {false, "joint needs dx,dy,dz or turn (one of them)"};
                     if (dir) {
                         vec3 d;
                         if (!vecArg("dx", "dy", "dz", d)) return {false, "dx, dy, dz must be finite and not all 0"};
                         if (!forgesphereAim(s, i, d, symmetry)) return {false, "The root has no parent to point from"};
                         message = "Pointed " + label + " along " + fmt3(glm::normalize(d));
                     } else {
                         const double deg = argNumber(a, "turn", 0.0);
                         if (!std::isfinite(deg) || std::abs(deg) > 3600.0) return {false, "turn must be finite, at most 3600 degrees"};
                         const vec3 pivot = i == 0 ? s[0].center : s[size_t(s[size_t(i)].parent)].center;
                         vec3 axis = i == 0 ? vec3(0, 1, 0) : s[size_t(i)].center - pivot;
                         if (axisGiven && !vecArg("ax", "ay", "az", axis)) return {false, "ax, ay, az must be finite and not all 0"};
                         if (!forgesphereRotateBranch(s, i, pivot, axis, float(glm::radians(deg)), symmetry))
                             return {false, "The joint sits on its parent: there is no link to turn about"};
                         message = "Turned " + label + " by " + std::to_string(std::lround(deg)) + " degrees";
                     }
                 }
                 doc.replaceMeshUndoable(forgesphereMesh(s, doc.mesh.forgespherePreview), "Mannequin pose");
                 return {true, message};
             }});
    reg.add({"pose_save",
             "Mannequins: the active Forge Sphere Part's pose (the direction of every named joint) as JSON, which "
             "pose_set json= applies to this or another figure of the same kind; with `path`, also saved to that file.",
             {{"name", T::String, "Pose name (default \"Pose\").", false},
              {"path", T::String, "Save it to this file (.sfpose).", false},
              {"overwrite", T::Bool, "Replace a file already at `path` (default false).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const auto& s = doc.mesh.forgespheres;
                 if (s.empty()) return {false, kNotForgeSphere};
                 const MannequinPose pose = mannequinPoseOf(s, argString(a, "name", "Pose"));
                 if (pose.joints.empty()) return {false, "The active Part has no named joints to save a pose of"};
                 const std::string text = mannequinPoseToJson(pose).dump();
                 if (a.contains("path")) {
                     std::string err;
                     std::error_code ec;
                     if (!argBool(a, "overwrite", false) && std::filesystem::exists(pathFromUtf8(argString(a, "path")), ec))
                         return {false, "A file is already at " + argString(a, "path") + " (overwrite=true replaces it)"};
                     if (!saveMannequinPose(argString(a, "path"), pose, err)) return {false, err};
                     return {true, "Saved pose \"" + pose.name + "\" (" + std::to_string(pose.joints.size()) + " joints) to " +
                                       argString(a, "path") + "\n" + text};
                 }
                 return {true, text};
             }});
}

} // namespace sf
