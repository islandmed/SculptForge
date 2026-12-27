// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Which of a stroke's dabs reach a point, without asking every one: for lay() and what goes over all of a mesh's points beside it.
#pragma once

#include "core/ScreenSculpt.h"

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

    DabCells(const std::vector<OnMesh>& dabs, float wider) : DabCells(dabs, [wider](const OnMesh& d) { return d.reach() * wider; }) {}
    template <class ReachOf>
    DabCells(const std::vector<OnMesh>& dabs, const ReachOf& reachOf) {
        from = glm::vec3(1e30f), to = glm::vec3(-1e30f);
        float widest = 0.0f;
        for (const OnMesh& d : dabs) {
            const float reach = reachOf(d);
            from = glm::min(from, d.kernel.center - reach), to = glm::max(to, d.kernel.center + reach);
            widest = std::max(widest, reach);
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
            if (dabs[k].take(p, normals, leans, &image)) go(own, p.x, k + 1), go(other, image.copy->point(p.x), k + 1);
        }
    }
};

} // namespace sf
