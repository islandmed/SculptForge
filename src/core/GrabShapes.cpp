// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bend, Rigid Carry and Edge reach (GrabShapes.h). Both brushes work in the frame of the pressed (unmirrored) copy:
// a mirrored vertex is taken back through its symmetry copy, moved there and brought back, so the copies are exact.
#include "core/GrabShapes.h"

#include "core/Sculpt.h"

#include "core/AtomicRef.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <cmath>

namespace sf {

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kMaxBend = 2.618f;                 // 150 degrees
constexpr float kMaxBendBlob = glm::radians(50.0f); // (nothing to hinge on: further and the cap rolls over itself)
constexpr float kMaxTurn = kPi / 4.0f;             // Rigid Carry's Turn with drag
constexpr float kCarryReach = 1.35f;               // radii: how far Rigid Carry's band may reach past the ring
constexpr float kBendPerRadius = kPi / 2.0f;       // a drag of one brush radius bends 90 degrees
constexpr float kBandPerTravel = 1.6f;             // the smoothstep's steepest slope is 1.5: a wider band never folds

float smooth01(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

glm::vec3 rotate(const glm::vec3& v, const glm::vec3& k, float a) { // Rodrigues, `k` unit
    const float c = std::cos(a), s = std::sin(a);
    return v * c + glm::cross(k, v) * s + k * (glm::dot(k, v) * (1.0f - c));
}

// Eigenvalues (ascending) and vectors of a symmetric 3x3 (Jacobi sweeps).
void eigenSymmetric(glm::mat3 a, glm::vec3& values, glm::mat3& vectors) {
    vectors = glm::mat3(1.0f);
    for (int sweep = 0; sweep < 12; ++sweep)
        for (int p = 0; p < 2; ++p)
            for (int q = p + 1; q < 3; ++q) {
                if (std::abs(a[q][p]) < 1e-12f) continue;
                const float theta = 0.5f * std::atan2(2.0f * a[q][p], a[q][q] - a[p][p]);
                glm::mat3 r(1.0f);
                r[p][p] = r[q][q] = std::cos(theta);
                r[q][p] = std::sin(theta);
                r[p][q] = -std::sin(theta);
                a = glm::transpose(r) * a * r;
                vectors = vectors * r;
            }
    int order[3] = {0, 1, 2};
    std::sort(order, order + 3, [&](int i, int j) { return a[i][i] < a[j][j]; });
    const glm::mat3 v = vectors;
    for (int i = 0; i < 3; ++i) values[i] = a[order[i]][order[i]], vectors[i] = v[order[i]];
}

// Breadth first over the surface from `seeds` through the vertices `inside` accepts, appended to `out`; `seen` marks
// them so a second phase does not come back. A wide front is shared between the threads (a whole limb on a dense model
// is millions of vertices): each walks on from its piece of the front for a while, then what is left of all of them is
// shared out again. Which vertices are reached does not change, only their order. `inside` is called from several
// threads; `stop`, once set, ends the walk soon after.
template <class F>
void flood(const Mesh& mesh, std::vector<uint32_t>& out, std::vector<uint8_t>& seen, F&& inside,
           const std::atomic<bool>* stop = nullptr) {
    constexpr size_t kBudget = 16384, kPiece = 64; // (vertices one thread walks before sharing out; the smallest piece)
    std::vector<uint32_t> front(out), next;
    std::mutex lock;
    while (!front.empty()) {
        if (stop && stop->load(std::memory_order_relaxed)) return;
        const size_t piece = std::max(kPiece, front.size() / 32 + 1);
        poolFor(front.size(), [&](size_t b, size_t e) {
            std::vector<uint32_t> walk(front.begin() + std::ptrdiff_t(b), front.begin() + std::ptrdiff_t(e));
            const size_t given = walk.size();
            size_t head = 0;
            for (; head < walk.size() && head < given + kBudget; ++head)
                for (uint32_t w : mesh.neighbors(walk[head])) {
                    AtomicRef<uint8_t> mark(seen[w]);
                    if (!mark.load(std::memory_order_relaxed) && inside(w) && !mark.exchange(1, std::memory_order_relaxed))
                        walk.push_back(w);
                }
            const std::lock_guard<std::mutex> hold(lock);
            out.insert(out.end(), walk.begin() + std::ptrdiff_t(given), walk.end());
            next.insert(next.end(), walk.begin() + std::ptrdiff_t(head), walk.end());
        }, piece, 2);
        front.swap(next);
        next.clear();
    }
}

// The visible vertex nearest `p` (the lowest index of equals); ~0 when there is none.
uint32_t nearestVisible(const Mesh& mesh, const glm::vec3& p) {
    const bool anyHidden = mesh.hasHidden();
    uint32_t best = ~0u;
    float d = std::numeric_limits<float>::max();
    std::mutex lock;
    poolFor(mesh.vertexCount(), [&](size_t b, size_t e) {
        uint32_t mine = ~0u;
        float md = std::numeric_limits<float>::max();
        for (size_t v = b; v < e; ++v) {
            if (anyHidden && mesh.vertexHidden(uint32_t(v))) continue;
            const glm::vec3 o = mesh.positions[v] - p;
            if (const float k = glm::dot(o, o); k < md) md = k, mine = uint32_t(v);
        }
        const std::lock_guard<std::mutex> hold(lock);
        if (md < d || (md == d && mine < best)) d = md, best = mine;
    }, 65536);
    return best;
}

// Marks in `seen` the connected surface within `radius` of `c`, from the vertex nearest it (brushRegion's connected
// gather, walked in parallel); `count` gets how many it reached.
size_t walkWithin(const Mesh& mesh, const glm::vec3& c, float radius, std::vector<uint8_t>& seen) {
    std::fill(seen.begin(), seen.end(), uint8_t(0));
    const uint32_t from = nearestVisible(mesh, c);
    const float r2 = radius * radius;
    const auto inside = [&](uint32_t v) {
        const glm::vec3 o = mesh.positions[v] - c;
        return glm::dot(o, o) <= r2 && !(mesh.hasHidden() && mesh.vertexHidden(v));
    };
    if (from == ~0u || !inside(from)) return 0;
    seen[from] = 1;
    std::vector<uint32_t> out(1, from);
    flood(mesh, out, seen, inside);
    return out.size();
}

// The same as a list, in vertex order (sums over it must not depend on how the threads shared the walk).
void surfaceWithin(const Mesh& mesh, const glm::vec3& c, float radius, std::vector<uint32_t>& out, std::vector<uint8_t>& seen) {
    out.clear();
    const size_t n = walkWithin(mesh, c, radius, seen);
    if (!n) return;
    out.reserve(n);
    for (uint32_t v = 0; v < mesh.vertexCount(); ++v)
        if (seen[v]) out.push_back(v);
}

uint32_t nearestOf(const Mesh& mesh, std::span<const uint32_t> verts, const glm::vec3& p) {
    uint32_t best = verts[0];
    float d = 1e30f;
    for (uint32_t v : verts) {
        const float k = glm::distance(mesh.positions[v], p);
        if (k < d) d = k, best = v;
    }
    return best;
}

} // namespace

void BendCurve::build() {
    const float ds = length / float(kSteps);
    line[0] = pivot - along * (0.5f * length);
    for (int i = 0; i < kSteps; ++i) {
        const float a = angle * smooth01((float(i) + 0.5f) / float(kSteps));
        line[size_t(i) + 1] = line[size_t(i)] + rotate(along, turnAxis, a) * ds;
    }
}

glm::vec3 BendCurve::apply(const glm::vec3& x) const {
    const float s = glm::dot(x - pivot, along), t = s / length + 0.5f;
    if (t <= 0.0f || angle == 0.0f) return x;
    const float a = angle * smooth01(t);
    if (!keepThickness) return pivot + rotate(x - pivot, turnAxis, a);
    const glm::vec3 across = x - pivot - along * s;
    glm::vec3 centre;
    if (t >= 1.0f) {
        centre = line[kSteps] + rotate(along, turnAxis, angle) * (s - 0.5f * length);
    } else {
        const float f = t * float(kSteps);
        const int i = std::min(int(f), kSteps - 1);
        centre = glm::mix(line[size_t(i)], line[size_t(i) + 1], f - float(i));
    }
    return centre + rotate(across, turnAxis, a);
}

bool edgeReachSearch(const std::function<bool(glm::vec2, RayHit&)>& cast, float reachPx, glm::vec2& offset, RayHit& hit) {
    if (!(reachPx >= 1.0f)) return false;
    constexpr int kAround = 32;
    const float step = std::max(1.0f, reachPx / 16.0f);
    float inner = 0.0f; // (the last ring that found nothing)
    for (float r = step; inner < reachPx; r += step) {
        const float ring = std::min(r, reachPx);
        float best = 1e30f;
        glm::vec2 found(0.0f);
        for (int i = 0; i < kAround; ++i) {
            const float a = 2.0f * kPi * float(i) / float(kAround);
            const glm::vec2 dir(std::cos(a), std::sin(a));
            RayHit h;
            if (!cast(dir * ring, h)) continue;
            // Bisect back towards the press: the outline in this direction.
            float lo = inner, hi = ring;
            for (int k = 0; k < 8; ++k) {
                const float mid = 0.5f * (lo + hi);
                RayHit m;
                if (cast(dir * mid, m)) hi = mid, h = m;
                else lo = mid;
            }
            if (hi < best) best = hi, found = dir * hi, hit = h;
        }
        if (best < 1e30f) {
            offset = found;
            return true;
        }
        inner = ring;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Sculptor: the grab's shapes
// ---------------------------------------------------------------------------

// Bend's region and joint, taken at the first real drag: `drag` settles the limb's direction where the surface
// doesn't (a ball, a flat sheet).
bool Sculptor::buildBend() {
    Mesh& mesh = *grabMesh_;
    const DabParams& p = grabPress_;
    const float R = p.radius;
    const glm::vec3 view = glm::normalize(p.viewDir), c = p.center;

    // The joint: half way through the part along the view (never deeper than the brush).
    float depth = 0.0f;
    RayHit exit;
    if (grabBvh_->raycast(mesh, c + view * (1e-3f * R), view, exit)) depth = std::min(0.5f * exit.t, R);
    const glm::vec3 P = c + view * depth;

    std::vector<uint32_t> near;
    std::vector<uint8_t> seen(mesh.vertexCount(), 0);
    surfaceWithin(mesh, c, std::max(2.5f * depth, 0.6f * R), near, seen);
    if (near.empty()) return false;
    const uint32_t seed = nearestOf(mesh, near, c);
    float edge = 0.0f;
    for (uint32_t w : mesh.neighbors(seed)) edge = std::max(edge, glm::distance(mesh.positions[seed], mesh.positions[w]));
    const float h = std::max(depth, edge);

    // The limb runs the way its surface normals spread least.
    glm::mat3 spread(0.0f);
    for (uint32_t v : near) spread += glm::outerProduct(mesh.normals[v], mesh.normals[v]);
    glm::vec3 values;
    glm::mat3 vectors;
    eigenSymmetric(spread, values, vectors);
    glm::vec3 u(0.0f);
    bool limb = values[0] < 0.35f * values[1] && values[1] > 0.15f * values[2];
    const glm::vec3 normal = glm::length(p.pickNormal) > 0.5f ? glm::normalize(p.pickNormal) : -view;

    // Cut the surface across the limb at the joint (a disk 3 half-thicknesses wide) and take what stays on the `dir`
    // side: a finger, a horn or a nose comes off whole, whatever the brush size; a fold of the body does not.
    const float rho = 3.0f * h;
    const auto severed = [&](const glm::vec3& at, const glm::vec3& dir, uint32_t from, std::vector<uint32_t>& piece) {
        const auto offset = [&](uint32_t v, float& s, float& rad) {
            const glm::vec3 o = mesh.positions[v] - at;
            s = glm::dot(o, dir);
            rad = glm::length(o - dir * s);
        };
        std::vector<uint32_t> ring(1, from);
        std::fill(seen.begin(), seen.end(), uint8_t(0));
        seen[from] = 1;
        flood(mesh, ring, seen, [&](uint32_t v) {
            float s, rad;
            offset(v, s, rad);
            return std::abs(s) <= 2.0f * edge && rad <= rho;
        });
        piece.clear();
        std::fill(seen.begin(), seen.end(), uint8_t(0));
        for (uint32_t v : ring) {
            float s, rad;
            offset(v, s, rad);
            if (s > 0.0f) seen[v] = 1, piece.push_back(v);
        }
        std::atomic<bool> joined{false}; // (round the cut: not a separate piece)
        flood(mesh, piece, seen, [&](uint32_t w) {
            float s, rad;
            offset(w, s, rad);
            if (s > 0.0f) return true;
            if (rad > rho) joined.store(true, std::memory_order_relaxed);
            return false;
        }, &joined);
        if (joined.load()) return false;
        return !piece.empty();
    };

    // Which way is "beyond": the side that comes off; of two that do, not into a flare (the body the limb grows
    // from); of two plain ends, the longer.
    if (limb) {
        u = glm::normalize(vectors[0]);
        std::vector<uint32_t> piece;
        const bool off[2] = {severed(P, u, seed, piece), severed(P, -u, seed, piece)};
        if (off[0] != off[1]) {
            if (off[1]) u = -u;
        } else if (off[0]) {
            const float lateral = 3.0f * h;
            struct Side {
                float flare = 0.0f, reach = 0.0f;
            } side[2];
            std::vector<uint32_t> found;
            for (int k = 0; k < 2; ++k) {
                const glm::vec3 dir = k == 0 ? u : -u;
                found.assign(1, seed);
                std::fill(seen.begin(), seen.end(), uint8_t(0));
                seen[seed] = 1;
                flood(mesh, found, seen, [&](uint32_t v) {
                    const glm::vec3 o = mesh.positions[v] - P;
                    const float s = glm::dot(o, dir);
                    return s >= -2.0f * edge && glm::length(o - dir * s) <= lateral;
                });
                for (uint32_t v : found) {
                    const glm::vec3 o = mesh.positions[v] - P;
                    const float s = glm::dot(o, dir);
                    side[k].reach = std::max(side[k].reach, s);
                    side[k].flare = std::max(side[k].flare, glm::length(o - dir * s));
                }
            }
            const bool body0 = side[0].flare > 1.7f * h, body1 = side[1].flare > 1.7f * h;
            if (body0 != body1 ? body0 : side[1].reach > side[0].reach) u = -u;
        } else {
            limb = false; // nothing comes off here: a soft lean, never a cut through the neighbours
        }
    }
    // An open edge nearby (a flap, a rim): the hinge runs out towards it.
    bool flap = false;
    if (!limb) {
        // Open-edge vertices within reach first: a closed surface has none, and then there is nothing to walk.
        std::vector<uint32_t> rim;
        std::mutex lock;
        poolFor(mesh.vertexCount(), [&](size_t b, size_t e) {
            std::vector<uint32_t> found;
            for (size_t v = b; v < e; ++v) {
                const glm::vec3 d = mesh.positions[v] - c;
                if (glm::dot(d, d) <= R * R && mesh.neighbors(uint32_t(v)).size() != mesh.vertexTriangles(uint32_t(v)).size())
                    found.push_back(uint32_t(v)); // (not an inner vertex)
            }
            const std::lock_guard<std::mutex> hold(lock);
            rim.insert(rim.end(), found.begin(), found.end());
        }, 32768);
        std::sort(rim.begin(), rim.end());
        if (!rim.empty()) walkWithin(mesh, c, R, seen);
        float best = 1e30f;
        glm::vec3 out(0.0f);
        for (uint32_t v : rim) {
            if (!seen[v]) continue; // (another surface)
            glm::vec3 o = mesh.positions[v] - P;
            o -= normal * glm::dot(o, normal);
            const float l = glm::length(o);
            if (l > edge && l < best) best = l, out = o / l;
        }
        flap = best < 1e30f;
        // No piece and no edge: the press's outward normal stands in, so the pick never hangs on the first pixels of
        // the drag, and what is in front of the joint leans with the pen.
        u = flap ? out : normal;
    }
    // Alt where the hinge would run along the normal it swings about: a plain twist about that normal.
    grabTwist_ = p.bendAboutNormal && glm::length(glm::cross(normal, u)) < 0.3f;
    if (grabTwist_) u = normal, limb = false, flap = false;

    // What moves: the piece that comes off, and behind the joint what is within R1 of its line in full, eased out to
    // R2. (A blob has nothing to take whole: a wide soft skirt, or the cap's rim folds.)
    const float R1 = limb ? 1.6f * h : (flap ? 0.6f * R : 0.2f * R), R2 = limb ? rho : (grabTwist_ ? 1.2f * R : 1.8f * R);
    float thick = 0.0f; // (the cross-section at the joint: what the spread must be long enough for)
    for (uint32_t v : near) {
        const glm::vec3 o = mesh.positions[v] - P;
        const float s = glm::dot(o, u);
        if (std::abs(s) < h) thick = std::max(thick, glm::length(o - u * s));
    }
    grabThick_ = std::min(thick, 1.5f * h);
    grabMaxBend_ = limb ? kMaxBend : kMaxBendBlob;
    const float longest = std::max(p.bendSpread * R, 1.7f * kMaxBend * grabThick_);
    const float behind = -0.5f * longest;
    grabPivot_ = P;
    grabAlong_ = u;

    grabVerts_.clear();
    grabWeights_.clear();
    grabMirrors_.clear();
    for (const SymCopy& m : grabCopies_) {
        const glm::vec3 Pm = m.point(P), um = m.dir(u), cm = m.point(c);
        const auto coords = [&](uint32_t v, float& s, float& rad) {
            const glm::vec3 o = mesh.positions[v] - Pm;
            s = glm::dot(o, um);
            rad = glm::length(o - um * s);
        };
        std::vector<uint32_t> moved;
        size_t whole = 0; // (the first `whole` of `moved` are the piece itself)
        const auto soft = [&](uint32_t v) {
            float s, rad;
            coords(v, s, rad);
            return 1.0f - smooth01((rad - R1) / (R2 - R1));
        };
        if (p.bendConnected) {
            if (cm == c) verts_ = near; // (the pressed side: gathered above)
            else surfaceWithin(mesh, cm, std::max(2.5f * depth, 0.6f * R), verts_, seen);
            if (verts_.empty()) {
                grabMirrors_.push_back({grabVerts_.size(), m.m});
                continue;
            }
            const uint32_t s0 = nearestOf(mesh, verts_, cm);
            if (limb && severed(Pm, um, s0, moved)) {
                whole = moved.size();
                flood(mesh, moved, seen, [&](uint32_t v) {
                    float s, rad;
                    coords(v, s, rad);
                    return s >= behind && s <= 0.0f && rad <= R2;
                });
            } else {
                std::fill(seen.begin(), seen.end(), uint8_t(0));
                moved.assign(1, s0);
                seen[s0] = 1;
                // First the far side, never back through the body; then the spread's near half, from there.
                flood(mesh, moved, seen, [&](uint32_t v) {
                    float s, rad;
                    coords(v, s, rad);
                    return s >= -2.0f * edge && rad <= R2;
                });
                flood(mesh, moved, seen, [&](uint32_t v) {
                    float s, rad;
                    coords(v, s, rad);
                    return s >= behind && s < 0.0f && rad <= R2;
                });
            }
        } else {
            for (uint32_t v = 0; v < mesh.vertexCount(); ++v) {
                float s, rad;
                coords(v, s, rad);
                if (s >= behind && rad <= R2) moved.push_back(v);
            }
        }
        // Weighed in parallel (each vertex once), then read back in vertex order: cheaper than a sort on a wide skirt.
        std::vector<float> weightOf(mesh.vertexCount(), 0.0f);
        poolFor(moved.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const uint32_t v = moved[i];
                float w = soft(v);
                if (!limb) { // a lean, not a swing: it dies away in front of the joint too, or the body under a jaw goes along
                    float s, rad;
                    coords(v, s, rad);
                    w *= 1.0f - smooth01((s - 0.5f * R2) / R2);
                }
                if (i < whole) { // (the piece: whole, from the soft weight at the cut so there is no step)
                    float s, rad;
                    coords(v, s, rad);
                    w = std::max(w, smooth01(s / (2.0f * h)));
                }
                weightOf[v] = w;
            }
        }, 4096);
        for (uint32_t v = 0; v < mesh.vertexCount(); ++v) {
            const float w = weightOf[v];
            if (!(w > 0.0f) || (mesh.hasHidden() && mesh.vertexHidden(v))) continue;
            grabVerts_.push_back(v);
            grabWeights_.push_back(w);
        }
        grabMirrors_.push_back({grabVerts_.size(), m.m});
    }
    indexGrab();
    return !grabVerts_.empty();
}

void Sculptor::releaseGrabShape() {
    if (grabType_ == BrushType::Move) return;
    grabType_ = BrushType::Move; // (nothing left to place: a stray grab() does nothing)
    grabCaptured_ = false;
    const auto release = [](auto&... v) { ((v = {}), ...); };
    release(grabVerts_, grabWeights_, grabAll_, grabStart_, grabStartTarget_, grabInfluence_, grabFirst_, grabDist_, grabKeep_,
            grabSlot_, grabSlotOf_, grabBase_, grabBaseTarget_, grabNormals_, grabRelax_, grabSum_, grabDen_);
    grabMirrors_.clear();
}

void Sculptor::indexGrab() {
    // Every vertex the copies move, once each: each copy's run is in vertex order already, so they are merged.
    grabAll_.clear();
    std::vector<uint32_t> merged;
    size_t begin = 0;
    for (const auto& run : grabMirrors_) {
        merged.resize(grabAll_.size() + run.first - begin);
        std::merge(grabAll_.begin(), grabAll_.end(), grabVerts_.begin() + std::ptrdiff_t(begin),
                   grabVerts_.begin() + std::ptrdiff_t(run.first), merged.begin());
        grabAll_.swap(merged);
        begin = run.first;
    }
    grabAll_.erase(std::unique(grabAll_.begin(), grabAll_.end()), grabAll_.end());
}

// Bend and Rigid Carry: every vertex of the region placed from where the press found it, by the whole drag so far.
void Sculptor::shapeMove(Mesh& mesh) {
    const DabParams& p = grabPress_;
    const float R = p.radius;
    const glm::vec3 view = glm::normalize(p.viewDir);
    const glm::vec3 drag = grabTotal_ * grabAmount_;
    const bool bend = grabType_ == BrushType::Bend;
    if (!grabCaptured_) {
        if (bend && !(glm::length(grabTotal_) > 0.02f * R && buildBend())) return;
        if (grabVerts_.empty()) return;
        captureGrab(mesh);
        const size_t n = grabAll_.size();
        grabSlot_.resize(grabVerts_.size());
        grabBase_.resize(n);
        grabBaseTarget_.resize(grabStartTarget_.empty() ? 0 : n);
        grabNormals_.resize(n);
        grabKeep_.assign(n, 0.0f);
        grabSlotOf_.assign(mesh.vertexCount(), ~0u);
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) grabSlotOf_[grabAll_[i]] = uint32_t(i), grabNormals_[i] = mesh.normals[grabAll_[i]];
        }, 32768);
        const auto place = [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const uint32_t slot = grabSlotOf_[grabVerts_[i]];
                grabSlot_[i] = slot;
                grabBase_[slot] = grabStart_[i];
                if (!grabStartTarget_.empty()) grabBaseTarget_[slot] = grabStartTarget_[i];
                grabKeep_[slot] = grabInfluence_[i];
            }
        };
        // One copy after the other, each shared between the threads: a copy holds a vertex once, and where two copies
        // meet the later one is written last.
        size_t first = 0;
        for (const auto& run : grabMirrors_) {
            poolFor(run.first - first, [&](size_t b, size_t e) { place(first + b, first + e); }, 32768);
            first = run.first;
        }
    }

    // The shape in the pressed copy's frame.
    BendCurve curve;
    glm::mat3 turn(1.0f);
    float core = 0.0f, band = 0.0f, twist = 0.0f;
    if (bend) {
        const glm::vec3 u = grabAlong_, across = drag - u * glm::dot(drag, u);
        glm::vec3 axis = glm::cross(u, across);
        float angle = glm::length(across) / R * kBendPerRadius;
        if (grabTwist_) { // (Alt on a blob: the drag across the screen turns the patch, a full turn's sense as seen)
            const glm::vec3 right = glm::normalize(glm::cross(view, glm::abs(view.y) < 0.99f ? glm::vec3(0, 1, 0) : glm::vec3(0, 0, -1)));
            twist = std::clamp(glm::dot(drag, right) / R * kBendPerRadius, -kMaxBendBlob, kMaxBendBlob);
            axis = glm::vec3(0.0f);
        } else if (p.bendAboutNormal) { // (Alt: swing about the surface normal at the press)
            axis = p.pickNormal;
            const glm::vec3 side = glm::cross(axis, u);
            angle = glm::length(side) > 1e-6f ? glm::dot(drag, glm::normalize(side)) / R * kBendPerRadius : 0.0f;
        }
        if (glm::length(axis) > 1e-12f) {
            curve.pivot = grabPivot_;
            curve.along = u;
            curve.turnAxis = glm::normalize(axis);
            curve.angle = std::clamp(angle, -grabMaxBend_, grabMaxBend_);
            curve.keepThickness = p.bendKeepThickness;
            curve.length = std::max(p.bendSpread * R, 1.7f * std::abs(curve.angle) * grabThick_);
            curve.build();
        }
    } else {
        core = p.solidCore * R;
        const glm::vec3 n = p.pickNormal;
        const glm::vec3 across = drag - n * glm::dot(drag, n);
        float travel = glm::length(across);
        if (p.carryTurn && travel > 1e-6f * R) {
            const float a = std::min(kMaxTurn, std::atan(travel / R));
            const glm::vec3 axis = glm::normalize(glm::cross(n, across));
            for (int k = 0; k < 3; ++k) turn[k] = rotate(glm::mat3(1.0f)[k], axis, a);
            travel += a * core;
        }
        // A long drag widens the band so it does not fold: a little past the ring, then into the core.
        band = std::max({R - core, std::min(kBandPerTravel * travel, R), 1e-6f * R});
        core = std::clamp(kCarryReach * R - band, std::min(core, 0.4f * R), core);
    }

    // Each copy's pull, combined where copies meet as Move's weights are (the nearer copy wins).
    grabSum_.assign(grabAll_.size(), glm::dvec3(0.0));
    grabDen_.assign(grabAll_.size(), 0.0);
    size_t begin = 0, copy = 0;
    for (const auto& run : grabMirrors_) {
        const SymCopy& m = grabCopies_[copy++];
        const glm::vec3 driftDir = m.dir(driftDir_); // (Drift is mirrored with its copy)
        poolFor(run.first - begin, [&](size_t first, size_t last) { // (a copy holds a vertex once: no two threads share a slot)
            for (size_t i = begin + first; i < begin + last; ++i) {
                const uint32_t slot = grabSlot_[i];
                const glm::vec3 x = m.inversePoint(grabStart_[i]);
                float w = grabWeights_[i];
                glm::vec3 d(0.0f);
                if (bend) {
                    if (twist != 0.0f) d = rotate(x - grabPivot_, grabAlong_, twist) - (x - grabPivot_);
                    else if (curve.angle != 0.0f) d = curve.apply(x) - x;
                } else {
                    const float dist = grabDist_[i];
                    w *= 1.0f - smooth01((dist - core) / band);
                    // The turn's lever stops at the core's rim: further out the band would swing the further it is
                    // from the piece (a turned nose dragged the lip into steps).
                    glm::vec3 lever = x - p.center;
                    if (const float l = glm::length(lever); l > core) lever *= core / l;
                    d = drag + turn * lever - lever;
                }
                const double w4 = double(w) * w * double(w) * w;
                glm::vec3 moved = m.dir(d);
                if (driftAmount_ > 0.0f) moved += driftSlide(moved, grabNormals_[slot], driftDir, driftAmount_);
                grabSum_[slot] += glm::dvec3(moved) * (w4 * w);
                grabDen_[slot] += w4;
            }
        }, 4096);
        begin = run.first;
    }

    std::vector<glm::vec3>& target = mesh.layerTarget(layer_);
    const bool layered = !mesh.layers.empty();
    const float layerWeight = mesh.layerTargetWeight(layer_);
    poolFor(grabAll_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            if (grabKeep_[i] <= 0.0f) continue;
            glm::vec3 d(0.0f);
            if (grabDen_[i] > 0.0) d = glm::vec3(grabSum_[i] / grabDen_[i]) * grabKeep_[i];
            mesh.positions[grabAll_[i]] = grabBase_[i] + d;
        }
    }, 4096);

    // Rigid Carry: one tangential relax of the band (never the core), so what stretched evens out.
    const float travelled = std::min(1.0f, glm::length(drag) / (0.5f * R));
    if (!bend && travelled > 0.0f) {
        grabRelax_.assign(grabAll_.size(), glm::vec3(0.0f));
        size_t first = 0;
        for (const auto& run : grabMirrors_) {
            poolFor(run.first - first, [&](size_t b, size_t e) {
                for (size_t i = first + b; i < first + e; ++i) {
                    const float t = (grabDist_[i] - core) / band;
                    if (t <= 0.0f || t >= 1.0f) continue;
                    const uint32_t v = grabAll_[grabSlot_[i]];
                    const auto ring = mesh.neighbors(v);
                    if (ring.empty()) continue;
                    glm::vec3 mean(0.0f);
                    for (uint32_t u : ring) mean += mesh.positions[u];
                    glm::vec3 r = mean / float(ring.size()) - mesh.positions[v];
                    const glm::vec3 n = grabNormals_[grabSlot_[i]];
                    r -= n * glm::dot(r, n);
                    grabRelax_[grabSlot_[i]] = r * (2.0f * t * (1.0f - t) * travelled * grabKeep_[grabSlot_[i]] * grabWeights_[i]);
                }
            }, 2048);
            first = run.first;
        }
        for (size_t i = 0; i < grabAll_.size(); ++i) mesh.positions[grabAll_[i]] += grabRelax_[i];
    }
    if (layered)
        for (size_t i = 0; i < grabAll_.size(); ++i)
            target[grabAll_[i]] = grabBaseTarget_[i] + (mesh.positions[grabAll_[i]] - grabBase_[i]) / layerWeight;
}

} // namespace sf
