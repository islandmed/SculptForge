// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/TubeRing.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/Tube.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <unordered_map>

namespace sf {

using glm::vec3;

namespace {

constexpr size_t kMaxSectionTriangles = 60000000; // (a ring on a bigger model than this is refused: the pass reads every vertex)

struct SectionPoint {
    vec3 position{0.0f}, normal{0.0f};
};

uint64_t edgeKey(uint32_t a, uint32_t b) { return (uint64_t(std::min(a, b)) << 32) | std::max(a, b); }

} // namespace

TubeSection tubeSectionLoop(const Document& doc, int part, const vec3& planePoint, const vec3& planeNormal, const vec3* seed, float outward) {
    TubeSection out;
    if (part < 0) part = doc.activePart;
    if (part < 0 || part >= doc.partCount()) {
        out.error = "Ring: no such Part";
        return out;
    }
    const float nl = glm::length(planeNormal);
    if (!(nl > 1e-9f) || !std::isfinite(nl)) {
        out.error = "Ring: the line has no direction";
        return out;
    }
    const vec3 n = planeNormal / nl;
    const Mesh& m = doc.partMesh(part);
    if (m.triangleCount() == 0 || !m.tube.empty() || !m.forgespheres.empty()) {
        out.error = "Ring: needs a Part with faces (a curve or tube has none to slice)";
        return out;
    }
    if (m.triangleCount() > kMaxSectionTriangles) {
        out.error = "Ring: that Part is too big to slice";
        return out;
    }
    const Part& p = doc.parts[size_t(part)];
    const glm::mat4 place = p.transform;
    const glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(place)));
    const bool moved = p.moved();
    const size_t nv = m.positions.size();
    const bool haveNormals = m.normals.size() == nv;
    std::vector<float> dist(nv);
    std::vector<vec3> world(moved ? nv : 0);
    for (size_t i = 0; i < nv; ++i) {
        const vec3 w = moved ? vec3(place * glm::vec4(m.positions[i], 1.0f)) : m.positions[i];
        if (moved) world[i] = w;
        dist[i] = glm::dot(w - planePoint, n);
    }
    const auto at = [&](uint32_t v) { return moved ? world[v] : m.positions[v]; };
    const auto normalAt = [&](uint32_t v, const glm::uvec3& t) {
        if (haveNormals) return moved ? glm::normalize(normalMat * m.normals[v]) : m.normals[v];
        vec3 f = glm::cross(at(t.y) - at(t.x), at(t.z) - at(t.x));
        return glm::length(f) > 0.0f ? glm::normalize(f) : vec3(0.0f);
    };
    // Each triangle the plane crosses gives a segment between two points on its edges; a point is shared by the two triangles
    // of its edge, so the segments join into loops.
    std::vector<SectionPoint> pts;
    std::unordered_map<uint64_t, uint32_t> ids;
    std::vector<std::pair<uint32_t, uint32_t>> segs;
    const auto pointOn = [&](uint32_t a, uint32_t b, const glm::uvec3& t) {
        const uint64_t key = edgeKey(a, b);
        const auto it = ids.find(key);
        if (it != ids.end()) return it->second;
        const float da = dist[a], db = dist[b];
        const float s = da / (da - db); // (opposite sides: the denominator is not 0)
        SectionPoint sp;
        sp.position = at(a) + (at(b) - at(a)) * s;
        const vec3 nn = normalAt(a, t) * (1.0f - s) + normalAt(b, t) * s;
        sp.normal = glm::length(nn) > 1e-12f ? glm::normalize(nn) : vec3(0.0f);
        pts.push_back(sp);
        ids.emplace(key, uint32_t(pts.size() - 1));
        return uint32_t(pts.size() - 1);
    };
    for (uint32_t ti = 0; ti < m.triangles.size(); ++ti) {
        if (m.triangleHidden(ti)) continue;
        const glm::uvec3 t = m.triangles[ti];
        const bool s0 = dist[t.x] >= 0.0f, s1 = dist[t.y] >= 0.0f, s2 = dist[t.z] >= 0.0f;
        if (s0 == s1 && s1 == s2) continue;
        uint32_t cut[2];
        int k = 0;
        for (int e = 0; e < 3 && k < 2; ++e) {
            const uint32_t a = t[e], b = t[(e + 1) % 3];
            if ((dist[a] >= 0.0f) != (dist[b] >= 0.0f)) cut[k++] = pointOn(a, b, t);
        }
        if (k == 2 && cut[0] != cut[1]) segs.push_back({cut[0], cut[1]});
    }
    if (segs.empty()) {
        out.error = "Ring: the line doesn't cross the model";
        return out;
    }
    std::vector<std::vector<uint32_t>> next(pts.size()); // segment indices at each point
    for (uint32_t s = 0; s < segs.size(); ++s) next[segs[s].first].push_back(s), next[segs[s].second].push_back(s);
    std::vector<uint8_t> used(segs.size(), 0);
    std::vector<std::vector<uint32_t>> loops;
    size_t open = 0;
    for (uint32_t s0 = 0; s0 < segs.size(); ++s0) {
        if (used[s0]) continue;
        std::deque<uint32_t> chain{segs[s0].first, segs[s0].second}; // (grows at both ends)
        used[s0] = 1;
        // Forward from the end, then (when it did not close) backward from the start.
        bool closed = false;
        for (int pass = 0; pass < 2 && !closed; ++pass) {
            for (;;) {
                const uint32_t tip = pass == 0 ? chain.back() : chain.front();
                uint32_t found = UINT32_MAX;
                for (const uint32_t s : next[tip])
                    if (!used[s]) { found = s; break; }
                if (found == UINT32_MAX) break;
                used[found] = 1;
                const uint32_t other = segs[found].first == tip ? segs[found].second : segs[found].first;
                if (pass == 0) chain.push_back(other);
                else chain.push_front(other);
                if (chain.front() == chain.back()) {
                    closed = true;
                    break;
                }
            }
        }
        if (closed && chain.size() > 3) {
            chain.pop_back();
            loops.emplace_back(chain.begin(), chain.end());
        } else {
            ++open;
        }
    }
    if (loops.empty()) {
        out.error = open ? "Ring: the section is open (a hole in the model); close it first" : "Ring: the line doesn't wrap round the model";
        return out;
    }
    out.loops = int(loops.size());
    const auto loopLength = [&](const std::vector<uint32_t>& l) {
        float len = 0.0f;
        for (size_t i = 0; i < l.size(); ++i) len += glm::distance(pts[l[i]].position, pts[l[(i + 1) % l.size()]].position);
        return len;
    };
    size_t best = 0;
    float bestScore = seed ? std::numeric_limits<float>::max() : -1.0f;
    for (size_t li = 0; li < loops.size(); ++li) {
        float score;
        if (seed) {
            score = std::numeric_limits<float>::max();
            for (size_t i = 0; i < loops[li].size(); ++i) { // (to the loop's line, not only its points: a coarse mesh)
                const vec3 a = pts[loops[li][i]].position, ab = pts[loops[li][(i + 1) % loops[li].size()]].position - a;
                const float t = glm::clamp(glm::dot(*seed - a, ab) / std::max(glm::dot(ab, ab), 1e-20f), 0.0f, 1.0f);
                score = std::min(score, glm::distance(a + ab * t, *seed));
            }
            if (score < bestScore) bestScore = score, best = li;
        } else {
            score = loopLength(loops[li]);
            if (score > bestScore) bestScore = score, best = li;
        }
    }
    const std::vector<uint32_t>& loop = loops[best];
    out.points.reserve(loop.size());
    for (const uint32_t v : loop) out.points.push_back(pts[v].position + pts[v].normal * outward);
    return out;
}

