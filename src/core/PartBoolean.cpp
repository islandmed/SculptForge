// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The scene's Boolean and its commands (see PartBoolean.h).

#include "core/PartBoolean.h"

#include "core/Arrangement.h"
#include "core/Commands.h"
#include "core/Parts.h"
#include "core/Tube.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>

namespace sf {

namespace {

BooleanOp opFor(PartBoolean mode) {
    return mode == PartBoolean::Subtract ? BooleanOp::Subtract
         : mode == PartBoolean::Intersect ? BooleanOp::Intersect
                                          : BooleanOp::Union;
}

BooleanOperand operandOf(const Document& doc, int i, PartBoolean mode, bool light) {
    BooleanOperand o;
    Mesh scratch;
    const Mesh& placed = partPlacedMesh(doc, i, scratch);
    o.mesh.positions = placed.positions;
    o.mesh.triangles = placed.triangles;
    if (!light) {
        o.mesh.quadPartners = placed.quadPartners; // (the quads the Part keeps stay quads in the result)
        o.mesh.facegroups = placed.facegroups;
        o.mesh.colors = placed.colors;
        o.mesh.uvs = placed.uvs;
    }
    o.mode = mode;
    o.blend = doc.parts[size_t(i)].booleanBlend;
    o.partId = doc.parts[size_t(i)].id;
    o.name = doc.parts[size_t(i)].name;
    return o;
}

std::string countText(size_t n) { return std::to_string(n) + (n == 1 ? " triangle" : " triangles"); }

} // namespace

CommandResult commitBooleanMesh(Document& doc, Mesh out, const BooleanInfo& info, size_t count, const std::vector<int>& sources,
                                const char* label) {
    const int last = *std::max_element(sources.begin(), sources.end());
    const uint32_t returnTo = doc.activePartInfo().id;
    const uint32_t folder = doc.parts[size_t(last)].folder;
    const int litsphere = doc.parts[size_t(sources.front())].litsphere; // (the base's own material, as the preview shows it)
    const PartMaterialSet materialSet = doc.parts[size_t(sources.front())].materialSet();
    const size_t triangles = out.triangleCount();
    const int at = doc.addPart(std::move(out), doc.uniquePartName("Boolean"), false, last + 1);
    doc.parts[size_t(at)].folder = folder;
    doc.parts[size_t(at)].litsphere = litsphere;
    doc.parts[size_t(at)].setMaterialSet(materialSet);
    auto step = std::make_shared<PartStep>();
    step->id = doc.parts[size_t(at)].id;
    step->at = at;
    step->returnTo = returnTo;
    for (int i : sources) // (all above `at`: their indices didn't move)
        if (doc.parts[size_t(i)].visible) {
            doc.parts[size_t(i)].visible = false;
            step->hid.push_back(doc.parts[size_t(i)].id);
        }
    doc.selectPart(at);
    UndoRecord r; // in the new Part's history: undo takes it away and shows the sources again
    r.label = label;
    r.part = std::move(step);
    doc.undo.push(std::move(r));
    doc.modified = true;
    std::string msg = std::string(label) + ": " + std::to_string(count) + " Parts -> " + doc.activePartInfo().name + ", " +
                      countText(triangles);
    msg += info.voxel ? " (voxel: " + info.exactError + ")" : info.blendMoved > 0 ? " (exact, blended)" : " (exact)";
    return {true, msg};
}

namespace {

// The new Part from `operands` (Parts `sources`), as Make Boolean Mesh and boolean_parts make it.
CommandResult addBooleanPart(Document& doc, std::vector<BooleanOperand> operands, const std::vector<int>& sources,
                             const BooleanSceneOptions& options, const char* label) {
    const size_t count = operands.size();
    Mesh out;
    std::string error;
    BooleanInfo info;
    if (!combineOperands(std::move(operands), options, out, error, &info)) return {false, error};
    return commitBooleanMesh(doc, std::move(out), info, count, sources, label);
}

} // namespace

bool booleanOptionsFromArgs(const Args& a, BooleanSceneOptions& o, std::string& error) {
    o.weld = argBool(a, "weld", o.weld);
    o.keepGroups = argBool(a, "keep_groups", o.keepGroups);
    o.cutGroup = argBool(a, "cut_group", o.cutGroup);
    o.voxelFallback = argBool(a, "voxel_fallback", o.voxelFallback);
    const double r = argNumber(a, "resolution", o.voxelResolution);
    if (!(r >= 32 && r <= 512)) {
        error = "Boolean: resolution is 32-512";
        return false;
    }
    o.voxelResolution = int(r);
    return true;
}

namespace {

// A Part named by `key` in the args: its index (digits) or name.
int partArg(const Document& doc, const Args& a, const std::string& key) {
    const std::string v = argString(a, key);
    if (v.empty()) return -1;
    if (std::all_of(v.begin(), v.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); })) {
        const int i = std::atoi(v.c_str());
        return i < doc.partCount() ? i : -1;
    }
    return doc.findPart(v);
}

