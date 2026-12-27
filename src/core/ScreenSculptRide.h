// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// How a Micro level's base goes through a stroke's dabs: ScreenSculpt::lay() with all of them at once, MeshRay dab by dab as the pen goes.
#pragma once

#include "core/IndexBits.h"
#include "core/Micro.h"
#include "core/ScreenSculpt.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <bit>
#include <array>
#include <cmath>
#include <memory>
#include <span>
#include <vector>

namespace sf {

// A Micro level's base on its way through a stroke's dabs. Its heights stand on its normals, so a normal a few degrees off asks the next dab at the wrong
// place: before each dab the points it may reach have theirs made from the triangles round them as the dabs before left those, as the mesh makes them.
// Nothing here hangs on the threads, nor on the order the points came in: every dab asks them all where the dabs before left them.
struct Ride {
    using OnMesh = ScreenSculpt::OnMesh;
    static constexpr size_t kBlock = 256, kGrain = 1 << 14;
    static constexpr uint32_t kNone = ~0u;
    const Mesh& mesh;
    std::span<const float> weights;
    std::vector<uint32_t> who; // the points in reach and those beside them, by number: a place in this list is a slot
    std::vector<glm::vec3> from;          // Point::from, for the brushes that keep one
    std::vector<glm::vec3> feet, normals; // (a normal is the one its last dab asked at: refresh() makes them all new)
    std::vector<float> heights, notes;
    size_t beyond = 0, taken = 0;         // points no float holds any more; (tests) points asked by a dab

    Ride(const Mesh& m, std::span<const float> held, const std::vector<uint32_t>& reached) : mesh(m), weights(held) {
        const size_t nv = mesh.vertexCount();
        IndexBits set;
        set.resize(nv);
        set.insertParallel(reached.size(), 4096, [&](size_t b, size_t e, IndexBits& in) {
            for (size_t i = b; i < e; ++i) {
                in.insertLocal(reached[i]);
                for (uint32_t u : mesh.neighbors(reached[i])) in.insertLocal(u);
            }
        });
        set.take(who);
        bits_.assign((nv + 63) / 64, 0), before_.resize(bits_.size());
        poolFor(bits_.size(), [&](size_t b, size_t e) {
            size_t i = size_t(std::lower_bound(who.begin(), who.end(), uint32_t(b * 64)) - who.begin());
            for (size_t w = b; w < e; ++w)
                for (before_[w] = uint32_t(i); i < who.size() && who[i] / 64 == w; ++i) bits_[w] |= uint64_t(1) << (who[i] & 63);
        }, 1 << 12);
        const size_t n = who.size();
        feet.resize(n), normals.resize(n), heights.resize(n), moves_.assign(n, 0), moved_.assign(n, 0), boxes_.resize((n + kBlock - 1) / kBlock);
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t s = b; s < e; ++s) {
                feet[s] = mesh.positions[who[s]];
                heights[s] = glm::dot(microShownCorner(mesh, who[s], &normals[s]) - feet[s], normals[s]);
            }
        }, kGrain);
        poolFor(reached.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) moves_[slot(reached[i])] = weights.empty() || weights[reached[i]] > 0.0f;
        }, kGrain);
        poolFor(boxes_.size(), [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) boxes_[k] = boxOf(k);
        }, 64);
    }

    // For points that come as the dabs reach them (add()).
    explicit Ride(const Mesh& m) : mesh(m), pages_(m.vertexCount() / kPage + 1) {}
    bool has(uint32_t v) const { return slot(v) != kNone; }
    // Each a point it hasn't yet, once; none that a dab taken so far moves. `held`: what it moves of a whole dab, one for each, or none: all of it.
    void add(std::span<const uint32_t> points, std::span<const float> held) {
        const size_t was = who.size(), n = was + points.size();
        who.insert(who.end(), points.begin(), points.end());
        for (size_t i = 0; i < points.size(); ++i) {
            auto& page = pages_[points[i] / kPage];
            if (!page) page = std::make_unique<Page>(), page->fill(kNone);
            (*page)[points[i] % kPage] = uint32_t(was + i);
        }
        if (!held.empty() && own_.empty()) own_.assign(was, 1.0f);
        if (!own_.empty()) own_.resize(n, 1.0f), std::copy(held.begin(), held.end(), own_.begin() + std::ptrdiff_t(was));
        if (!from.empty()) from.resize(n, ScreenSculpt::Point{}.from);
        if (!notes.empty()) notes.resize(n, 0.0f);
        feet.resize(n), normals.resize(n), heights.resize(n), moves_.resize(n, 0), moved_.resize(n, 0), boxes_.resize((n + kBlock - 1) / kBlock);
        poolFor(points.size(), [&](size_t b, size_t e) {
            for (size_t s = was + b; s < was + e; ++s) {
                feet[s] = mesh.positions[who[s]];
                heights[s] = glm::dot(microShownCorner(mesh, who[s], &normals[s]) - feet[s], normals[s]);
                moves_[s] = weightAt(uint32_t(s)) > 0.0f;
            }
        }, 1 << 11);
        const size_t first = was / kBlock;
        poolFor(boxes_.size() - first, [&](size_t b, size_t e) {
            for (size_t k = first + b; k < first + e; ++k) boxes_[k] = boxOf(k);
        }, 64);
    }
    // Any point of the mesh as the dabs so far leave it.
    glm::vec3 footOf(uint32_t v) const {
        const uint32_t s = slot(v);
        return s == kNone ? mesh.positions[v] : feet[s];
    }
    glm::vec3 normalNow(uint32_t v) const {
        glm::vec3 own;
        if (const uint32_t s = slot(v); s != kNone) own = normals[s];
        else microShownCorner(mesh, v, &own);
        return normalOf(v, own);
    }

    void through(std::span<const OnMesh> dabs, bool all = false) { // all: (tests) every normal anew before each dab, not only those it asks for
        if (std::any_of(dabs.begin(), dabs.end(), [](const OnMesh& d) { return d.rule && d.rule->remembers; })) notes.resize(who.size(), 0.0f);
        if (from.empty() && std::any_of(dabs.begin(), dabs.end(), [](const OnMesh& d) { return d.rule || d.kernel.type == BrushType::Clay; })) from.assign(who.size(), ScreenSculpt::Point{}.from);
        for (const OnMesh& d : dabs) {
            if (all) refresh();
            lay(d);
        }
    }
    void refresh() { // (tests)
        std::vector<glm::vec3> now(who.size());
        for (size_t s = 0; s < who.size(); ++s) now[s] = normalOf(who[s], normals[s]);
        normals.swap(now);
    }