bool tubeRingCross(float length, float step, const std::function<bool(float, int&, vec3&)>& pick, int& part, vec3& hit) {
    if (!(length > 0.0f) || !(step > 0.0f)) return false;
    const int samples = std::max(2, int(std::ceil(std::min(length / step, 4000.0f))) + 1);
    std::vector<vec3> run;
    int runPart = -1, runStart = 0;
    float best = std::numeric_limits<float>::max();
    for (int i = 0; i <= samples; ++i) {
        int p = -1;
        vec3 at(0.0f);
        if (i == samples || !pick(float(i) / float(samples - 1), p, at)) p = -1;
        if (p != runPart) {
            if (runPart >= 0) {
                const float middle = 0.5f * float(runStart + i - 1) / float(samples - 1);
                if (std::abs(middle - 0.5f) < best) {
                    best = std::abs(middle - 0.5f);
                    part = runPart;
                    hit = run[run.size() / 2];
                }
            }
            run.clear();
            runPart = p;
            runStart = i;
        }
        if (p >= 0) run.push_back(at);
    }
    return best < std::numeric_limits<float>::max();
}

bool tubeRingPlane(const vec3& a, const vec3& b, const vec3& view, vec3& point, vec3& normal) {
    const vec3 line = b - a;
    const float ll = glm::length(line), vl = glm::length(view);
    if (!(ll > 1e-9f) || !(vl > 1e-9f)) return false;
    const vec3 c = glm::cross(view / vl, line / ll);
    const float cl = glm::length(c);
    if (!(cl > 1e-4f)) return false; // (the line runs along the view: no plane)
    point = (a + b) * 0.5f;
    normal = c / cl;
    return true;
}