// Cutters that don't reach each other can go in one step: Add and Subtract of shapes apart from each other give the
// same result in any order, so the base is cut once for a set of them instead of once each (each cut reads the whole
// base, however small the cutter). A cutter's step is the earliest after every cutter above it whose box meets its own
// and has another mode (or the same mode: those are joined first). An Intersect, or a cutter that isn't closed, takes
// a step of its own, in order. Within a step, the cutters of one mode go in together: apart, side by side in one mesh;
// boxes that meet, joined first (small meshes: quick). A cutter with a blend goes alone (its fillet is its own). The Adds and Subtracts of one step don't meet, so they go in
// one run too (booleanAddCut: each piece adds or cuts).
struct CutterStep {
    PartBoolean mode = PartBoolean::Add; // (mixed: Add and Subtract members, each its own)
    std::vector<size_t> members;         // operand indices, in list order
    bool mixed = false;
};

std::vector<CutterStep> cutterSteps(const std::vector<BooleanOperand>& operands) {
    const size_t n = operands.size();
    std::vector<AABB> box(n);
    std::vector<uint8_t> alone(n, 0);
    for (size_t k = 1; k < n; ++k) {
        box[k] = operands[k].mesh.bounds();
        // (a blend rounds the seam of its own step: alone too)
        alone[k] = operands[k].mode == PartBoolean::Intersect || operands[k].blend > 0.0f || !arrange::closedMesh(operands[k].mesh);
    }
    auto meet = [&](size_t i, size_t j) {
        const AABB& a = box[i];
        const AABB& b = box[j];
        return a.min.x <= b.max.x && b.min.x <= a.max.x && a.min.y <= b.max.y && b.min.y <= a.max.y && a.min.z <= b.max.z &&
               b.min.z <= a.max.z;
    };
    std::vector<int> level(n, 0);
    int barrier = 0; // the step after the last one taken alone: nothing after it goes before it
    for (size_t k = 1; k < n; ++k) {
        int l = barrier;
        for (size_t j = 1; j < k; ++j)
            if (alone[j] || meet(j, k)) l = std::max(l, level[j] + (alone[j] || alone[k] || operands[j].mode != operands[k].mode ? 1 : 0));
        level[k] = l;
        if (alone[k]) barrier = l + 1;
    }
    std::vector<CutterStep> steps;
    const int top = n > 1 ? *std::max_element(level.begin() + 1, level.end()) : -1;
    for (int l = 0; l <= top; ++l) {
        CutterStep step; // this level's Adds and Subtracts
        for (size_t k = 1; k < n; ++k)
            if (level[k] == l) {
                if (alone[k]) steps.push_back({operands[k].mode, {k}, false});
                else step.members.push_back(k);
            }
        if (step.members.empty()) continue;
        step.mode = operands[step.members.front()].mode;
        for (size_t k : step.members) step.mixed = step.mixed || operands[k].mode != step.mode;
        steps.push_back(std::move(step));
    }
    return steps;
}

// `m` added to `out` as its own shell (face groups kept; `colors` / `uvs`: the result has them, so a mesh without gets white / zero).
void appendSideBySide(Mesh& out, const Mesh& m, bool colors, bool uvs) {
    const uint32_t first = uint32_t(out.positions.size());
    out.positions.insert(out.positions.end(), m.positions.begin(), m.positions.end());
    appendQuads(out, out.triangles.size(), m);
    for (const glm::uvec3& t : m.triangles) out.triangles.push_back(t + glm::uvec3(first));
    for (size_t t = 0; t < m.triangleCount(); ++t) out.facegroups.push_back(m.facegroupAt(uint32_t(t)));
    if (colors) {
        if (m.hasColors()) out.colors.insert(out.colors.end(), m.colors.begin(), m.colors.end());
        else out.colors.resize(out.positions.size(), glm::vec3(1.0f));
    }
    if (uvs) {
        if (m.hasUvs()) out.uvs.insert(out.uvs.end(), m.uvs.begin(), m.uvs.end());
        else out.uvs.resize(out.triangles.size() * 3, glm::vec2(0.0f));
    }
}

