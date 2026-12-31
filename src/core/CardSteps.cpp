// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/CardSteps.h"

#include "core/ElasticPath.h"
#include "core/GrabField.h"
#include "core/IndexBits.h"
#include "core/Mesh.h"
#include "core/Sculpt.h"
#include "core/Symmetry.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>

namespace sf {

std::span<const CardKind* const> cardKinds() {
    static const std::array<const CardKind*, 1> all = {
        &elasticGrabCard(), // core/ElasticPath.cpp
    };
    return all;
}

glm::vec4 CardMap::at(glm::vec2 uv) const {
    if (width <= 0 || height <= 0) return glm::vec4(0.0f);
    const glm::vec2 p = glm::clamp(uv, glm::vec2(0.0f), glm::vec2(1.0f)) * glm::vec2(float(width), float(height)) - 0.5f, low = glm::floor(p), f = p - low;
    const auto texel = [&](int x, int y) { return texels[size_t(std::clamp(y, 0, height - 1)) * size_t(width) + size_t(std::clamp(x, 0, width - 1))]; };
    const int x = int(low.x), y = int(low.y);
    return glm::mix(glm::mix(texel(x, y), texel(x + 1, y), f.x), glm::mix(texel(x, y + 1), texel(x + 1, y + 1), f.x), f.y);
}

namespace {
glm::vec4 of(const SymCopy& m, CardNumber what, const glm::vec4& n) {
    const glm::vec3 a(n);
    switch (what) {
    case CardNumber::Place: return glm::vec4(m.point(a), n.w);
    case CardNumber::Way: return glm::vec4(m.dir(a), n.w);
    case CardNumber::Turn: return glm::vec4(m.dir(a) * m.handedness(), n.w);
    case CardNumber::Plain: break;
    }
    return n;
}
} // namespace

std::vector<glm::vec4> cardNumbers(const CardRun& run, std::span<const SymCopy> copies, const GrabField* shares, int kind) {
    const CardKind& k = *run.kind;
    const size_t steps = run.count();
    std::vector<glm::vec4> out;
    out.reserve(kCardHead + copies.size() * (k.head.size() + steps * k.step.size()));
    out.push_back(glm::vec4(float(steps), float(copies.size()), float(k.head.size()), float(k.step.size())));
    out.push_back(glm::vec4(float(kind), shares ? shares->radius : 0.0f, 0.0f, 0.0f));
    for (const SymCopy& m : copies)
        for (size_t i = 0; i < k.head.size(); ++i) {
            out.push_back(of(m, k.head[i], run.head[i]));
        }
    for (size_t s = 0; s < steps; ++s)
        for (const SymCopy& m : copies)
            for (size_t i = 0; i < k.step.size(); ++i) out.push_back(of(m, k.step[i], run.step(s)[i]));
    return out;
}

std::vector<glm::vec4> cardNumbers(std::span<const CardDrag> drags) {
    std::vector<glm::vec4> out;
    size_t last = 0;
    for (const CardDrag& d : drags) {
        const std::vector<glm::vec4> own = cardNumbers(d.run, d.copies, nullptr, d.kind);
        if (!out.empty()) out[last + 1].w = float(out.size());
        last = out.size();
        out.insert(out.end(), own.begin(), own.end());
    }
    return out;
}

CardPoint cardPoint(const CardRun& run, const Mesh& mesh, uint32_t v) {
    CardPoint p;
    p.start = mesh.positions[v];
    if (v < mesh.normals.size()) p.normal = mesh.normals[v];
    if (run.own)
        for (int i = 0; i < run.kind->own; ++i) p.own[i] = (*run.own)[size_t(v) * size_t(run.kind->own) + size_t(i)];
    return p;
}

void cardMove(const CardRun& run, std::span<const glm::vec4> numbers, const GrabField* shares, uint32_t v, CardPoint p, glm::vec3& x, glm::mat3* way) {
    const int steps = int(numbers[0].x), copies = int(numbers[0].y), head = int(numbers[0].z), step = int(numbers[0].w);
    const int first = int(kCardHead) + copies * head;
    if (shares && v < shares->code.size() && shares->code[v] == 1u) return; // (the table's first entry: nothing, for every copy)
    float share = 1.0f;
    glm::vec3 slope(0.0f);
    if (shares) share = cardShare(*shares, v, 0, slope);
    for (int i = 0; i < steps * copies; ++i) {
        const int c = i % copies;
        if (shares && copies > 1) share = cardShare(*shares, v, uint32_t(c), slope);
        if (share <= 0.0f && slope == glm::vec3(0.0f)) continue;
        glm::vec3 u(0.0f);
        glm::mat3 G(0.0f);
        run.kind->move(run, numbers.data() + int(kCardHead) + c * head, numbers.data() + first + i * step, p, x, way, u, way ? &G : nullptr);
        x += u * share;
        if (way) *way = *way + (G * *way) * share + glm::outerProduct(u, slope);
    }
}

static void cardMoveMany(const CardRun& run, std::span<const glm::vec4> numbers, const GrabField* shares, std::span<const uint32_t> which, std::span<const glm::vec3> from,
                  std::span<glm::vec3> to) {
    const int steps = int(numbers[0].x), copies = int(numbers[0].y), head = int(numbers[0].z), step = int(numbers[0].w);
    const int first = int(kCardHead) + copies * head;
    std::vector<float> share(size_t(copies) * kCardLanes, 1.0f);
    std::vector<uint8_t> moves(size_t(copies), 1);
    for (size_t b = 0; b < which.size(); b += kCardLanes) {
        const size_t n = std::min<size_t>(kCardLanes, which.size() - b);
        alignas(64) float x[kCardLanes], y[kCardLanes], z[kCardLanes];
        for (size_t k = 0; k < kCardLanes; ++k) { // (a short end is filled up with its last point)
            const glm::vec3& p = from[which[b + std::min(k, n - 1)]];
            x[k] = p.x, y[k] = p.y, z[k] = p.z;
        }
        if (shares)
            for (int c = 0; c < copies; ++c) {
                float* s = share.data() + size_t(c) * kCardLanes;
                bool any = false;
                for (size_t k = 0; k < kCardLanes; ++k) {
                    glm::vec3 slope;
                    s[k] = k < n ? cardShare(*shares, which[b + k], uint32_t(c), slope) : 0.0f;
                    any |= s[k] > 0.0f;
                }
                moves[size_t(c)] = any;
            }
        for (int i = 0; i < steps * copies; ++i) {
            const int c = i % copies;
            if (moves[size_t(c)]) run.kind->lanes(numbers.data() + int(kCardHead) + c * head, numbers.data() + first + i * step, x, y, z, share.data() + size_t(c) * kCardLanes);
        }
        for (size_t k = 0; k < n; ++k) to[b + k] = glm::vec3(x[k], y[k], z[k]);
    }
}

glm::vec3 cardNormal(const glm::mat3& F, const glm::vec3& n) {
    const glm::vec3 out = glm::cross(F[1], F[2]) * n.x + glm::cross(F[2], F[0]) * n.y + glm::cross(F[0], F[1]) * n.z;
    const float len = glm::length(out);
    return len > 1e-12f ? out / len : n;
}

std::vector<glm::vec4> cardReaches(const CardRun& run, std::span<const SymCopy> copies, size_t from) {
    std::vector<glm::vec4> out;
    for (size_t s = from; s < run.count(); ++s) {
        const glm::vec4* step = run.step(s);
        const float reach = run.kind->reach(run, step);
        for (const SymCopy& m : copies) out.push_back(glm::vec4(m.point(glm::vec3(step[0])), reach));
    }
    return out;
}

float cardShare(const GrabField& f, uint32_t v, uint32_t copy, glm::vec3& slope) {
    slope = glm::vec3(0.0f);
    const uint32_t code = v < f.code.size() ? f.code[v] : 0u, first = code >> GrabField::kCountBits;
    for (uint32_t i = first; i < first + (code & GrabField::kMaxEntries); ++i) {
        const GrabEntry e = unpackGrabEntry(f.words[size_t(i) * 2], f.words[size_t(i) * 2 + 1]);
        if (e.copy != copy && e.copy != kEveryCopy) continue;
        slope = e.slope / f.radius;
        return e.weight;
    }
    return 1.0f;
}

bool cardShares(const Mesh& mesh, size_t copies, bool apart, float radius, const std::function<float(size_t, uint32_t)>& share, GrabField& out) {
    out.clear();
    const size_t nv = mesh.vertexCount(), each = apart ? copies : 1;
    if (copies == 0 || copies > GrabField::kMaxEntries || !(radius > 0.0f)) return false;
    out.radius = radius;
    if (out.code.size() != nv) out.code.assign(nv, 0u);
    IndexBits near;
    near.resize(nv);
    near.insertParallel(nv, 4096, [&](size_t b, size_t e, IndexBits& set) {
        for (size_t i = b; i < e; ++i)
            for (size_t c = 0; c < each; ++c) {
                if (share(c, uint32_t(i)) == 1.0f) continue;
                set.insertLocal(uint32_t(i));
                for (uint32_t u : mesh.neighbors(uint32_t(i))) set.insertLocal(u); // (they go along whole, but the surface at them turns)
                break;
            }
    });
    near.take(out.verts);
    // The entries, block after block; the first is everybody's who stays put with all round it.
    constexpr size_t kBlock = 4096;
    const size_t nu = out.verts.size(), blocks = (nu + kBlock - 1) / kBlock;
    struct Block {
        std::vector<uint32_t> words;
        size_t first = 1;
    };
    std::vector<Block> found(blocks);
    std::vector<uint8_t> count(nu, 0);
    constexpr uint8_t kStill = 255;
    poolFor(nu, [&](size_t b, size_t e) {
        std::vector<uint32_t>& words = found[b / kBlock].words;
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = out.verts[i];
            const size_t before = words.size();
            bool still = true;
            for (size_t c = 0; c < each; ++c) {
                GrabEntry entry;
                entry.weight = share(c, v);
                entry.copy = apart ? uint32_t(c) : kEveryCopy;
                float area = 0.0f, least = entry.weight, most = entry.weight;
                for (uint32_t u : mesh.neighbors(v)) {
                    const float w = share(c, u);
                    least = std::min(least, w), most = std::max(most, w);
                }
                if (least != most) {
                    // Over the faces around, each by its area, as the normal is summed (Sculptor::grabField's); times the radius.
                    glm::vec3 sum(0.0f);
                    for (uint32_t ti : mesh.vertexTriangles(v)) {
                        const glm::uvec3& t = mesh.triangles[ti];
                        const glm::vec3 &p0 = mesh.positions[t.x], &p1 = mesh.positions[t.y], &p2 = mesh.positions[t.z];
                        const glm::vec3 fn = glm::cross(p1 - p0, p2 - p0);
                        const float len = glm::length(fn);
                        if (!(len > 1e-20f)) continue;
                        sum += glm::cross(fn / len, (p2 - p1) * share(c, t.x) + (p0 - p2) * share(c, t.y) + (p1 - p0) * share(c, t.z));
                        area += len;
                    }
                    if (area > 0.0f) entry.slope = sum * (radius / area);
                }
                still &= most == 0.0f;
                if (entry.weight == 1.0f && least == most) continue;
                words.resize(words.size() + 2);
                packGrabEntry(entry, &words[words.size() - 2]);
            }
            if (still) words.resize(before);
            count[i] = still ? kStill : uint8_t((words.size() - before) / 2);
        }
    }, kBlock);
    size_t total = 1;
    for (Block& b : found) b.first = total, total += b.words.size() / 2;
    if (total >= (size_t(1) << (32 - GrabField::kCountBits))) {
        out.clear();
        return false;
    }
    out.words.resize(total * 2);
    GrabEntry nothing;
    nothing.copy = kEveryCopy;
    packGrabEntry(nothing, out.words.data());
    poolFor(nu, [&](size_t b, size_t e) {
        const Block& from = found[b / kBlock];
        size_t next = from.first;
        std::copy(from.words.begin(), from.words.end(), out.words.begin() + std::ptrdiff_t(next * 2));
        for (size_t i = b; i < e; ++i) {
            const uint32_t n = count[i] == kStill ? 0u : count[i];
            out.code[out.verts[i]] = count[i] == kStill ? 1u : n ? uint32_t(next) << GrabField::kCountBits | n : 0u;
            next += n;
        }
    }, kBlock);
    return true;
}

