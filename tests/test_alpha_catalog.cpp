// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The alpha catalogue (core/AlphaCatalog.h): 150-250 code-drawn alphas in families, each found by name, the same on
// every run and thread split, in 0..1 and not flat; seamless ones and Roll strips repeat with no seam and stamps are
// 0 at their edges; full size keeps more than 256 levels; a deferred pick is never stroked as its tile; a brush's
// settings and the project's alpha come back; a carving stroke through one only ever carves.
#include "GeomInvariants.h"

#include "core/AlphaCatalog.h"
#include "core/BrushAlpha.h"
#include "core/BrushSettings.h"
#include "core/Commands.h"
#include "core/CreatureSkin.h"
#include "core/PathStroke.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <set>
#include <thread>

using namespace sf;
using namespace sf::geom;

namespace {

std::vector<float> render(const CatalogAlpha& a, int n, int chunk) {
    std::vector<float> v(size_t(n) * size_t(n));
    for (int y = 0; y < n; y += chunk) renderAlphaRows(a, n, y, std::min(y + chunk, n), v.data());
    stretchAlpha(a, v);
    return v;
}

std::string key(const std::string& s) {
    std::string out;
    for (unsigned char c : s)
        if (c != ' ' && c != '_' && c != '-') out += char(std::tolower(c));
    return out;
}

// The step across the wrap (last row to first; with `columns`, also last column to first) over the largest step
// between neighbouring rows or columns inside.
double seamRatio(const std::vector<float>& v, int n, bool columns) {
    auto at = [&](int x, int y) { return double(v[size_t(y) * size_t(n) + size_t(x)]); };
    double rowMax = 1e-9, colMax = 1e-9, rowWrap = 0.0, colWrap = 0.0;
    for (int k = 0; k < n; ++k) {
        double r = 0.0, c = 0.0;
        for (int i = 0; i < n; ++i) r += std::abs(at(i, (k + 1) % n) - at(i, k)), c += std::abs(at((k + 1) % n, i) - at(k, i));
        if (k + 1 < n) rowMax = std::max(rowMax, r), colMax = std::max(colMax, c);
        else rowWrap = r, colWrap = c;
    }
    return std::max(rowWrap / rowMax, columns ? colWrap / colMax : 0.0);
}

} // namespace

TEST(alpha_catalog_families_and_names) {
    const auto& all = alphaCatalog();
    CHECK(all.size() >= 150 && all.size() <= 250);
    std::set<std::string> names;
    for (const std::string& n : BrushAlpha::libraryNames()) {
        const bool fresh = names.insert(key(n)).second;
        if (!fresh) std::printf("  duplicate alpha name: %s\n", n.c_str());
        CHECK(fresh);
    }
    const auto& families = BrushAlpha::libraryFamilies();
    std::set<std::string> used;
    for (const CatalogAlpha& c : all) {
        CHECK(std::find(families.begin(), families.end(), c.family) != families.end());
        used.insert(c.family);
        CHECK(c.help && *c.help);
        for (int i = 0; i < kAlphaParams; ++i) { // every number sits in its kind's slider range
            const AlphaParamInfo& p = c.kind->params[i];
            if (!p.label) continue;
            const bool in = c.p[i] >= p.min - 1e-4f && c.p[i] <= p.max + 1e-4f;
            if (!in) std::printf("  %s: %s = %.3f outside %.3f..%.3f\n", c.name, p.label, c.p[i], p.min, p.max);
            CHECK(in);
        }
    }
    CHECK(used.size() == alphaFamilies().size());
    for (const std::string& n : BrushAlpha::libraryNames()) {
        CHECK(std::find(families.begin(), families.end(), BrushAlpha::familyOf(n)) != families.end());
        CHECK(!BrushAlpha::builtinHelp(n).empty());
    }
    CHECK(BrushAlpha::familyOf("dragon_scales") == "Scales" && BrushAlpha::builtinName("DRAGON SCALES") == "Dragon Scales");
    CHECK(BrushAlpha::familyOf("no such alpha").empty() && !BrushAlpha::isLarge("Pores") && BrushAlpha::isLarge("Zip Teeth"));
}

TEST(alpha_catalog_deterministic_bounded_and_tiling) {
    const int n = 96;
    for (const CatalogAlpha& c : alphaCatalog()) {
        const std::vector<float> a = render(c, n, n), b = render(c, n, 7);
        CHECK(a == b);
        const auto [mn, mx] = std::minmax_element(a.begin(), a.end());
        const bool sound = *mn >= 0.0f && *mx <= 1.0f && *mx - *mn > 0.2f;
        if (!sound) std::printf("  %s: range %.3f .. %.3f\n", c.name, *mn, *mx);
        CHECK(sound);
        float rim = 0.0f, sides = 0.0f;
        for (int k = 0; k < n; ++k) {
            sides = std::max({sides, a[size_t(k) * n], a[size_t(k) * n + n - 1]});
            rim = std::max({rim, a[size_t(k)], a[size_t(n - 1) * n + size_t(k)]});
        }
        rim = std::max(rim, sides);
        if (c.tiling == AlphaTiling::Stamp) {
            if (rim > 0.05f) std::printf("  %s: a stamp with %.3f at its edge\n", c.name, rim);
            CHECK(rim <= 0.05f);
        } else {
            const double r = seamRatio(a, n, c.tiling == AlphaTiling::Seamless);
            if (r > 1.15) std::printf("  %s: seam %.2f x the largest inside step\n", c.name, r);
            CHECK(r <= 1.15);
            if (c.tiling == AlphaTiling::Strip) {
                if (sides > 0.05f) std::printf("  %s: a strip with %.3f at its sides\n", c.name, sides);
                CHECK(sides <= 0.05f);
            }
        }
    }
}