// One step's cutter: its members' meshes, the ones whose boxes meet joined (Union), then all side by side. A lone member
// is moved out; a set is copied, so a set that fails to join leaves its members for a step each.
// `cuts` (a mixed step): per triangle of `out`, 1 where it is a Subtract's.
bool stepCutter(std::vector<BooleanOperand>& operands, const CutterStep& step, const BooleanSceneOptions& options, Mesh& out,
                std::vector<uint8_t>& cuts, std::string& error) {
    cuts.clear();
    if (step.members.size() == 1) {
        out = std::move(operands[step.members[0]].mesh);
        return true;
    }
    // Clusters of members whose boxes meet (a box grows as members join it).
    std::vector<Mesh> clusters;
    std::vector<AABB> boxes;
    std::vector<PartBoolean> modes;
    for (size_t k : step.members) {
        Mesh m = operands[k].mesh;
        AABB b = m.bounds();
        bool joined = true;
        while (joined) {
            joined = false;
            for (size_t c = 0; c < clusters.size(); ++c) {
                if (modes[c] != operands[k].mode) continue; // (other modes in a step never meet)
                const AABB& o = boxes[c];
                if (!(b.min.x <= o.max.x && o.min.x <= b.max.x && b.min.y <= o.max.y && o.min.y <= b.max.y &&
                      b.min.z <= o.max.z && o.min.z <= b.max.z))
                    continue;
                Mesh u;
                BooleanOptions o2 = options;
                o2.weld = true; // (one closed cutter)
                if (!booleanExact(clusters[c], m, BooleanOp::Union, u, error, o2)) return false;
                b.expand(boxes[c]);
                m = std::move(u);
                clusters.erase(clusters.begin() + std::ptrdiff_t(c));
                boxes.erase(boxes.begin() + std::ptrdiff_t(c));
                modes.erase(modes.begin() + std::ptrdiff_t(c));
                joined = true;
                break;
            }
        }
        clusters.push_back(std::move(m));
        boxes.push_back(b);
        modes.push_back(operands[k].mode);
    }
    bool colors = false, uvs = false;
    for (const Mesh& m : clusters) {
        colors |= m.hasColors();
        uvs |= m.hasUvs();
    }
    out = Mesh{};
    for (size_t c = 0; c < clusters.size(); ++c) {
        if (step.mixed) cuts.insert(cuts.end(), clusters[c].triangleCount(), modes[c] == PartBoolean::Subtract ? 1 : 0);
        appendSideBySide(out, clusters[c], colors, uvs);
    }
    if (out.hasQuads()) out.quadPartners.resize(out.triangles.size(), Mesh::kNoQuad);
    return true;
}

} // namespace

std::vector<int> booleanPartIndices(const Document& doc) {
    std::vector<int> out;
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& p = doc.parts[size_t(i)];
        if (p.visible && p.boolean != PartBoolean::None && doc.partMesh(i).triangleCount() > 0) out.push_back(i);
    }
    return out;
}

namespace {

// The triangles of `m` that `keep` says yes to, with their vertices (and the rest of the per-vertex data) compacted.
template <class F> Mesh subMesh(const Mesh& m, F&& keep) {
    Mesh out;
    std::vector<uint32_t> map(m.positions.size(), UINT32_MAX);
    for (size_t t = 0; t < m.triangleCount(); ++t) {
        if (!keep(t)) continue;
        glm::uvec3 tri = m.triangles[t];
        for (int k = 0; k < 3; ++k) {
            uint32_t& to = map[tri[k]];
            if (to == UINT32_MAX) {
                to = uint32_t(out.positions.size());
                out.positions.push_back(m.positions[tri[k]]);
                if (m.hasColors()) out.colors.push_back(m.colors[tri[k]]);
            }
            tri[k] = to;
        }
        out.triangles.push_back(tri);
        if (m.hasFaceGroups()) out.facegroups.push_back(m.facegroupAt(uint32_t(t)));
        if (m.hasUvs())
            for (int k = 0; k < 3; ++k) out.uvs.push_back(m.uvs[t * 3 + size_t(k)]);
    }
    return out;
}

} // namespace

