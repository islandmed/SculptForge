// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A mirrored stroke where the image is rounded (a plane that isn't along an axis through 0): of two twins only the one on the pen's side is reckoned, and the other
// goes to its image, so they are twins afterwards too. Not where a dab has two planes (one side masked, or other ground there): there each goes its
// own way. For lay() and LayAhead::hand(), both by this: what they give is the same, to the bit.
#pragma once

#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCells.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace sf {

struct LayPairs {
    const Mesh* mesh = nullptr; // null: nothing to do, each point by itself
    const ScreenSculpt::Twins* twins = nullptr;
    const LayWay* way = nullptr;
    glm::vec3 pen{0.0f}; // from the plane to the pen's side: the stroke's first dab's, for all of it

    LayPairs() = default;
    LayPairs(const Mesh& m, const ScreenSculpt::Twins* list, const LayWay& w, const std::vector<ScreenSculpt::OnMesh>& dabs) {
        if (!w.copy || dabs.empty() || ScreenSculpt::Twins::exactly(*w.copy) || !list || !list->fits(m, *w.copy)) return;
        mesh = &m, twins = list, way = &w;
        for (int i = 0; i < 3; ++i) { // across the plane, from what the image does to the axes (a pen on the plane itself gives no direction, only rounding)
            glm::vec3 e(0.0f);
            e[i] = 1.0f;
            if (const glm::vec3 d = e - w.copy->dir(e); glm::dot(d, d) > glm::dot(pen, pen)) pen = d;
        }
        const glm::vec3 first = dabs.front().kernel.center;
        if (glm::dot(pen, first - w.copy->point(first)) < 0.0f) pen = -pen;
        planes(dabs);
    }
    // To be told again when the dabs get their planes anew.
    void planes(const std::vector<ScreenSculpt::OnMesh>& dabs) { two = mesh && std::any_of(dabs.begin(), dabs.end(), [](const ScreenSculpt::OnMesh& d) { return d.twoPlanes(); }); }
    explicit operator bool() const { return mesh != nullptr; }
    // Some dab has two planes. Then a twin follows the reckoned one only if none such reached that one on its way (Point::parted). Till the first of them the two
    // go each other's image's way, and it asks for both places, so it reaches both of them or neither.
    bool two = false;

    // The one v goes with, if what holds the two back is alike: each side's dabs do to one what their images do to the other. Else v: it is reckoned itself.
    uint32_t with(uint32_t v) const {
        const uint32_t t = twins->at(*mesh, v);
        return t != v && alike(v, t) ? t : v;
    }
    bool reckoned(uint32_t v, uint32_t t) const { // of the two
        const float a = glm::dot(pen, mesh->positions[v] - mesh->positions[t]);
        return a != 0.0f ? a > 0.0f : v < t;
    }
    // How v moves, when its twin t moves by `move` (none: nor does v): to the image of where t is then.
    glm::vec3 beside(uint32_t v, uint32_t t, const glm::vec3& move) const {
        if (move == glm::vec3(0.0f)) return move;
        return onto(mesh->positions[v], way->copy->point(mesh->positions[t] + move));
    }
    // A point without a twin: one on the plane stays on it: halfway between where it comes and that place's image, so what each
    // stroke rounds doesn't add up. Any other: `move`.
    glm::vec3 alone(uint32_t v, const glm::vec3& move, bool parted) const {
        if (move == glm::vec3(0.0f) || twins->of[v] != v || parted || !alike(v, v)) return move;
        const glm::vec3 &p = mesh->positions[v], off = glm::abs(p - way->copy->point(p));
        if (std::max({off.x, off.y, off.z}) > 2.0f * ScreenSculpt::Twins::within(p, p, way->copy->pivot)) return move;
        const glm::vec3 to = p + move;
        return onto(p, 0.5f * (to + way->copy->point(to)));
    }

private:
    // The move that, added to `from`, comes out at `to`. (Not to the last bit where a coordinate passes 0: `to` is finer there than a move can be.)
    static glm::vec3 onto(const glm::vec3& from, const glm::vec3& to) {
        glm::vec3 by = to - from;
        for (int i = 0; i < 3; ++i) {
            if (from[i] + by[i] == to[i]) continue;
            for (const float way : {-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()})
                if (const float other = std::nextafter(by[i], way); from[i] + other == to[i]) {
                    by[i] = other;
                    break;
                }
        }
        return by;
    }
    bool alike(uint32_t v, uint32_t t) const {
        const auto of = [](std::span<const float> all, uint32_t i) { return all.empty() ? 1.0f : std::max(all[i], 0.0f); };
        const std::span<const float> &own = way->weights, &image = way->others;
        if (own.empty() && image.empty()) return true;
        constexpr float kHair = 1.0e-5f; // (a mask painted on both sides at once is rounded too)
        if (std::abs(of(own, v) - of(image, t)) > kHair || std::abs(of(image, v) - of(own, t)) > kHair) return false;
        if (!way->carries) return true;
        const auto leans = [&](std::span<const float> all, uint32_t i) { return all.empty() ? glm::vec3(0.0f) : weightLeans(*mesh, [&](uint32_t n) { return all[n]; }, i); };
        const auto turned = [&](const glm::vec3& a, const glm::vec3& b) {
            const glm::vec3 d = way->copy->dir(a) - b;
            return glm::dot(d, d) <= 1.0e-6f * (glm::dot(a, a) + glm::dot(b, b));
        };
        return turned(leans(own, v), leans(image, t)) && turned(leans(image, v), leans(own, t));
    }
};

} // namespace sf
