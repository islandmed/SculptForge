// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Which of a stroke's dabs reach a point, without asking every one, and a point's way through them: for lay() and what goes over all of a mesh's points beside it.
#pragma once

#include "core/ScreenSculpt.h"
#include "core/ScreenSculptLeans.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sf {

// Which dabs reach a place: cells over the stroke's box, each with its dabs in order.
struct DabCells {
    using OnMesh = ScreenSculpt::OnMesh;
    glm::vec3 from{0.0f}, to{0.0f};
    float inv = 1.0f;
    glm::ivec3 n{1};
    std::vector<uint32_t> first, at;
    std::vector<float> two; // of the dabs with two planes the reach, squared, of the others -1; empty: there are none

    DabCells(const std::vector<OnMesh>& dabs, float wider) : DabCells(dabs, [wider](const OnMesh& d) { return d.reach() * wider; }) {}
    template <class ReachOf>
    DabCells(const std::vector<OnMesh>& dabs, const ReachOf& reachOf) {
        from = glm::vec3(1e30f), to = glm::vec3(-1e30f);
        float widest = 0.0f;
        for (const OnMesh& d : dabs) {
            const float reach = reachOf(d);
            from = glm::min(from, d.kernel.center - reach), to = glm::max(to, d.kernel.center + reach);
            widest = std::max(widest, reach);
            if (!d.twoPlanes()) continue;
            if (two.empty()) two.assign(dabs.size(), -1.0f);
            two[size_t(&d - dabs.data())] = reach * reach;
        }
        const glm::vec3 box = to - from;
        const float cell = std::max({widest / 3.0f, std::max({box.x, box.y, box.z}) / 48.0f, 1e-20f});
        inv = 1.0f / cell;
        n = glm::ivec3(box * inv) + 1;
        std::vector<std::vector<uint32_t>> in(size_t(n.x) * size_t(n.y) * size_t(n.z));
        for (size_t k = 0; k < dabs.size(); ++k) {
            const PlaneKernel& d = dabs[k].kernel;
            const float reach = reachOf(dabs[k]);
            const glm::ivec3 a = cell3(d.center - reach), b = cell3(d.center + reach);
            for (int z = a.z; z <= b.z; ++z)
                for (int y = a.y; y <= b.y; ++y)
                    for (int x = a.x; x <= b.x; ++x) {
                        const glm::vec3 c = from + glm::vec3(x, y, z) * cell, gap = d.center - glm::clamp(d.center, c, c + cell);
                        if (glm::dot(gap, gap) < reach * reach * 1.001f) in[index({x, y, z})].push_back(uint32_t(k)); // (a hair more: the cells' borders are rounded)
                    }
        }
        first.reserve(in.size() + 1);
        first.push_back(0);
        for (const auto& list : in) at.insert(at.end(), list.begin(), list.end()), first.push_back(uint32_t(at.size()));
    }
    glm::ivec3 cell3(const glm::vec3& p) const { return glm::clamp(glm::ivec3((p - from) * inv), glm::ivec3(0), n - 1); }
    size_t index(const glm::ivec3& c) const { return (size_t(c.z) * size_t(n.y) + size_t(c.y)) * size_t(n.x) + size_t(c.x); }
    // The cell of a point, or none where no dab reaches at first (only what a dab reaches moves, so then none ever does).
    bool start(const glm::vec3& p, size_t& cell) const {
        if (!(p.x >= from.x && p.y >= from.y && p.z >= from.z && p.x <= to.x && p.y <= to.y && p.z <= to.z)) return false;
        cell = index(cell3(p));
        return first[cell] < first[cell + 1];
    }
    // Of the dabs that may reach the cell, any one for which `is`(its number).
    template <class Is>
    bool any(size_t cell, const Is& is) const { return std::any_of(at.begin() + std::ptrdiff_t(first[cell]), at.begin() + std::ptrdiff_t(first[cell + 1]), is); }
    // p, in `cell`, through the dabs in order.
    void through(const std::vector<OnMesh>& dabs, ScreenSculpt::Point& p, size_t cell, bool normals, const glm::vec3& leans) const {
        for (uint32_t a = first[cell]; a < first[cell + 1]; ++a) {
            const uint32_t k = at[a];
            if (!dabs[k].take(p, normals, leans)) continue;
            if (const size_t now = index(cell3(p.x)); now != cell) { // (it wandered: the dabs after this one that reach the next cell)
                cell = now;
                a = uint32_t(std::upper_bound(at.begin() + first[cell], at.begin() + first[cell + 1], k) - at.begin()) - 1;
            }
        }
    }
    // p through the dabs, and with `image` through their images too, each dab's two moves together, in the dabs' order.
    void through(const std::vector<OnMesh>& dabs, ScreenSculpt::Point& p, bool normals, const glm::vec3& leans, const OnMesh::Image& image) const {
        struct List {
            size_t cell = ~size_t(0);
            const uint32_t *next = nullptr, *end = nullptr;
        } own, other;
        const auto go = [&](List& l, const glm::vec3& x, uint32_t from) { // to the first dab from `from` on that reaches the cell of x
            const size_t c = index(cell3(x));
            if (c != l.cell) l.cell = c, l.end = at.data() + first[c + 1], l.next = std::lower_bound(at.data() + first[c], l.end, from);
        };
        go(own, p.x, 0), go(other, image.copy->point(p.x), 0);
        while (own.next != own.end || other.next != other.end) {
            const uint32_t k = std::min(own.next != own.end ? *own.next : ~0u, other.next != other.end ? *other.next : ~0u);
            if (own.next != own.end && *own.next == k) ++own.next;
            if (other.next != other.end && *other.next == k) ++other.next;
            if (!two.empty() && !p.parted) {
                const glm::vec3 a = p.x - dabs[k].kernel.center, b = image.copy->point(p.x) - dabs[k].kernel.center;
                p.parted = std::min(glm::dot(a, a), glm::dot(b, b)) < two[k];
            }
            if (dabs[k].take(p, normals, leans, &image)) go(own, p.x, k + 1), go(other, image.copy->point(p.x), k + 1);
        }
    }
};