std::vector<BooleanOperand> booleanOperands(const Document& doc, bool light) {
    std::vector<BooleanOperand> out;
    for (int i : booleanPartIndices(doc)) {
        // A tube drawn with Symmetry X is one Part of two sweeps (face groups 1-3, the mirror copy's 4-6) that cross where the stroke
        // meets x = 0, and one mesh that runs through itself can't be cut with: each copy takes part on its own (cutters that
        // meet are joined first, exactly).
        const Mesh& own = doc.partMesh(i);
        const bool mirrored = own.tube.mirrorX && !own.tube.curve && own.hasFaceGroups();
        BooleanOperand o = operandOf(doc, i, doc.parts[size_t(i)].boolean, light && !mirrored);
        if (!own.tube.empty() && !own.tube.curve) {
            float rmin = 1e30f;
            for (const TubePoint& p : own.tube.points) rmin = std::min(rmin, p.radius);
            const glm::mat3 lin(doc.parts[size_t(i)].transform);
            // (a Sleeve's wall is the thinnest thing in it: Tube.cpp, `wall`)
            float thinnest = own.tube.spread; // (the Spiral can give the ends or each point their own)
            if (own.tube.along == TubeShape::Along::Ends) thinnest = std::min(thinnest, own.tube.spreadEnd);
            if (own.tube.along == TubeShape::Along::Points)
                for (const TubePoint& p : own.tube.points)
                    if (p.spread >= 0.0f) thinnest = std::min(thinnest, p.spread);
            const float wall = own.tube.profile == TubeShape::Profile::Sleeve ? std::clamp(0.5f * thinnest, 0.03f, 0.9f) : 1.0f;
            o.tubeFeature = rmin * wall * std::cbrt(std::max(std::abs(glm::determinant(lin)), 1e-12f));
        }
        uint32_t top = 0;
        if (mirrored)
            for (uint32_t t = 0; t < o.mesh.triangleCount(); ++t) top = std::max(top, o.mesh.facegroupAt(t));
        if (top > kTubeEndCapGroup) {
            BooleanOperand mirror = o;
            const std::vector<uint32_t> groups = o.mesh.facegroups;
            auto first = [&](size_t t) { return groups[t] <= kTubeEndCapGroup; };
            o.mesh = subMesh(mirror.mesh, first);
            mirror.mesh = subMesh(mirror.mesh, [&](size_t t) { return !first(t); });
            if (light)
                for (BooleanOperand* h : {&o, &mirror}) h->mesh.facegroups.clear(), h->mesh.colors.clear(), h->mesh.uvs.clear();
            out.push_back(std::move(o));
            out.push_back(std::move(mirror));
        } else {
            out.push_back(std::move(o));
        }
    }
    return out;
}

