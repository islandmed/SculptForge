// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A kind of step only the tests have (core/CardSteps.h), with everything a kind may bring: numbers per point (where it is drawn to), a map (how far along
// the step's way), an axis that mirrors, and steps that work on what the one before left. And one that says too small a reach.
#pragma once

#include "core/CardSteps.h"
#include "core/ElasticPath.h"
#include "core/Mesh.h"
#include "core/Symmetry.h"

#include <algorithm>
#include <cmath>

namespace sf {

// Its numbers for a point: where it is drawn to, how strongly. Both change from point to point, so they turn the normal too (`way`).
inline void cardProbeOwn(const glm::vec3& p, glm::vec4* own) {
    own[0] = glm::vec4(p + 0.25f * glm::vec3(0.3f * std::sin(9.0f * p.y), 0.2f * std::cos(7.0f * p.x), 0.8f), 0.0f);
    own[1] = glm::vec4(0.5f + 0.5f * std::sin(11.0f * p.x), 0.0f, 0.0f, 0.0f);
}
inline void cardProbeMove(const CardRun& run, const glm::vec4* head, const glm::vec4* step, const CardPoint& p, const glm::vec3& x, const glm::mat3* way, glm::vec3& u, glm::mat3* G) {
    const glm::vec3 r = x - glm::vec3(step[0]);
    const float R = head[0].x, q = 1.0f - glm::dot(r, r) / (R * R);
    if (q <= 0.0f) return;
    const glm::vec3 side(step[1]), up(step[2]);
    const glm::vec2 uv = glm::vec2(glm::dot(r, side), glm::dot(r, up)) / R * 0.5f + 0.5f;
    const glm::vec3 to = (glm::vec3(p.own[0]) - p.start) * (step[0].w * p.own[1].x), out = p.normal * (head[0].y * run.map->at(uv).x), d = to + out + glm::cross(glm::vec3(head[1]), r) * step[1].w;
    u += d * (q * q);
    if (G) {
        const glm::vec3 a = glm::vec3(head[1]) * step[1].w;
        *G += glm::outerProduct(d * (-4.0f * q / (R * R)), r) + glm::mat3(0.0f, a.z, -a.y, -a.z, 0.0f, a.x, a.y, -a.x, 0.0f) * (q * q);
        const glm::vec3 s = p.start;
        const glm::mat3 A = glm::mat3(0.0f, -0.35f * std::sin(7.0f * s.x), 0.0f, 0.675f * std::cos(9.0f * s.y), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f) * p.own[1].x +
                            glm::outerProduct(glm::vec3(p.own[0]) - s, glm::vec3(5.5f * std::cos(11.0f * s.x), 0.0f, 0.0f));
        *G += A * glm::inverse(*way) * (step[0].w * q * q);
    }
}
inline float cardProbeReach(const CardRun& run, const glm::vec4*) { return run.head[0].x; }
inline float cardProbeSmall(const CardRun& run, const glm::vec4*) { return 0.6f * run.head[0].x; }
inline float cardProbeMost(const CardRun& run, size_t copies) {
    float most = 0.0f;
    for (size_t i = 0; i < run.count(); ++i) most += 0.3f * std::abs(run.step(i)[0].w) + std::abs(run.head[0].y) + run.head[0].x * std::abs(run.step(i)[1].w);
    return most * float(copies);
}
inline const char* const kCardProbeSH = R"(
void cardProbe(int head, int step, CardPoint p, vec3 x, mat3 way, inout vec3 u, inout mat3 G) {
    vec4 how = cardNumber(head), at = cardNumber(step), side = cardNumber(step + 1), up = cardNumber(step + 2);
    vec3 r = x - at.xyz, axis = cardNumber(head + 1).xyz;
    float R = how.x, q = 1.0 - dot(r, r) / (R * R);
    if (q <= 0.0) return;
    vec2 uv = vec2(dot(r, side.xyz), dot(r, up.xyz)) / R * 0.5 + 0.5;
    vec3 d = (p.own0.xyz - p.start) * (at.w * p.own1.x) + p.normal * (how.y * cardMap(uv).x) + cross(axis, r) * side.w, a = axis * side.w;
    u += d * (q * q);
    G += outerProduct(d * (-4.0 * q / (R * R)), r) + mat3(0.0, a.z, -a.y, -a.z, 0.0, a.x, a.y, -a.x, 0.0) * (q * q);
    vec3 s = p.start;
    mat3 A = mat3(0.0, -0.35 * sin(7.0 * s.x), 0.0, 0.675 * cos(9.0 * s.y), 0.0, 0.0, 0.0, 0.0, 0.0) * p.own1.x + outerProduct(p.own0.xyz - s, vec3(5.5 * cos(11.0 * s.x), 0.0, 0.0));
    G += A * inverse(way) * (at.w * q * q);
}
)";
inline const CardKind& cardProbe(bool small = false) {
    using enum CardNumber;
    static const CardKind good{"Probe", {Plain, Turn}, {Place, Way, Way}, 2, false, cardProbeMove, cardProbeReach, cardProbeMost, kCardProbeSH};
    static const CardKind bad{"Probe", {Plain, Turn}, {Place, Way, Way}, 2, false, cardProbeMove, cardProbeSmall, cardProbeMost, kCardProbeSH};
    return small ? bad : good;
}
// A drag of it over the top of a ball of radius 1.
inline CardRun cardProbeRun(const Mesh& mesh, bool small = false) {
    CardRun r;
    r.kind = &cardProbe(small);
    r.radius = 0.4f;
    r.head = {glm::vec4(0.4f, 0.03f, 0.0f, 0.0f), glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)};
    for (int i = 0; i < 9; ++i) {
        const float a = 0.12f * float(i);
        r.steps.insert(r.steps.end(), {glm::vec4(0.35f - 0.02f * float(i), a, std::sqrt(std::max(0.0f, 0.87f - a * a)), 0.12f), glm::vec4(1.0f, 0.0f, 0.0f, 0.05f), glm::vec4(0.0f, 1.0f, 0.0f, 0.0f)});
    }
    r.whole = 8;
    auto own = std::make_shared<std::vector<glm::vec4>>();
    own->resize(mesh.positions.size() * 2);
    for (size_t v = 0; v < mesh.positions.size(); ++v) cardProbeOwn(mesh.positions[v], &(*own)[v * 2]);
    r.own = own;
    auto map = std::make_shared<CardMap>();
    map->width = 32, map->height = 24;
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 32; ++x) map->texels.push_back(glm::vec4(0.5f + 0.5f * std::sin(0.7f * float(x)) * std::cos(0.5f * float(y)), 0.0f, 0.0f, 0.0f));
    r.map = map;
    return r;
}
inline CardRun cardGrabRun() {
    ElasticPath path;
    path.begin(glm::vec3(0.4f, 0.0f, std::sqrt(0.84f)), 0.4f, KelvinletSettings{});
    path.dragTo(glm::vec3(0.45f, 0.5f, 1.0f), 0.9f), path.dragTo(glm::vec3(0.1f, 0.65f, 1.05f), 0.9f);
    return path.run();
}
// The same drag by a kind that lays the symmetry as steps of its own: each copy's step in the list, for one plain copy. (Elastic Grab's head is no copy's.)
inline CardRun cardOwnSides(CardRun run, std::span<const SymCopy> copies) {
    const size_t from = kCardHead + copies.size() * run.kind->head.size();
    const std::vector<glm::vec4> numbers = cardNumbers(run, copies, nullptr, 0);
    run.steps.assign(numbers.begin() + std::ptrdiff_t(from), numbers.end());
    run.whole *= copies.size();
    return run;
}

} // namespace sf
