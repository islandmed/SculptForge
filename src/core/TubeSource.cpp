// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/TubeSource.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/Tube.h"
#include "core/UndoBatch.h"

#include <algorithm>
#include <vector>
#include <cmath>
#include <cstring>
#include <set>

namespace sf {

using glm::vec3;

namespace {

struct Hasher {
    uint64_t h = 1469598103934665603ull;
    void bytes(const void* p, size_t n) {
        const unsigned char* c = static_cast<const unsigned char*>(p);
        size_t i = 0;
        for (; i + 8 <= n; i += 8) {
            uint64_t w;
            std::memcpy(&w, c + i, 8);
            h = (h ^ w) * 1099511628211ull;
            h ^= h >> 29;
        }
        for (; i < n; ++i) h = (h ^ c[i]) * 1099511628211ull;
    }
    template <class T> void add(const T& v) { bytes(&v, sizeof v); }
};

// The tube as built: its points, faces' count and the attributes a hand edit changes (a sculpt moves positions; paint, a mask
// and face groups are the user's too: a sweep again would lose them).
uint64_t builtHash(const Mesh& m) {
    Hasher h;
    h.add(m.positions.size());
    h.add(m.triangles.size());
    if (!m.positions.empty()) h.bytes(m.positions.data(), m.positions.size() * sizeof(vec3));
    h.add(m.colors.size());
    if (!m.colors.empty()) h.bytes(m.colors.data(), m.colors.size() * sizeof(vec3));
    h.add(m.mask.size());
    if (!m.mask.empty()) h.bytes(m.mask.data(), m.mask.size() * sizeof(float));
    h.add(m.facegroups.size());
    if (!m.facegroups.empty()) h.bytes(m.facegroups.data(), m.facegroups.size() * sizeof(uint32_t));
    return h.h;
}

// A curve and every setting that changes the sweep.
uint64_t shapeHash(const Document& doc, int curvePart) {
    const TubeShape& t = doc.partMesh(curvePart).tube;
    Hasher h;
    h.add(doc.parts[size_t(curvePart)].id);
    h.add(t.points.size());
    for (const TubePoint& p : t.points) h.add(p.position), h.add(p.radius), h.add(p.sharp), h.add(p.twist), h.add(p.spin), h.add(p.spread), h.add(p.handles), h.add(p.hin), h.add(p.hout);
    h.add(t.flatCaps), h.add(t.mirrorX), h.add(t.edge), h.add(int(t.profile)), h.add(t.thickness), h.add(t.corner), h.add(t.starPoints);
    h.add(t.roll), h.add(t.up), h.add(t.taperStart), h.add(t.taperEnd), h.add(t.twist), h.add(t.spin), h.add(t.strands), h.add(t.spread), h.add(t.plait);
    h.add(t.straight), h.add(int(t.along)), h.add(t.twistEnd), h.add(t.spinEnd), h.add(t.spreadEnd), h.add(t.subdiv);
    h.add(doc.parts[size_t(curvePart)].transform);
    return h.h;
}

// Where Part `i`'s history stands: a stroke, a mask, paint or a command each leave a step there.
uint64_t historyMark(const Document& doc, int i) {
    const UndoStack& u = doc.checkedOut(i) ? doc.undo : doc.parts[size_t(i)].data->undo;
    Hasher h;
    h.add(doc.historyEpoch), h.add(u.topSeq()), h.add(u.redoCount()), h.add(u.redoCount() ? u.redoStep(0)->seq : uint64_t(0));
    return h.h;
}

bool isKeptCurve(const Document& doc, int i) {
    return i >= 0 && i < doc.partCount() && !doc.partMesh(i).tube.empty() && doc.partMesh(i).tube.curve;
}

// The tube a kept curve sweeps: plain quads, or even triangles when it was baked with Even edges.
Mesh sweepFrom(const TubeShape& curve, const TubeSourceLink& link, bool preview) {
    TubeShape s = curve;
    s.curve = false;
    Mesh m = link.baked && link.uniform ? tubeSweep(s, true) : tubeMesh(s, preview ? kTubePreviewTriangles : 0);
    if (m.triangleCount() == 0) return m;
    if (link.baked) m.tube = {};
    else m.tube = s;
    return m;
}

void seal(Mesh& m, TubeSourceLink link, uint64_t fingerprint) {
    link.fingerprint = fingerprint;
    link.meshHash = builtHash(m);
    link.follow = true;
    m.tubeSource = link;
}

// Runs `edit` with part `i` the active one, and puts the selection back (a Part's history is its own).
template <class F> void withActive(Document& doc, int i, F&& edit) {
    const uint32_t was = doc.activePartInfo().id;
    if (!doc.checkedOut(i)) doc.selectPart(i);
    edit();
    const int back = doc.partIndex(was);
    if (back >= 0 && back < doc.partCount() && !doc.checkedOut(back)) doc.selectPart(back);
}

// Whether tube Part `i` was moved, turned or scaled as a whole since kept curve `k`'s points were where it is.
bool movedAway(const Document& doc, int i, int k) {
    const PartFrame& f = doc.partMesh(i).frame;
    const TubeShape& s = doc.partMesh(k).tube;
    return f.linear != s.placedLinear || f.origin != s.placedOrigin || doc.parts[size_t(i)].transform != doc.parts[size_t(k)].transform;
}

// The kept curve follows its tube there (points, radii, the cross-section's direction). Not an undo step: the mesh and
// frame the tube has decide, so undoing the move brings the curve back the same way. False: it cannot (a mirrored tube
// moved off its mirror line).
bool carryCurve(Document& doc, int i, int k) {
    const PartFrame to = doc.partMesh(i).frame;
    TubeShape s = doc.partMesh(k).tube;
    if (to.linear != s.placedLinear || to.origin != s.placedOrigin) {
        if (!(std::abs(glm::determinant(s.placedLinear)) > 1e-12f)) return false;
        const glm::mat3 turn = to.linear * glm::inverse(s.placedLinear);
        const vec3 shift = to.origin - turn * s.placedOrigin;
        const float det = glm::determinant(turn), size = std::cbrt(std::abs(det));
        if (!(size > 0.0f) || !std::isfinite(size)) return false;
        if (s.mirrorX) {
            const float off = std::max({std::abs(turn[0][1]), std::abs(turn[0][2]), std::abs(turn[1][0]), std::abs(turn[2][0])});
            if (off > 1e-4f * size || std::abs(shift.x) > 1e-4f) return false;
        }
        bool turns = false;
        for (int c = 0; c < 3; ++c)
            for (int r = 0; r < 3; ++r) turns = turns || std::abs(turn[c][r] / size - (c == r ? 1.0f : 0.0f)) > 1e-5f;
        // (Rope and the older round braid lay their strands from the line's own frame, not from `up`: how far that frame is
        // from the turned one goes into the roll, below. A plait goes by `up`, like a ribbon.)
        const bool strands = turns && (s.profile == TubeShape::Profile::Rope || (s.profile == TubeShape::Profile::Braid && !s.plait));
        const auto startFrame = [](const TubeShape& shape, vec3& tangent) {
            const std::vector<TubeSample> line = tubeCenterline(shape, tubeEdgeLength(shape));
            if (line.empty()) return vec3(0.0f);
            tangent = line[0].tangent;
            return tubeFrames(line, vec3(0.0f))[0];
        };
        vec3 tangent(0.0f);
        const vec3 wasFrame = strands ? turn * startFrame(s, tangent) : vec3(0.0f);
        if (turns && !strands) {
            vec3 up = s.up;
            if (glm::length(up) == 0.0f) { // automatic: the direction it chose where it was turns along
                const std::vector<TubeSample> line = tubeCenterline(s, tubeEdgeLength(s));
                if (!line.empty()) {
                    vec3 base(0.0f);
                    if (s.profile != TubeShape::Profile::Round) base = std::abs(line[0].tangent.z) < 0.9f ? vec3(0, 0, 1) : vec3(0, 1, 0);
                    up = tubeFrames(line, base)[0];
                }
            }
            if (glm::length(turn * up) > 0.0f) s.up = glm::normalize(turn * up);
        }
        for (TubePoint& p : s.points) {
            p.position = turn * p.position + shift;
            p.hin = turn * p.hin, p.hout = turn * p.hout;
            p.radius *= size;
        }
        s.edge *= size;
        if (det < 0.0f) {
            s.roll = -s.roll, s.twist = -s.twist, s.spin = -s.spin, s.twistEnd = -s.twistEnd, s.spinEnd = -s.spinEnd;
            for (TubePoint& p : s.points) p.twist = -p.twist, p.spin = -p.spin;
        }
        if (strands && glm::length(wasFrame) > 0.0f) {
            const vec3 n = startFrame(s, tangent), b = glm::cross(tangent, n);
            s.roll += std::atan2(glm::dot(wasFrame, b), glm::dot(wasFrame, n)) * 180.0f / 3.14159265358979f;
        }
        s.placedLinear = to.linear;
        s.placedOrigin = to.origin;
        Mesh wire = tubeMesh(s);
        if (wire.triangleCount() == 0) return false;
        Mesh& dst = doc.partMesh(k);
        wire.frame = dst.frame;
        wire.selectionSets = dst.selectionSets;
        dst = std::move(wire);
        dst.topologyDirty = true;
        if (doc.checkedOut(k)) doc.bvhDirty = true;
        else doc.parts[size_t(k)].data->bvhDirty = true;
    }
    doc.parts[size_t(k)].transform = doc.parts[size_t(i)].transform;
    doc.modified = true;
    return true;
}

// The same surface and attributes, to within a hair (a moved tube against the sweep of its carried curve).
bool sameSurface(const Mesh& a, const Mesh& b) {
    if (a.positions.size() != b.positions.size() || a.triangles.size() != b.triangles.size() || a.positions.empty()) return false;
    if (a.colors != b.colors || a.mask != b.mask || a.facegroups != b.facegroups) return false;
    AABB box;
    for (const vec3& p : a.positions) box.expand(p);
    const float slack = 1e-4f * std::max(glm::length(box.max - box.min), 1e-3f);
    for (size_t i = 0; i < a.positions.size(); ++i)
        if (glm::distance(a.positions[i], b.positions[i]) > slack) return false;
    return true;
}

} // namespace

uint32_t tubeKeepCurve(Document& doc, TubeShape shape, const std::string& name, uint32_t existing) {
    shape.curve = true;
    if (tubeValidate(shape).size()) return 0;
    if (existing) {
        const int k = doc.partIndex(existing);
        if (isKeptCurve(doc, k)) {
            const TubeShape& old = doc.partMesh(k).tube;
            const bool same = old.points.size() == shape.points.size() &&
                              std::equal(old.points.begin(), old.points.end(), shape.points.begin(), [](const TubePoint& a, const TubePoint& b) {
                                  return a.position == b.position && a.radius == b.radius && a.sharp == b.sharp && a.twist == b.twist && a.spin == b.spin &&
                                         a.spread == b.spread && a.handles == b.handles && a.hin == b.hin && a.hout == b.hout;
                              }) &&
                              old.flatCaps == shape.flatCaps && old.mirrorX == shape.mirrorX && old.edge == shape.edge && old.profile == shape.profile &&
                              old.thickness == shape.thickness && old.corner == shape.corner && old.starPoints == shape.starPoints && old.roll == shape.roll &&
                              old.up == shape.up && old.taperStart == shape.taperStart && old.taperEnd == shape.taperEnd && old.twist == shape.twist &&
                              old.spin == shape.spin && old.along == shape.along && old.twistEnd == shape.twistEnd && old.spinEnd == shape.spinEnd &&
                              old.spreadEnd == shape.spreadEnd && old.subdiv == shape.subdiv && old.strands == shape.strands && old.plait == shape.plait && old.spread == shape.spread && old.straight == shape.straight &&
                              old.placedLinear == shape.placedLinear && old.placedOrigin == shape.placedOrigin;
            if (same) return existing;
            Mesh m = tubeMesh(shape);
            if (m.triangleCount() == 0) return 0;
            withActive(doc, k, [&] { doc.replaceMeshUndoable(std::move(m), "Kept curve"); });
            return existing;
        }
    }
    Mesh m = tubeMesh(shape);
    if (m.triangleCount() == 0) return 0;
    const std::string partName = doc.uniquePartName(name.empty() ? "Curve source" : name);
    int folderIndex = doc.findPartFolder(kKeptCurvesFolder);
    const uint32_t folder = folderIndex >= 0 ? doc.partFolders[size_t(folderIndex)].id : doc.addPartFolder(kKeptCurvesFolder);
    int at = doc.addPart(std::move(m), partName, false, doc.activePart + 1);
    const uint32_t id = doc.parts[size_t(at)].id;
    doc.parts[size_t(at)].visible = false;
    at = doc.setPartFolder(at, folder);
    UndoRecord r; // undo takes the kept curve out again
    r.label = "Keep curve";
    r.part = std::make_shared<PartStep>();
    r.part->id = id;
    r.part->at = at;
    doc.undo.push(std::move(r));
    doc.modified = true;
    return id;
}

void tubeSourceLink(Document& doc, uint32_t curveId, bool baked, bool uniform) {
    const int k = doc.partIndex(curveId);
    if (!isKeptCurve(doc, k)) return;
    TubeSourceLink link;
    link.curve = curveId;
    link.baked = baked;
    link.uniform = uniform;
    seal(doc.mesh, link, shapeHash(doc, k));
}

int tubeSourceTubeOf(const Document& doc, int curvePart) {
    if (curvePart < 0 || curvePart >= doc.partCount()) return -1;
    const uint32_t id = doc.parts[size_t(curvePart)].id;
    for (int i = 0; i < doc.partCount(); ++i)
        if (i != curvePart && doc.partMesh(i).tubeSource.curve == id) return i;
    return -1;
}

CommandResult tubeEditCurve(Document& doc, int i) {
    if (i < 0 || i >= doc.partCount()) return {false, "Edit curve: no such Part"};
    TubeSourceLink link = doc.partMesh(i).tubeSource;
    if (!link.active()) return {false, "Edit curve: this Part was not made from a kept curve (Tube from curve and Bake keep one)"};
    int k = doc.partIndex(link.curve);
    if (!isKeptCurve(doc, k)) return {false, "Edit curve: the kept curve is gone"};
    UndoBatchScope batch;
    std::string note;
    bool relinked = false, onlyMoved = false;
    if (movedAway(doc, i, k)) {
        { // Sculpted, or only moved? The old sweep, taken along by the same move, says. (A sweep of the carried curve
          // can start a rope's thin strands at another corner, which is not sculpting.)
            const TubeShape& was = doc.partMesh(k).tube;
            const PartFrame& to = doc.partMesh(i).frame;
            if (std::abs(glm::determinant(was.placedLinear)) > 1e-12f) {
                Mesh expect = sweepFrom(was, link, false);
                const glm::mat3 turn = to.linear * glm::inverse(was.placedLinear);
                const vec3 shift = to.origin - turn * was.placedOrigin;
                for (vec3& v : expect.positions) v = turn * v + shift;
                onlyMoved = sameSurface(doc.partMesh(i), expect);
                // A copy of an unsculpted tube is compared with that tube itself: turned before it was copied, a rope's
                // mesh is the old sweep turned, which no sweep of the carried curve repeats corner for corner.
                const int first = tubeSourceTubeOf(doc, k);
                if (!onlyMoved && first >= 0 && first != i && doc.partMesh(first).tubeSource.meshHash == builtHash(doc.partMesh(first))) {
                    Mesh original = doc.partMesh(first);
                    for (vec3& v : original.positions) v = turn * v + shift;
                    onlyMoved = sameSurface(doc.partMesh(i), original);
                }
            }
        }
        const int owner = tubeSourceTubeOf(doc, k);
        if (owner != i) { // a moved copy of the tube: it gets a curve of its own, and the first tube keeps this one
            const uint32_t tubeId = doc.parts[size_t(i)].id;
            const TubeShape shape = doc.partMesh(k).tube;
            const std::string name = doc.partMesh(i).tube.empty() ? doc.parts[size_t(i)].name + " source" : doc.parts[size_t(k)].name;
            uint32_t own = 0;
            withActive(doc, i, [&] { own = tubeKeepCurve(doc, shape, name); });
            i = doc.partIndex(tubeId);
            k = doc.partIndex(own);
            if (i < 0 || !isKeptCurve(doc, k)) return {false, "Edit curve: the kept curve is gone"};
            link.curve = own;
            relinked = true;
        }
        if (!carryCurve(doc, i, k))
            return {false, "Edit curve: this mirrored tube was moved off the mirror line, so its curve can't follow; undo the move first"};
    }
    const uint64_t fp = shapeHash(doc, k);
    const bool current = !relinked && link.follow && doc.partMesh(i).tubeSource.meshHash == builtHash(doc.partMesh(i)) && link.fingerprint == fp;
    if (!current) {
        Mesh fresh = sweepFrom(doc.partMesh(k).tube, link, false);
        if (fresh.triangleCount() == 0) return {false, "Edit curve: too long or too fine to sweep; fewer points or a thicker radius"};
        const bool sculpted = !onlyMoved && doc.partMesh(i).tubeSource.meshHash != builtHash(doc.partMesh(i)) && !sameSurface(doc.partMesh(i), fresh);
        seal(fresh, link, fp);
        fresh.frame = doc.partMesh(i).frame;
        withActive(doc, i, [&] {
            const PartFrame at = fresh.frame;
            doc.replaceMeshUndoable(std::move(fresh), "Edit curve");
            doc.mesh.frame = at;
        });
        if (sculpted) note = "; the sculpting on it is replaced (select the tube and undo to bring it back)";
    }
    doc.parts[size_t(k)].visible = true;
    doc.selectPart(k);
    return {true, "Editing the curve of \"" + doc.parts[size_t(i)].name + "\": move, add or resize its points and change its Shape; the tube follows" + note};
}

CommandResult tubeEditCurveDone(Document& doc, int k) {
    if (!isKeptCurve(doc, k)) return {false, "Edit curve: this is not a kept curve"};
    const int t = tubeSourceTubeOf(doc, k);
    doc.parts[size_t(k)].visible = false;
    doc.modified = true;
    if (t >= 0) doc.selectPart(t);
    return {true, t >= 0 ? "The curve is hidden again; \"" + doc.parts[size_t(t)].name + "\" is selected" : "The curve is hidden again"};
}

int tubeSourceRefresh(Document& doc, bool dragging) {
    int built = 0;
    std::set<const PartData*> seen; // (linked Parts share one mesh)
    for (int i = 0; i < doc.partCount(); ++i) {
        Mesh& m = doc.partMesh(i);
        if (!m.tubeSource.active() || !seen.insert(doc.parts[size_t(i)].data.get()).second) continue;
        const TubeSourceLink s = m.tubeSource;
        const int k = doc.partIndex(s.curve);
        if (!isKeptCurve(doc, k) || k == i) {
            if (!s.follow) continue;
            doc.addNotice("Tube \"" + doc.parts[size_t(i)].name + "\": its kept curve is gone, so it is a plain Part now");
            m.tubeSource = {};
            continue;
        }
        if (movedAway(doc, i, k)) { // moved, turned or scaled as a whole (or that undone): the curve goes with it
            if (tubeSourceTubeOf(doc, k) != i) continue; // (a moved copy: Edit curve gives it a curve of its own)
            const bool inStep = shapeHash(doc, k) == s.fingerprint;
            if (!carryCurve(doc, i, k) || !s.follow) continue;
            Mesh& moved = doc.partMesh(i);
            moved.tubeSource.meshHash = builtHash(moved);
            if (inStep) moved.tubeSource.fingerprint = shapeHash(doc, k);
            if (!s.baked) {
                moved.tube = doc.partMesh(k).tube;
                moved.tube.curve = false;
            }
            continue;
        }
        if (!s.follow) continue;
        const uint64_t fp = shapeHash(doc, k);
        const bool preview = dragging;
        const bool stale = !(fp == s.fingerprint || (preview && (fp ^ 1) == s.fingerprint));
        // This runs every frame, and builtHash reads the whole mesh: look for hand edits only when the Part's history moved,
        // and always before sweeping over the tube.
        const uint64_t mark = historyMark(doc, i);
        if (!stale && mark == s.seen) continue;
        if (builtHash(m) != s.meshHash) { // sculpted or painted: it is the user's now (Edit curve still goes back)
            m.tubeSource.follow = false;
            continue;
        }
        m.tubeSource.seen = mark;
        if (!stale) continue;
        Mesh fresh = sweepFrom(doc.partMesh(k).tube, s, preview);
        if (fresh.triangleCount() == 0) continue; // (a curve too long or fine for now: the tube waits)
        seal(fresh, s, preview ? fp ^ 1 : fp);
        const bool active = doc.checkedOut(i);
        Mesh& dst = doc.partMesh(i);
        if (!fresh.selectionSets) fresh.selectionSets = dst.selectionSets;
        fresh.frame = dst.frame;
        dst = std::move(fresh);
        dst.topologyDirty = true;
        if (active) doc.bvhDirty = true;
        else doc.parts[size_t(i)].data->bvhDirty = true;
        doc.modified = true;
        ++built;
    }
    return built;
}

Json tubeSourceToJson(const Mesh& m, const Document& doc) {
    const TubeSourceLink& s = m.tubeSource;
    Json j = Json::object();
    j.set("curve", double(doc.partIndex(s.curve) + 1));
    if (s.baked) j.set("baked", true);
    if (s.uniform) j.set("uniform", true);
    if (s.follow && builtHash(m) == s.meshHash) j.set("follow", true); // (a tube sculpted since the last refresh stands alone)
    return j;
}

TubeSourceLink tubeSourceFromJson(const Json& j) {
    TubeSourceLink s;
    if (!j.isObject()) return s;
    const double c = j["curve"].asNumber(0.0);
    if (!(c >= 1.0 && c <= 100000.0)) return s;
    s.curve = uint32_t(c); // (a list position + 1 until tubeSourceResolveIds)
    s.baked = j["baked"].asBool(false);
    s.uniform = j["uniform"].asBool(false);
    s.follow = j["follow"].asBool(false);
    return s;
}

void tubeSourceResolveIds(Document& doc) {
    for (int i = 0; i < doc.partCount(); ++i) {
        Mesh& m = doc.partMesh(i);
        if (!m.tubeSource.active()) continue;
        const uint32_t pos = m.tubeSource.curve;
        if (pos > uint32_t(doc.partCount()) || !isKeptCurve(doc, int(pos) - 1) || int(pos) - 1 == i) {
            m.tubeSource = {};
            continue;
        }
        m.tubeSource.curve = doc.parts[pos - 1].id;
        m.tubeSource.meshHash = builtHash(m);
        m.tubeSource.fingerprint = shapeHash(doc, int(pos) - 1);
    }
}

namespace {

int partArg(const Document& doc, const Args& a, const char* key, int fallback) {
    const std::string which = argString(a, key);
    if (which.empty()) return a.contains(key) ? int(argNumber(a, key, -1.0)) : fallback;
    int found = doc.findPart(which);
    if (found < 0) {
        char* end = nullptr;
        const long v = std::strtol(which.c_str(), &end, 10);
        if (end != which.c_str() && *end == 0) found = int(v);
    }
    return found;
}

} // namespace

void registerTubeSourceCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    reg.add({"tube_edit_curve",
             "Edit curve: show and select the kept curve a tube (live or baked) was made from. Move, add or resize its points, or change its "
             "Shape settings (tube_set, tube_set_point, ...), and the tube is swept again from it. A tube that was sculpted is swept again "
             "first (one undo step brings the sculpt back). tube_edit_curve_done hides the curve again.",
             {{"part", T::String, "The tube Part (name or index; default: the active Part).", false}},
             [](Document& doc, const Args& a) -> CommandResult { return tubeEditCurve(doc, partArg(doc, a, "part", doc.activePart)); }});
    reg.add({"tube_edit_curve_done",
             "Done editing a kept curve: hide it again (it stays in the Curves folder) and select its tube.",
             {{"part", T::String, "The kept curve (name or index; default: the active Part).", false}},
             [](Document& doc, const Args& a) -> CommandResult { return tubeEditCurveDone(doc, partArg(doc, a, "part", doc.activePart)); }});
}

} // namespace sf