private:
    static constexpr size_t kPage = 4096;
    using Page = std::array<uint32_t, kPage>;
    struct Box {
        glm::vec3 lo{0.0f}, hi{0.0f};
        float high = -1.0f; // the highest of them; below 0: none that moves
    };
    std::vector<uint64_t> bits_; // the points in `who`, and how many of them come before each word: a point's slot without a list as long as the mesh
    std::vector<uint32_t> before_, active_, blocks_;
    std::vector<std::unique_ptr<Page>> pages_; // the same for points that come one by one: their slots, by number
    std::vector<float> own_;                    // ... and what holds them, by slot
    std::vector<uint8_t> moves_, moved_; // by slot: may move; a dab has moved it
    std::vector<Box> boxes_;
    std::vector<glm::vec3> ends_, turned_; // of each active point: its foot after the dab, and the normal it was asked at

    float weightAt(uint32_t s) const { return !own_.empty() ? own_[s] : weights.empty() ? 1.0f : weights[who[s]]; }
    uint32_t slot(uint32_t v) const {
        if (!pages_.empty()) {
            const Page* page = pages_[v / kPage].get();
            return page ? (*page)[v % kPage] : kNone;
        }
        const uint64_t w = bits_[v >> 6], bit = uint64_t(1) << (v & 63);
        return w & bit ? before_[v >> 6] + uint32_t(std::popcount(w & (bit - 1))) : kNone;
    }
    glm::vec3 shown(uint32_t s) const { return feet[s] + normals[s] * heights[s]; }
    Box boxOf(size_t k) const {
        Box out;
        for (size_t s = k * kBlock; s < std::min((k + 1) * kBlock, who.size()); ++s) {
            if (!moves_[s]) continue;
            const glm::vec3 x = shown(uint32_t(s));
            out.lo = out.high < 0.0f ? x : glm::min(out.lo, x), out.hi = out.high < 0.0f ? x : glm::max(out.hi, x), out.high = std::max(out.high, std::abs(heights[s]));
        }
        return out;
    }
    template <class Fill>
    void list(size_t n, size_t grain, std::vector<uint32_t>& out, const Fill& fill) { // in order, whatever the threads
        std::vector<std::vector<uint32_t>> parts((n + grain - 1) / grain);
        poolFor(n, [&](size_t b, size_t e) { fill(b, e, parts[b / grain]); }, grain);
        out.clear();
        for (const auto& p : parts) out.insert(out.end(), p.begin(), p.end());
    }
    // As Mesh::updateNormals makes it, from where the points round it are now. One nothing has moved round keeps its `own`.
    glm::vec3 normalOf(uint32_t v, const glm::vec3& own) const {
        glm::vec3 sum(0.0f);
        bool any = false;
        const auto foot = [&](uint32_t p) {
            const uint32_t u = slot(p);
            if (u == kNone) return mesh.positions[p];
            any = any || moved_[u];
            return feet[u];
        };
        for (uint32_t t : mesh.vertexTriangles(v)) {
            const glm::uvec3 tr = mesh.triangles[t];
            const glm::vec3 x = foot(tr.x), y = foot(tr.y), z = foot(tr.z);
            sum += glm::cross(y - x, z - x);
        }
        const float len = glm::length(sum);
        return any && len > 1e-20f ? sum / len : own;
    }

    void lay(const OnMesh& d) {
        // Those it may reach: a point still stands on an older normal, so it swings about its foot by twice its height at most.
        const float reach = d.reach() * 1.0001f;
        list(boxes_.size(), 64, active_, [&](size_t b, size_t e, std::vector<uint32_t>& in) {
            for (size_t k = b; k < e; ++k) {
                const Box& box = boxes_[k];
                if (box.high < 0.0f || glm::distance(d.kernel.center, glm::clamp(d.kernel.center, box.lo, box.hi)) > reach + 2.0f * box.high) continue;
                for (size_t s = k * kBlock; s < std::min((k + 1) * kBlock, who.size()); ++s)
                    if (moves_[s] && glm::distance(d.kernel.center, shown(uint32_t(s))) <= reach + 2.0f * std::abs(heights[s])) in.push_back(uint32_t(s));
            }
        });
        const size_t n = active_.size();
        taken += n;
        ends_.resize(n), turned_.resize(n);
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t a = b; a < e; ++a) {
                const uint32_t s = active_[a], v = who[s];
                turned_[a] = normalOf(v, normals[s]);
                const glm::vec3 x = feet[s] + turned_[a] * heights[s];
                ScreenSculpt::Point at{x, from.empty() ? ScreenSculpt::Point{}.from : from[s], turned_[a], weightAt(s), v, notes.empty() ? 0.0f : notes[s]};
                if (!from.empty() && glm::distance(x, d.kernel.center) < d.reach()) d.remember(at), from[s] = at.from;
                glm::vec3 by(0.0f);
                ends_[a] = d.offset(at, by) ? feet[s] + by : feet[s];
                if (!notes.empty()) notes[s] = at.note;
            }
        }, 1 << 11);
        std::vector<size_t> lost((n + kGrain - 1) / kGrain, 0);
        poolFor(n, [&](size_t b, size_t e) {
            for (size_t a = b; a < e; ++a) {
                const uint32_t s = active_[a];
                normals[s] = turned_[a];
                if (ends_[a] == feet[s]) continue;
                if (std::isfinite(ends_[a].x + ends_[a].y + ends_[a].z)) feet[s] = ends_[a], moved_[s] = 1;
                else ++lost[a / kGrain];
            }
        }, kGrain);
        for (size_t l : lost) beyond += l;
        blocks_.clear();
        for (uint32_t s : active_)
            if (blocks_.empty() || blocks_.back() != s / kBlock) blocks_.push_back(uint32_t(s / kBlock));
        poolFor(blocks_.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) boxes_[blocks_[i]] = boxOf(blocks_[i]);
        }, 64);
    }
};

} // namespace sf