CardCheck cardCheck(const CardRun& run, std::span<const SymCopy> copies, const Mesh& mesh, const GrabField* shares) {
    const std::vector<glm::vec4> numbers = cardNumbers(run, copies, shares, 0), reach = cardReaches(run, copies);
    const size_t nv = mesh.vertexCount();
    std::vector<float> far(nv, 0.0f);
    std::vector<uint8_t> out(nv, 0);
    poolFor(nv, [&](size_t b, size_t e) {
        for (size_t v = b; v < e; ++v) {
            glm::vec3 x = mesh.positions[v];
            cardMove(run, numbers, shares, uint32_t(v), cardPoint(run, mesh, uint32_t(v)), x, nullptr);
            far[v] = glm::distance(x, mesh.positions[v]);
            out[v] = x != mesh.positions[v] && std::none_of(reach.begin(), reach.end(), [&](const glm::vec4& r) { return glm::distance(glm::vec3(r), mesh.positions[v]) <= r.w; });
        }
    });
    CardCheck c;
    c.said = run.kind->most(run, copies.size());
    for (size_t v = 0; v < nv; ++v) c.moved += far[v] > 0.0f, c.beyond += out[v], c.farthest = std::max(c.farthest, far[v]);
    return c;
}

bool cardPieces(const CardRun& run, std::span<const SymCopy> copies, const Mesh& mesh, const GrabField* shares) {
    const auto lay = [&](const CardRun& r, Mesh m) {
        const std::vector<glm::vec4> numbers = cardNumbers(r, copies, shares, 0);
        std::vector<glm::vec3> to = m.positions;
        poolFor(to.size(), [&](size_t b, size_t e) {
            for (size_t v = b; v < e; ++v) cardMove(r, numbers, shares, uint32_t(v), cardPoint(r, m, uint32_t(v)), to[v], nullptr);
        });
        m.positions.swap(to);
        m.recomputeAllNormals();
        return m;
    };
    const Mesh once = lay(run, mesh);
    for (const size_t n : {size_t(1), run.whole / 3, run.whole / 2, run.whole}) {
        if (n == 0 || n > run.whole) continue;
        CardRun first = run, rest = run;
        first.steps.resize(n * run.kind->step.size()), first.whole = n;
        rest.drop(n);
        if (lay(rest, lay(first, mesh)).positions != once.positions) return false;
    }
    return true;
}