namespace {

// A tube's sweep runs through itself where its path bends more sharply than its radius allows (a point dragged close to its
// neighbours, a fold that welds into edges of three faces): the exact Boolean can't tell its inside, and the voxel path would remesh the whole base. The tube alone is made
// a clean solid instead (voxels about a quarter of its thinnest radius), and the cut stays exact on the base.
bool solidifyTube(Mesh& m, float feature, float scale) {
    const AABB box = m.bounds();
    const glm::vec3 e = box.extent();
    const float longest = std::max({e.x, e.y, e.z});
    if (!(feature > 0.0f) || !(longest > 0.0f)) return false;
    const int res = std::clamp(int(std::ceil(longest / (0.25f * feature))), 48, 256);
    Mesh solid;
    std::string why;
    if (!booleanVoxel(m, m, BooleanOp::Intersect, std::clamp(int(float(res) * scale), 40, 320), solid, why)) return false;
    if (!arrange::closedMesh(solid)) return false; // (a marching-cubes surface can come out with an edge of four faces at one resolution and not at the next)
    solid.facegroups.assign(solid.triangleCount(), m.facegroupAt(0));
    m = std::move(solid);
    return true;
}

// A Part made of closed shells that run through each other (an inserted piece merged into its Part, two meshes joined without a
// Boolean) has no clear inside where they cross, so the exact Boolean can't tell which side of it a cutter is on and the voxel path
// would remesh the whole result. The shells whose boxes meet are united exactly first (a Union does not care which way they overlap),
// so the Part is the one solid it looks like. False, `m` unchanged, when it is one piece, a shell isn't closed or is inside out
// (a cavity), or a Union fails: the caller's fallback then runs as before.
bool joinOverlappingShells(Mesh& m, const BooleanSceneOptions& options, const std::atomic<bool>* cancel) {
    constexpr size_t kMaxShells = 256; // (each overlap is a Union of its own: a scatter of hundreds is not an insert)
    std::vector<Mesh> shells = splitIntoParts(m);
    if (shells.size() < 2 || shells.size() > kMaxShells) return false;
    auto meet = [](const AABB& a, const AABB& b) {
        return a.min.x <= b.max.x && b.min.x <= a.max.x && a.min.y <= b.max.y && b.min.y <= a.max.y && a.min.z <= b.max.z &&
               b.min.z <= a.max.z;
    };
    for (const Mesh& shell : shells)
        if (!arrange::closedMesh(shell) || !(meshVolume(shell) > 0.0)) return false;
    BooleanOptions o = options;
    o.weld = true; // (one closed solid)
    o.voxelFallback = false;
    o.blend = 0.0;
    o.firstClosed = false;
    o.finish = false;
    o.cancel = cancel;
    std::vector<Mesh> solids; // the shells that meet are one each; these don't
    std::vector<AABB> boxes;
    bool joined = false;
    for (Mesh& shell : shells) {
        AABB b = shell.bounds();
        for (bool again = true; again;) {
            again = false;
            for (size_t c = 0; c < solids.size(); ++c) {
                if (!meet(boxes[c], b)) continue;
                Mesh u;
                std::string error;
                if (!booleanExact(solids[c], shell, BooleanOp::Union, u, error, o)) return false;
                b.expand(boxes[c]);
                shell = std::move(u);
                solids.erase(solids.begin() + std::ptrdiff_t(c));
                boxes.erase(boxes.begin() + std::ptrdiff_t(c));
                joined = again = true;
                break;
            }
        }
        solids.push_back(std::move(shell));
        boxes.push_back(b);
    }
    if (!joined) return false; // (the shells are apart: nothing runs through anything)
    bool colors = false, uvs = false;
    for (const Mesh& s : solids) {
        colors |= s.hasColors();
        uvs |= s.hasUvs();
    }
    Mesh out;
    for (const Mesh& s : solids) appendSideBySide(out, s, colors, uvs);
    if (out.hasQuads()) out.quadPartners.resize(out.triangles.size(), Mesh::kNoQuad);
    m = std::move(out);
    return true;
}

bool selfCrossing(const std::string& why) { return why.find("runs through itself") != std::string::npos; }

} // namespace

