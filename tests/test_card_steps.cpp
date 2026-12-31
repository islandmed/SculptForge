// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A drag as a list of steps (core/CardSteps.h): the derivative a point carries is that of its way, a kind that says too small a reach is found out, the
// weights hold back what they say, and the mesh takes what the numbers say, to the bit. (That the card shows the same: tests/tools/card_steps.cpp.)
#include "TestHarness.h"

#include "CardProbe.h"
#include "core/Commands.h"
#include "core/GrabField.h"
#include "core/Primitives.h"
#include "core/Sculpt.h"

#include <algorithm>
#include <cstdio>
#include <vector>

using namespace sf;

namespace {
const Symmetry kNone{false, false, false}, kX{true, false, false};
float half(const Mesh& m, uint32_t v) { return glm::clamp(0.5f + 4.0f * m.positions[v].y, 0.0f, 1.0f); }
} // namespace

TEST(card_steps_derivative_is_the_ways) {
    // The numbers of a point change with where it stands: that turns the normal too. (Without the map: the kind leaves its relief out of the derivative.)
    const Mesh ball = makeIcosphere(5);
    CardRun probe = cardProbeRun(ball);
    probe.head[0].y = 0.0f;
    for (const CardRun& run : {cardGrabRun(), probe}) {
        const std::vector<SymCopy> copies = symmetryCopies(kX);
        const std::vector<glm::vec4> numbers = cardNumbers(run, copies, nullptr, 0);
        float worst = 0.0f;
        size_t moved = 0;
        for (uint32_t v = 0; v < ball.vertexCount(); v += 3) {
            const auto go = [&](const glm::vec3& at, glm::mat3* way) {
                glm::vec3 x = at;
                CardPoint p;
                p.start = at;
                if (run.kind->own) cardProbeOwn(at, p.own);
                cardMove(run, numbers, nullptr, v, p, x, way);
                return x;
            };
            glm::mat3 way(1.0f);
            moved += go(ball.positions[v], &way) != ball.positions[v];
            for (int c = 0; c < 3; ++c) {
                glm::vec3 e(0.0f);
                e[c] = 1e-3f;
                worst = std::max(worst, glm::distance((go(ball.positions[v] + e, nullptr) - go(ball.positions[v] - e, nullptr)) / 2e-3f, way[c]) / std::max(1.0f, glm::length(way[c])));
            }
        }
        std::printf("  %-12s %zu points moved, derivative off by at most %.1e\n", run.kind->name, moved, worst);
        CHECK(moved > 200 && worst < 3e-2f);
    }
}

TEST(card_steps_a_kind_that_says_too_small_a_reach_is_found) {
    const Mesh ball = makeIcosphere(5);
    for (const Symmetry& sym : {kNone, kX}) {
        const std::vector<SymCopy> copies = symmetryCopies(sym);
        for (const CardRun& run : {cardGrabRun(), cardProbeRun(ball)}) {
            const CardCheck c = cardCheck(run, copies, ball);
            std::printf("  %-12s %zu copies: %zu moved, %zu outside the reach, farthest %.3f of %.3f\n", run.kind->name, copies.size(), c.moved, c.beyond, c.farthest, c.said);
            CHECK(c.holds() && c.moved > 200);
        }
        const CardCheck bad = cardCheck(cardProbeRun(ball, true), copies, ball);
        std::printf("  too small a reach: %zu of %zu outside it\n", bad.beyond, bad.moved);
        CHECK(!bad.holds() && bad.beyond > 20);
    }
}