// A point of no triangle: no brush reaches it on the mesh (its tree has the triangles' points only), and nobody sees it.
inline bool loose(const Mesh& mesh, uint32_t v) {
    const auto ring = mesh.neighbors(v);
    return ring.begin() == ring.end();
}

// A point of the mesh on its way through a stroke's dabs. Where it goes depends on itself and on the dabs in their order, not on which of them come together:
// lay() takes them all at once, LayAhead as they are drawn, both by this.
struct LayWay {
    const Mesh* mesh = nullptr;
    std::span<const float> weights, others; // Scratch's: of the dabs, of their images; empty: all of it
    const SymCopy* copy = nullptr;          // with a mirror image
    bool along = false;                     // the mesh has normals
    bool carries = false;                   // ... and a dab's rule reads them

    LayWay() = default;
    LayWay(const Mesh& m, const ScreenSculpt::Scratch& scratch, const SymCopy* image) : mesh(&m), copy(image), along(m.normals.size() == m.positions.size()) {
        if (scratch.weights.size() == m.positions.size()) weights = scratch.weights;
        others = image && scratch.imageWeights.size() == m.positions.size() ? scratch.imageWeights : weights;
    }
    void reads(const std::vector<ScreenSculpt::OnMesh>& dabs) {
        carries = carries || (along && std::any_of(dabs.begin(), dabs.end(), [](const ScreenSculpt::OnMesh& d) { return d.rule && d.rule->normals; }));
    }
    // How far beyond a dab's reach a point has to be offered to it: a normal is kept up from places a hundredth of a radius beside the point (OnMesh::take).
    float wider() const { return carries ? 1.02f : 1.0f; }
    bool hidden(uint32_t v) const { return weights.size() && weights[v] < 0.0f; }
    bool hiddenToImage(uint32_t v) const { return others.size() && others[v] < 0.0f; }
    // In a cell some dab may reach, by itself or by its image.
    bool near(const DabCells& cells, const glm::vec3& x, uint32_t v) const {
        size_t cell = 0;
        return (cells.start(x, cell) && !hidden(v)) || (copy && cells.start(copy->point(x), cell) && !hiddenToImage(v));
    }
    ScreenSculpt::Point point(uint32_t v) const {
        return {mesh->positions[v], ScreenSculpt::Point{}.from, along ? mesh->normals[v] : glm::vec3(0.0f, 0.0f, 1.0f), weights.empty() ? 1.0f : weights[v], v, 0.0f};
    }
    void go(const DabCells& cells, const std::vector<ScreenSculpt::OnMesh>& dabs, ScreenSculpt::Point& p) const {
        const uint32_t v = p.index;
        const float other = !copy ? 0.0f : others.empty() ? 1.0f : others[v];
        if (!(p.weight > 0.0f) && !(other > 0.0f)) return;
        const auto leansOf = [&](std::span<const float> all) { return weightLeans(*mesh, [&](uint32_t n) { return all[n]; }, v); };
        const glm::vec3 lean = carries && !weights.empty() ? leansOf(weights) : glm::vec3(0.0f);
        if (copy) cells.through(dabs, p, carries, lean, {copy, other, others.data() == weights.data() || !carries ? lean : leansOf(others)});
        else cells.through(dabs, p, cells.index(cells.cell3(p.x)), carries, lean);
    }
};

} // namespace sf