bool combineOperands(std::vector<BooleanOperand> operands, const BooleanSceneOptions& options, Mesh& out,
                     std::string& error, BooleanInfo* info) {
    if (operands.size() < 2) {
        error = "Boolean: give at least two shown Parts a Boolean (Add, Subtract or Intersect)";
        return false;
    }
    // Face groups: each source's own, kept apart (or one per source), and a new one for what a cutter leaves.
    uint32_t next = 0;
    for (size_t k = 0; k < operands.size(); ++k) {
        Mesh& m = operands[k].mesh;
        const bool cutter = k > 0 && (operands[k].mode == PartBoolean::Subtract || operands[k].mode == PartBoolean::Intersect);
        if ((cutter && options.cutGroup) || !options.keepGroups || !m.hasFaceGroups()) {
            m.facegroups.assign(m.triangleCount(), next++);
            continue;
        }
        uint32_t top = 0;
        for (uint32_t& g : m.facegroups) {
            top = std::max(top, g);
            g += next;
        }
        next += top + 1;
    }
    if (info) *info = {};
    BooleanInfo last;
    bool voxel = false;
    Mesh current = std::move(operands[0].mesh);
    std::vector<CutterStep> steps = cutterSteps(operands);
    for (size_t i = 0; i < steps.size(); ++i) {
        const CutterStep step = steps[i];
        Mesh cutter;
        std::vector<uint8_t> cuts;
        std::string why;
        if (!stepCutter(operands, step, options, cutter, cuts, why)) { // (two that meet didn't join: each on its own, in order)
            std::vector<CutterStep> each;
            for (size_t k : step.members) each.push_back({operands[k].mode, {k}, false});
            steps.erase(steps.begin() + std::ptrdiff_t(i));
            steps.insert(steps.begin() + std::ptrdiff_t(i), each.begin(), each.end());
            --i;
            continue;
        }
        Mesh result;
        const std::string& at = operands[step.members.front()].name;
        BooleanSceneOptions o = options;
        o.firstClosed = i > 0 ? !voxel && !last.voxel : options.baseClosed; // (the last step's exact result is closed)
        o.finish = false;                                 // (once, at the end)
        o.blend = step.members.size() == 1 ? cleanBooleanBlend(operands[step.members[0]].blend) : 0.0; // (a blend: alone)
        if (step.mixed) { // (Adds and Subtracts in one run; else an Add step and a Subtract step, as their own)
            if (!booleanAddCut(current, cutter, cuts, result, why, o, &last)) {
                std::vector<CutterStep> split(2);
                split[0].mode = PartBoolean::Add;
                split[1].mode = PartBoolean::Subtract;
                for (size_t k : step.members) split[operands[k].mode == PartBoolean::Add ? 0 : 1].members.push_back(k);
                steps.erase(steps.begin() + std::ptrdiff_t(i));
                steps.insert(steps.begin() + std::ptrdiff_t(i), split.begin(), split.end());
                --i;
                continue;
            }
            current = std::move(result);
            continue;
        }
        bool hasTube = false;
        for (size_t k : step.members) hasTube = hasTube || operands[k].tubeFeature > 0.0f;
        if (hasTube && options.voxelFallback) { // (exact first: a tube that runs through itself is made solid and tried again)
            BooleanSceneOptions exactOnly = o;
            exactOnly.voxelFallback = false;
            if (!booleanMeshes(current, cutter, opFor(step.mode), result, why, exactOnly, &last) && !last.cancelled &&
                why.find("leave") == std::string::npos) {
                // Each resolution makes its own surface, and one that is clean for the exact Boolean is taken (the first that is).
                bool done = false;
                // (A resolution whose surface isn't closed costs a voxel run of the tube alone; only a closed one is tried on the base, at most
                // three of those, and none is started after a second and a half: a tube that never comes out clean costs that, then the usual
                // path runs. Only the step's own operands are copied: the base is not.)
                const auto started = std::chrono::steady_clock::now();
                int exactTries = 0;
                for (const float scale : {1.0f, 1.17f, 0.87f, 1.4f, 0.75f, 1.07f, 0.94f, 1.27f, 0.81f, 1.55f, 0.68f, 0.6f, 1.8f}) {
                    if (std::chrono::steady_clock::now() - started > std::chrono::milliseconds(1500) || exactTries >= 3) break;
                    std::vector<BooleanOperand> trial(operands.size());
                    for (size_t k : step.members) trial[k] = operands[k];
                    CutterStep trialStep = step;
                    trialStep.members.clear();
                    for (size_t k : step.members) {
                        if (step.members.size() == 1) trial[k].mesh = cutter; // (stepCutter moved it out)
                        size_t first = k; // the Symmetry X halves of one tube are one solid (their union is not what the exact Boolean can take)
                        for (size_t j : trialStep.members)
                            if (trial[k].tubeFeature > 0.0f && trial[j].tubeFeature > 0.0f && operands[j].partId == operands[k].partId) first = j;
                        if (first == k) {
                            trialStep.members.push_back(k);
                            continue;
                        }
                        Mesh& to = trial[first].mesh;
                        const uint32_t offset = uint32_t(to.positions.size());
                        to.positions.insert(to.positions.end(), trial[k].mesh.positions.begin(), trial[k].mesh.positions.end());
                        for (const glm::uvec3& t : trial[k].mesh.triangles) to.triangles.push_back(t + glm::uvec3(offset));
                    }
                    bool all = true;
                    for (size_t k : trialStep.members)
                        if (trial[k].tubeFeature > 0.0f) all = all && solidifyTube(trial[k].mesh, trial[k].tubeFeature, scale);
                    if (!all) continue;
                    Mesh solidCutter;
                    std::vector<uint8_t> noCuts;
                    std::string trialWhy;
                    if (!stepCutter(trial, trialStep, options, solidCutter, noCuts, trialWhy)) continue;
                    BooleanInfo tryInfo;
                    ++exactTries;
                    if (!booleanMeshes(current, solidCutter, opFor(step.mode), result, trialWhy, exactOnly, &tryInfo)) {
                        if (tryInfo.cancelled) break;
                        continue;
                    }
                    last = tryInfo;
                    done = true;
                    break;
                }
                if (done) {
                    current = std::move(result);
                    continue;
                }
            } else if (!last.cancelled && !result.triangles.empty()) {
                current = std::move(result);
                continue;
            }
        }
        // Exact first. A Part that runs through itself (shells that overlap) is made one solid and the step runs again: the voxel path
        // remeshes everything, so it is the last resort, not the answer to one piece that overlaps another.
        BooleanSceneOptions exactOnly = o;
        exactOnly.voxelFallback = false;
        bool done = booleanMeshes(current, cutter, opFor(step.mode), result, why, exactOnly, &last);
        if (!done && !last.cancelled && selfCrossing(why)) {
            const bool a = joinOverlappingShells(current, options, options.cancel);
            const bool b = joinOverlappingShells(cutter, options, options.cancel);
            if (a || b) done = booleanMeshes(current, cutter, opFor(step.mode), result, why, exactOnly, &last);
        }
        if (!done && !last.cancelled && o.voxelFallback && why.find("leave") == std::string::npos) {
            std::string voxelError;
            if (booleanVoxel(current, cutter, opFor(step.mode), o.voxelResolution, result, voxelError, o.blend)) {
                last.voxel = true;
                last.exactError = why;
                done = true;
            } else {
                why = voxelError + " (" + why + ")";
            }
        }
        if (!done) {
            error = last.cancelled ? why : why + " (at " + at + ")";
            if (info) *info = last;
            return false;
        }
        if (last.voxel) {
            voxel = true;
            if (info) info->exactError = last.exactError + " (at " + at + ")";
        }
        current = std::move(result);
    }
    if (info) {
        const std::string why = info->exactError;
        *info = last;
        info->voxel = voxel;
        info->exactError = voxel ? why : std::string();
    }
    current.rebuildTopology();
    current.recomputeAllNormals();
    current.sanitizeAttributes();
    out = std::move(current);
    return true;
}