TEST(card_steps_laid_is_what_the_numbers_say) {
    const Mesh ball = makeIcosphere(5);
    for (const Symmetry& sym : {kNone, kX})
        for (int weights = 0; weights < 3; ++weights) // none | the same for each copy | apart
            for (const CardRun& run : {cardGrabRun(), cardProbeRun(ball)}) {
                Document d = makeDoc(ball);
                const std::vector<SymCopy> copies = d.sculptor.cardCopies(d.mesh, d.bvh, sym, glm::vec3(0.4f, 0.0f, 0.9f), run.radius);
                GrabField field;
                if (weights)
                    CHECK(cardShares(ball, copies.size(), weights == 2, run.radius, [&](size_t c, uint32_t v) { return c ? 1.0f - half(ball, v) : half(ball, v); }, field));
                const GrabField* shares = weights ? &field : nullptr;
                CHECK(d.sculptor.beginStroke(d.mesh, "Card"));
                CHECK(d.sculptor.layCard(d.mesh, d.bvh, run, copies, shares));
                d.undo.push(d.sculptor.endStroke());
                const std::vector<glm::vec4> numbers = cardNumbers(run, copies, shares, 0);
                size_t off = 0, moved = 0, leaked = 0;
                for (uint32_t v = 0; v < ball.vertexCount(); ++v) {
                    glm::vec3 x = ball.positions[v];
                    cardMove(run, numbers, shares, v, cardPoint(run, ball, v), x, nullptr);
                    off += x != d.mesh.positions[v], moved += x != ball.positions[v];
                    leaked += weights == 1 && half(ball, v) == 0.0f && d.mesh.positions[v] != ball.positions[v];
                }
                std::printf("  %-12s %zu copies, weights %d: %zu moved, %zu not where the numbers say, %zu held ones moved\n", run.kind->name, copies.size(), weights, moved, off, leaked);
                CHECK(moved > 150 && off == 0 && leaked == 0);
                d.undo.undo(d.mesh, d.bvh);
                CHECK(d.mesh.positions == ball.positions);
            }
}

TEST(card_steps_of_two_drags_stand_one_behind_the_other) {
    std::vector<CardDrag> drags;
    for (const Symmetry& sym : {kX, kNone}) drags.push_back({cardGrabRun(), symmetryCopies(sym), 0});
    drags[1].run.steps.resize(2 * drags[1].run.kind->step.size());
    const std::vector<glm::vec4> first = cardNumbers(drags[0].run, drags[0].copies, nullptr, 0), second = cardNumbers(drags[1].run, drags[1].copies, nullptr, 0);
    const std::vector<glm::vec4> alone = cardNumbers(std::span<const CardDrag>(drags).first(1));
    CHECK(alone == first && first[1].w == 0.0f); // (one drag: the numbers it always had)
    std::vector<glm::vec4> both = cardNumbers(drags);
    CHECK(both.size() == first.size() + second.size());
    CHECK(both[1].w == float(first.size()) && both[first.size() + 1].w == 0.0f);
    both[1].w = 0.0f;
    CHECK(std::equal(first.begin(), first.end(), both.begin()) && std::equal(second.begin(), second.end(), both.begin() + std::ptrdiff_t(first.size())));
}

TEST(card_steps_hidden_and_masked_points_stay) {
    Document d = makeDoc(makeIcosphere(5));
    const Mesh ball = d.mesh;
    d.mesh.mask.assign(ball.vertexCount(), 0.0f);
    for (uint32_t v = 0; v < ball.vertexCount(); ++v) d.mesh.mask[v] = ball.positions[v].y > 0.2f ? 1.0f : 0.0f;
    const CardRun run = cardGrabRun();
    const std::vector<SymCopy> copies = symmetryCopies(kNone);
    CHECK(d.sculptor.beginStroke(d.mesh, "Card"));
    CHECK(d.sculptor.layCard(d.mesh, d.bvh, run, copies));
    size_t leaked = 0, moved = 0;
    for (uint32_t v = 0; v < ball.vertexCount(); ++v) (d.mesh.mask[v] > 0.0f ? leaked : moved) += d.mesh.positions[v] != ball.positions[v];
    CHECK(leaked == 0 && moved > 100);
}