bool Sculptor::laysCard(const Mesh& mesh) const {
    return active_ && !dynTopo_.active() && !(micro_.active() && microMesh_ == &mesh) && mesh.layerTakesOffsets(layer_);
}

std::vector<SymCopy> Sculptor::cardCopies(const Mesh& mesh, const BVH& bvh, Symmetry sym, const glm::vec3& center, float radius) {
    resolveBind(mesh, bvh, sym, center, radius);
    return copies(sym);
}

// The whole drag at once: each point it moves goes through the list from where it stands. `shares` as the card had them (the mask and hidden faces are in
// them then); null: every point whole, but for what a mask, hidden faces or a lock hold back.
bool Sculptor::layCard(Mesh& mesh, BVH& bvh, const CardRun& run, std::span<const SymCopy> mirrors, const GrabField* shares) {
    if (!laysCard(mesh) || !run.kind || mirrors.empty()) return false;
    if (run.count() == 0) return true;
    auto clock = std::chrono::steady_clock::now();
    // A point first moves from where it stands, so whoever moves stands within one step's reach.
    const std::vector<glm::vec4> reach = cardReaches(run, mirrors);
    std::vector<uint32_t> region, found;
    std::vector<uint64_t> bits(mirrors.size() > 1 ? (mesh.vertexCount() + 63) / 64 : 0, 0);
    for (size_t c = 0; c < mirrors.size(); ++c) { // one ball a copy round all its steps
        glm::vec3 lo(reach[c]), hi = lo;
        for (size_t i = c; i < reach.size(); i += mirrors.size()) lo = glm::min(lo, glm::vec3(reach[i])), hi = glm::max(hi, glm::vec3(reach[i]));
        const glm::vec3 mid = 0.5f * (lo + hi);
        float r = 0.0f;
        for (size_t i = c; i < reach.size(); i += mirrors.size()) r = std::max(r, glm::distance(mid, glm::vec3(reach[i])) + reach[i].w);
        brushVertices(mesh, bvh, mid, r, found);
        if (bits.empty()) region.swap(found);
        else
            for (uint32_t v : found) bits[v >> 6] |= uint64_t(1) << (v & 63);
    }
    for (size_t w = 0; w < bits.size(); ++w)
        for (uint64_t left = bits[w]; left; left &= left - 1) region.push_back(uint32_t(w * 64) + uint32_t(std::countr_zero(left)));
    if (region.empty()) return true;
    const std::vector<glm::vec4> numbers = cardNumbers(run, mirrors, shares, 0);
    std::vector<glm::vec3> place(region.size());
    poolFor(region.size(), [&](size_t b, size_t e) {
        if (run.kind->lanes) return cardMoveMany(run, numbers, shares, std::span(region).subspan(b, e - b), mesh.positions, std::span(place).subspan(b, e - b));
        for (size_t i = b; i < e; ++i) {
            place[i] = mesh.positions[region[i]];
            cardMove(run, numbers, shares, region[i], cardPoint(run, mesh, region[i]), place[i], nullptr);
        }
    }, 1024);
    // Only what moves goes into the stroke's record.
    std::vector<uint32_t> which; // (its number in the region)
    grabVerts_.clear();
    for (size_t i = 0; i < region.size(); ++i)
        if (place[i] != mesh.positions[region[i]]) which.push_back(uint32_t(i)), grabVerts_.push_back(region[i]);
    if (grabVerts_.empty()) return true;
    grabMirrors_.assign(1, {grabVerts_.size(), glm::mat3(1.0f)});
    captureGrab(mesh);
    std::vector<glm::vec3>& target = mesh.layerTarget(layer_);
    const bool layered = !mesh.layers.empty();
    const float layer = mesh.layerTargetWeight(layer_);
    poolFor(which.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
            const float k = grabInfluence_[i];
            if (k <= 0.0f) continue;
            const uint32_t v = grabVerts_[i];
            const glm::vec3 x = shares || k >= 1.0f ? place[which[i]] : grabStart_[i] + (place[which[i]] - grabStart_[i]) * k;
            mesh.positions[v] = x;
            if (!layered) continue;
            // The layer's part of x, from x alone: a drag laid in several goes ends on the same number.
            glm::vec3 others = &target == &mesh.base ? glm::vec3(0.0f) : mesh.base[v];
            for (const auto& l : mesh.layers)
                if (&l.delta != &target) others += l.weight * l.delta[v];
            target[v] = (x - others) / layer;
        }
    }, 1024);
    timings.kernelMs += lapMs(clock);
    ++timings.dabs;
    timings.vertices += grabVerts_.size();
    updateStrokeNormals(mesh, grabVerts_); // (with the cavity terms: the upload packs them from strokeCurvature)
    timings.normalsMs += lapMs(clock);
    bvh.refit(mesh, grabVerts_);
    timings.bvhMs += lapMs(clock);
    return true;
}

} // namespace sf