TEST(alpha_catalog_full_size_and_deferred_pick) {
    BrushAlpha full;
    CHECK(BrushAlpha::builtin("half sphere", full));
    CHECK(full.name == "Half Sphere" && full.width == kCatalogSize && full.height == kCatalogSize && !full.pending);
    std::set<long> levels;
    for (float v : full.values) levels.insert(std::lround(v * 65535.0f));
    CHECK(levels.size() > 4000); // no 8-bit step anywhere
    BrushAlpha tile;
    CHECK(BrushAlpha::builtinPreview("Half Sphere", tile) && tile.width == kCatalogPreview);
    CHECK(!BrushAlpha::finishCreature(tile, true)); // a tile asked for as one stays one

    BrushAlpha::setDeferCreature(true);
    BrushAlpha picked;
    CHECK(BrushAlpha::builtin("Weld Bead", picked));
    CHECK(picked.pending ? picked.width == kCatalogPreview : picked.width == kCatalogSize);
    picked.tileX = 2;
    BrushAlpha::finishCreature(picked, true);
    CHECK(picked.width == kCatalogSize && picked.tileX == 2 && !picked.pending);
    BrushAlpha direct;
    CHECK(BrushAlpha::builtinAt(picked.name, kCatalogSize, direct) && direct.values == picked.values);
    picked.tileX = 1; // a stroke's snapshot shares the kept one
    const auto kept = BrushAlpha::shared(picked);
    CHECK(kept && kept->values == picked.values);
    BrushAlpha::setDeferCreature(false);

    // Only a few full ones are kept: picking many never holds them all, and a dropped one is made again the same.
    BrushAlpha first, again;
    CHECK(BrushAlpha::builtin("Firm Round", first));
    const auto& all = alphaCatalog();
    for (int i = 0; i < 24; ++i) {
        BrushAlpha other;
        CHECK(BrushAlpha::builtin(all[size_t(i) + 1].name, other));
    }
    CHECK(!BrushAlpha::shared(first));
    CHECK(BrushAlpha::builtin("Firm Round", again) && again.values == first.values);
}

TEST(alpha_catalog_comes_back_with_the_brush) {
    Document d = docFrom(denseSphereFixture());
    CommandRegistry reg;
    CHECK(reg.execute(d, "brush_set_alpha", {{"name", "dragon scales"}}).ok);
    CHECK(d.brushAlpha.name == "Dragon Scales" && d.brushAlpha.width == kCatalogSize);
    CHECK(!reg.execute(d, "brush_set_alpha", {{"name", "dragon scalez"}}).ok);
    BrushAlpha back; // what brush settings keep is the name
    CHECK(BrushAlpha::builtin(d.brushAlpha.name, back) && back.values == d.brushAlpha.values);
}

// A carving stroke through a catalogue alpha only ever carves: nothing rises, nothing flips, nothing is NaN.
TEST(alpha_catalog_carving_invariants) {
    for (const char* name : {"Pores Medium", "Dragon Scales", "Zip Teeth", "Hex Bolt Head"}) {
        Document d = docFrom(denseSphereFixture());
        const std::vector<glm::vec3> before = d.mesh.positions, normals = d.mesh.normals;
        CHECK(BrushAlpha::builtin(name, d.brushAlpha));
        PathStroke s;
        s.points = {glm::vec3(-0.25f, 0.0f, 1.2f), glm::vec3(0.25f, 0.0f, 1.2f)};
        s.radius = 0.2f;
        s.strength = 0.4f;
        s.invert = true;
        std::string err;
        CHECK(strokePath(d, nullptr, BrushType::Standard, s, err) > 0);
        const float edge = meanEdge(d.mesh);
        const float rise = maxRise(before, d.mesh, normals), sink = maxSink(before, d.mesh, normals);
        std::printf("  %s: rise %.5f, sink %.4f\n", name, rise, sink);
        CHECK(nonFinite(d.mesh) == 0);
        CHECK(rise <= edge * 0.02f);
        CHECK(sink > 0.0f);
        CHECK(flippedFaces(before, d.mesh) == 0);
    }
}

// A make that runs out of memory must not leave the alpha "being made" for ever.
TEST(alpha_catalog_a_failed_make_frees_the_slot) {
    const std::string name = alphaCatalog().back().name; // (no other test makes it)
    BrushAlpha::takeMakeFailure();
    BrushAlpha::failNextMakeForTest(300);
    BrushAlpha first, second;
    std::thread a([&] { CHECK(BrushAlpha::builtin(name, first)); });
    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // (a is making it)
    std::thread b([&] { CHECK(BrushAlpha::builtin(name, second)); }); // waits, then makes it itself
    a.join();
    b.join();
    BrushAlpha::failNextMakeForTest(-1);
    CHECK(first.pending && first.width == kCatalogPreview); // the tile
    CHECK(!second.pending && second.width == kCatalogSize);
    CHECK(BrushAlpha::takeMakeFailure());
    CHECK(!BrushAlpha::takeMakeFailure()); // said once
    CHECK(BrushAlpha::finishCreature(first, true) && first.width == kCatalogSize);
}

TEST(alpha_catalog_info_table_matches_the_builtins) {
    const auto& table = BrushAlpha::library();
    const auto& made = BrushAlpha::builtins();
    CHECK(table.size() == made.size() + alphaCatalog().size());
    for (size_t i = 0; i < made.size(); ++i) CHECK(table[i].name == made[i].name);
}