CommandResult tubeRing(Document& doc, const TubeSection& section, TubeShape shape, float radius, float spacing, const std::string& name, int* edited,
                       bool select) {
    if (section.points.size() < 3) return {false, section.error.empty() ? "Ring: nothing to wrap" : section.error};
    if (!(radius > 0.0f) || !std::isfinite(radius)) return {false, "Ring: the radius must be above 0"};
    std::vector<TubePoint> samples;
    samples.reserve(section.points.size() + 1);
    for (const vec3& p : section.points) samples.push_back({p, radius});
    samples.push_back(samples.front()); // (closes the loop)
    shape.points = tubeFromStroke(samples, 0.0f, kTubeStrokePoints, spacing);
    if (shape.points.size() < 3) return {false, "Ring: the section is smaller than the tube"};
    shape.points.back().position = shape.points.front().position; // (resampling kept the ends; make sure the loop closes exactly)
    shape.points.back().radius = shape.points.front().radius;
    shape.straight = false;
    // Symmetry X mirrors a ring only when the whole loop is on one side (round an arm: both arms get one). A loop that crosses
    // the mirror already goes round both halves, and its copy would lie on top of it or cut across it.
    float xmin = std::numeric_limits<float>::max(), xmax = -xmin;
    for (const TubePoint& p : shape.points) {
        xmin = std::min(xmin, p.position.x);
        xmax = std::max(xmax, p.position.x);
    }
    if (xmin <= radius && xmax >= -radius) shape.mirrorX = false;
    const CommandResult r = tubeAdd(doc, shape, false, name.empty() ? (shape.curve ? "Curve" : "Tube") : name, edited, select);
    if (!r.ok) return r;
    return {true, std::string("Ring: ") + (shape.curve ? "a Curve" : "a Tube") + " round the model, " + std::to_string(shape.points.size() - 1) + " points"};
}

void registerTubeRingCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"tube_ring",
             "Ring round the model: the plane through plane_point with plane_normal slices the model (the Part, default the active one) and the "
             "closed section becomes a new Tube (or Curve) Part, moved a little outward so it lies on the skin. In the app: Draw Tube, Shift+drag a "
             "line across the model (the plane goes through the line and the view direction). One undo step.",
             {{"plane_point", T::String, "A point on the plane, \"x,y,z\".", true},
              {"plane_normal", T::String, "The plane's normal, \"x,y,z\".", true},
              {"part", T::String, "The Part to slice (name or index; default the active Part).", false},
              {"near", T::String, "\"x,y,z\": with several loops, the one nearest this point (default: the longest).", false},
              {"radius", T::Number, "The tube's radius (default 2% of the section's length).", false},
              {"outward", T::Number, "How far out along the surface the ring lies, in radii (default 0.15).", false},
              {"spacing", T::Number, "Points apart, in radii (default 1.25).", false},
              {"curve", T::Bool, "Make a Curve Part (a guide line) instead of a tube (default false).", false},
              {"select", T::Bool, "Make it the active Part (default false).", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 const auto vec = [&](const char* key, vec3& v) {
                     std::vector<TubePoint> p;
                     std::string err;
                     const std::string text = argString(a, key);
                     if (text.empty() || !parseTubePoints(text, 1.0f, p, err) || p.size() != 1) return false;
                     v = p[0].position;
                     return true;
                 };
                 vec3 point, normal, near;
                 if (!vec("plane_point", point) || !vec("plane_normal", normal)) return {false, "Ring: plane_point and plane_normal are \"x,y,z\""};
                 const bool haveNear = vec("near", near);
                 int part = doc.activePart;
                 if (const std::string which = argString(a, "part"); !which.empty()) {
                     part = doc.findPart(which);
                     if (part < 0) {
                         char* end = nullptr;
                         const long v = std::strtol(which.c_str(), &end, 10);
                         if (end != which.c_str() && *end == 0) part = int(v);
                     }
                 }
                 TubeSection first = tubeSectionLoop(doc, part, point, normal, haveNear ? &near : nullptr, 0.0f);
                 if (first.points.size() < 3) return {false, first.error};
                 float length = 0.0f;
                 for (size_t i = 0; i < first.points.size(); ++i) length += glm::distance(first.points[i], first.points[(i + 1) % first.points.size()]);
                 float radius = float(argNumber(a, "radius", 0.0));
                 if (!(radius > 0.0f)) radius = 0.02f * length;
                 const float outward = float(argNumber(a, "outward", 0.15)) * radius;
                 const TubeSection section = tubeSectionLoop(doc, part, point, normal, haveNear ? &near : nullptr, outward);
                 TubeShape shape;
                 shape.curve = argBool(a, "curve", false);
                 return tubeRing(doc, section, shape, radius, float(argNumber(a, "spacing", 1.25)), "Ring", nullptr, argBool(a, "select", false));
             }});
}

} // namespace sf