TEST(card_steps_that_carry_the_symmetry_are_laid_once) {
    const Mesh ball = makeIcosphere(5);
    const std::vector<SymCopy> both = symmetryCopies(kX), one = symmetryCopies(kNone);
    const CardRun run = cardGrabRun(), sides = cardOwnSides(run, both);
    CHECK(both.size() == 2 && one.size() == 1 && sides.count() == 2 * run.count());
    const auto lay = [&](const CardRun& r, const std::vector<SymCopy>& copies) {
        Document d = makeDoc(ball);
        CHECK(d.sculptor.beginStroke(d.mesh, "Card"));
        CHECK(d.sculptor.layCard(d.mesh, d.bvh, r, copies));
        d.sculptor.endStroke();
        return d.mesh.positions;
    };
    const auto far = [&](const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
        float most = 0.0f;
        for (size_t i = 0; i < a.size(); ++i) most = std::max(most, glm::distance(a[i], b[i]));
        return most;
    };
    const std::vector<glm::vec3> wanted = lay(run, both), got = lay(sides, one), twice = lay(sides, both);
    std::printf("  under X: moved %.3f, off by %.1e; with the symmetry's copies on top it would be %.3f off\n", far(wanted, ball.positions), far(wanted, got), far(wanted, twice));
    CHECK(far(wanted, ball.positions) > 0.1f && got == wanted);
    CHECK(far(wanted, twice) > 0.05f); // (the check sees a drag laid twice)
}

TEST(card_steps_laid_in_pieces_are_the_drag) {
    // A long drag's first steps go onto the mesh while the pen goes on (App::liveStepsLay): together what the list does in one go, to the bit, one undo step.
    const Mesh ball = makeIcosphere(5);
    for (const Symmetry& sym : {kNone, kX})
        for (int weights = 0; weights < 3; ++weights)
            for (const bool layer : {false, true}) {
                const std::vector<SymCopy> copies = symmetryCopies(sym);
                CardRun run = cardGrabRun();
                GrabField field;
                if (weights) CHECK(cardShares(ball, copies.size(), weights == 2, run.radius, [&](size_t c, uint32_t v) { return c ? 1.0f - half(ball, v) : half(ball, v); }, field));
                const GrabField* shares = weights ? &field : nullptr;
                CHECK(cardPieces(run, copies, ball, shares));
                Document one = makeDoc(ball), two = makeDoc(ball);
                for (Document* d : {&one, &two})
                    if (layer) {
                        for (const float w : {0.7f, 0.3f}) d->mesh.layers.push_back({"Layer", std::vector<glm::vec3>(ball.vertexCount(), glm::vec3(0.01f, 0.003f, 0.0f)), w});
                        d->mesh.base = ball.positions;
                        std::vector<uint32_t> all(ball.vertexCount());
                        for (uint32_t v = 0; v < all.size(); ++v) all[v] = v;
                        d->mesh.evaluate(all), d->mesh.recomputeAllNormals(), d->bvh.refitAll(d->mesh);
                    }
                const Mesh before = two.mesh;
                const int on = layer ? 1 : -1;
                CHECK(one.sculptor.beginStroke(one.mesh, "Card", on) && one.sculptor.layCard(one.mesh, one.bvh, run, copies, shares));
                CHECK(two.sculptor.beginStroke(two.mesh, "Card", on));
                CardRun first = run;
                const size_t n = run.whole / 2;
                first.steps.resize(n * run.kind->step.size()), first.whole = n;
                run.drop(n);
                CHECK(n > 2 && two.sculptor.layCard(two.mesh, two.bvh, first, copies, shares) && two.sculptor.layCard(two.mesh, two.bvh, run, copies, shares));
                CHECK(one.mesh.positions == two.mesh.positions && one.mesh.positions != before.positions);
                if (layer) CHECK(one.mesh.layers[1].delta == two.mesh.layers[1].delta && one.mesh.base == two.mesh.base && one.mesh.layers[1].delta != before.layers[1].delta);
                two.undo.push(two.sculptor.endStroke());
                two.undo.undo(two.mesh, two.bvh);
                CHECK(two.mesh.positions == before.positions);
                if (layer) CHECK(two.mesh.layers[1].delta == before.layers[1].delta);
            }
}

TEST(card_steps_a_kind_that_cant_be_laid_in_pieces_says_so) {
    const Mesh ball = makeIcosphere(5);
    CHECK(!cardPieces(cardProbeRun(ball), symmetryCopies(kNone), ball) && !cardProbe().pieces); // (it pulls by "so far from the press")
    CHECK(cardPieces(cardGrabRun(), symmetryCopies(kX), ball) && elasticGrabCard().pieces);
}