CommandResult makeBooleanMesh(Document& doc, const BooleanSceneOptions& options) {
    const std::vector<int> sources = booleanPartIndices(doc);
    if (sources.size() < 2) return {false, "Boolean: give at least two shown Parts a Boolean (Add, Subtract or Intersect)"};
    return addBooleanPart(doc, booleanOperands(doc), sources, options, "Make Boolean Mesh");
}

void registerBooleanCommands(CommandRegistry& reg) {
    using T = ParamSpec::Type;
    const std::vector<ParamSpec> optionParams = {
        {"weld", T::Bool, "Weld the seams: one closed surface (default true). Off: each source keeps its own copy of the "
                          "vertices along the cut (a hard edge).", false},
        {"keep_groups", T::Bool, "Each source keeps its face groups (default true); off: one face group per source.", false},
        {"cut_group", T::Bool, "The faces a Subtract or Intersect Part leaves on the result get a new face group per "
                               "Part (default true).", false},
        {"voxel_fallback", T::Bool, "When the exact Boolean can't run (a Part isn't closed or runs through itself), "
                                    "combine voxels instead (a remeshed result; default true).", false},
        {"resolution", T::Number, "Voxel fallback: cells across the result (32-512, default 256).", false}};

    reg.add({"part_boolean",
             "Set how a Part takes part in the scene's Boolean: none, add, subtract or intersect. The shown Parts with "
             "a Boolean combine in list order (the first is the base); the view shows the result, and "
             "make_boolean_mesh turns it into a new Part.",
             {{"mode", T::String, "none, add, subtract or intersect.", true},
              {"index", T::Number, "Part index (0 = top of the list). Default: the active one.", false},
              {"name", T::String, "Part name (instead of index).", false},
              {"blend", T::Number, "The blend where this Part meets the Parts above it: the radius of the soft fillet in "
                                   "scene units (0 = sharp, the default). An Add fills the crease, a Subtract or "
                                   "Intersect rounds the rim. Kept until changed.", false}},
             [](Document& doc, const Args& a) -> CommandResult {
                 int i = doc.activePart;
                 if (a.contains("name")) i = doc.findPart(argString(a, "name"));
                 else if (a.contains("index")) i = int(argNumber(a, "index", -1));
                 if (i < 0 || i >= doc.partCount()) return {false, "No such Part"};
                 PartBoolean mode = PartBoolean::None;
                 if (!parsePartBoolean(argString(a, "mode"), mode)) return {false, "Boolean: mode is none, add, subtract or intersect"};
                 Part& p = doc.parts[size_t(i)];
                 if (p.boolean != mode) {
                     p.boolean = mode;
                     doc.modified = true;
                 }
                 std::string blendText;
                 if (a.contains("blend")) {
                     const double blend = argNumber(a, "blend", 0.0);
                     if (!(blend >= 0.0) || !std::isfinite(blend)) return {false, "Boolean: blend is 0 or more (scene units)"};
                     const float clean = cleanBooleanBlend(blend); // (at most kMaxBooleanBlend)
                     if (p.booleanBlend != clean) {
                         p.booleanBlend = clean;
                         doc.modified = true;
                     }
                     char buf[48];
                     std::snprintf(buf, sizeof buf, ", blend %.3g", double(clean));
                     blendText = buf;
                 }
                 const size_t n = booleanPartIndices(doc).size();
                 return {true, p.name + ": Boolean " + partBooleanName(mode) + blendText + " (" + std::to_string(n) + " shown Part" +
                                   (n == 1 ? "" : "s") + " take part)"};
             }});

    std::vector<ParamSpec> pairParams = {
        {"op", T::String, "union, subtract or intersect (subtract: a minus b).", true},
        {"a", T::String, "The first Part: its name or list index.", true},
        {"b", T::String, "The second Part: its name or list index.", true},
        {"blend", T::Number, "A soft fillet of this radius (scene units) where the two meet; default b's own Boolean "
                             "blend (part_boolean), 0 = sharp.", false}};
    pairParams.insert(pairParams.end(), optionParams.begin(), optionParams.end());
    reg.add({"boolean_parts",
             "Boolean of two Parts into a new Part (made active; the two are left as they are, hidden). Exact: the "
             "result is watertight when the Parts are, and keeps their faces away from the cut. Undoable.",
             pairParams,
             [](Document& doc, const Args& a) -> CommandResult {
                 BooleanOp op = BooleanOp::Union;
                 if (!parseBooleanOp(argString(a, "op"), op)) return {false, "Boolean: op is union, subtract or intersect"};
                 const int ia = partArg(doc, a, "a"), ib = partArg(doc, a, "b");
                 if (ia < 0 || ib < 0) return {false, "Boolean: no Part '" + argString(a, ia < 0 ? "a" : "b") + "'"};
                 if (ia == ib) return {false, "Boolean: a and b are the same Part"};
                 BooleanSceneOptions o;
                 std::string error;
                 if (!booleanOptionsFromArgs(a, o, error)) return {false, error};
                 const PartBoolean mode = op == BooleanOp::Subtract ? PartBoolean::Subtract
                                        : op == BooleanOp::Intersect ? PartBoolean::Intersect
                                                                     : PartBoolean::Add;
                 std::vector<BooleanOperand> ops;
                 ops.push_back(operandOf(doc, ia, PartBoolean::Add, false));
                 ops.push_back(operandOf(doc, ib, mode, false));
                 if (a.contains("blend")) {
                     const double blend = argNumber(a, "blend", 0.0);
                     if (!(blend >= 0.0) || !std::isfinite(blend)) return {false, "Boolean: blend is 0 or more (scene units)"};
                     ops.back().blend = cleanBooleanBlend(blend);
                 }
                 const char* label = op == BooleanOp::Union ? "Boolean Union" : op == BooleanOp::Subtract ? "Boolean Subtract"
                                                                                                         : "Boolean Intersect";
                 return addBooleanPart(doc, std::move(ops), {ia, ib}, o, label);
             }});

    reg.add({"make_boolean_mesh",
             "Make Boolean Mesh: the scene's Boolean (the shown Parts with a Boolean, combined in list order) as a new "
             "Part, made active; the sources are left as they are, hidden. Undoable.",
             optionParams,
             [](Document& doc, const Args& a) -> CommandResult {
                 BooleanSceneOptions o;
                 std::string error;
                 if (!booleanOptionsFromArgs(a, o, error)) return {false, error};
                 return makeBooleanMesh(doc, o);
             }});
}

} // namespace sf
