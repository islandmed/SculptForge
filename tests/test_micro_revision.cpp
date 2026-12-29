// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// MicroMesh::revision says which heights and mask a level holds: whoever keeps something made from them (a picture of the surface, a preview) compares
// that number alone, so two levels with the same number must hold the same values. It counted per level before, so two copies of a Part, each with one
// stroke of its own, had the same number and different heights; and a tile put back to its coarse grid, or a whole level swapped in by undo, had none.
#include "TestHarness.h"

#include "core/Benchmark.h"
#include "core/Commands.h"
#include "core/FocusDetail.h"
#include "core/Micro.h"

#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace sf;

namespace {

struct Values {
    std::vector<int16_t> heights;
    std::vector<uint8_t> mask;
    float step = 0.0f;
    bool operator==(const Values&) const = default;
};

Values valuesOf(const MicroMesh& mm) { return {mm.disp.toVector(), std::vector<uint8_t>(mm.mask.begin(), mm.mask.end()), mm.step}; }

// Every number met so far with what it stood for.
struct Seen {
    std::map<uint64_t, Values> all;
    int wrong = 0;
    void look(const Mesh& m) {
        if (!m.micro) return;
        const auto [it, fresh] = all.emplace(m.micro->revision, valuesOf(*m.micro));
        if (!fresh && !(it->second == valuesOf(*m.micro))) ++wrong;
    }
};

Document microDoc() {
    Document doc = makeDoc(makeBenchSphere(5000));
    std::string err;
    CHECK(microDivide(doc.mesh, 3, err));
    return doc;
}

UndoRecord stroke(Document& doc, float x, const char* name = "Standard", BrushType type = BrushType::Standard) {
    Symmetry none;
    none.x = false;
    DabParams p;
    p.center = glm::normalize(glm::vec3(x, 0.0f, 1.0f)), p.radius = 0.25f, p.strength = 0.8f, p.viewDir = -p.center;
    CHECK(doc.sculptor.beginStroke(doc.mesh, name));
    doc.sculptor.dab(doc.mesh, doc.bvh, type, p, none);
    return doc.sculptor.endStroke();
}

} // namespace

TEST(micro_revision_two_copies_with_a_stroke_each_differ) {
    Document a = microDoc();
    Document b = makeDoc(a.mesh);
    CHECK(a.mesh.micro && b.mesh.micro);
    CHECK(a.mesh.micro->revision == b.mesh.micro->revision); // (the same heights)
    (void)stroke(a, 0.0f);
    (void)stroke(b, 0.6f);
    CHECK(a.mesh.micro != b.mesh.micro);
    CHECK(!(valuesOf(*a.mesh.micro) == valuesOf(*b.mesh.micro)));
    CHECK(a.mesh.micro->revision != b.mesh.micro->revision);
    // Two levels made separately, neither changed since.
    CHECK(microDoc().mesh.micro->revision != microDoc().mesh.micro->revision);
}

TEST(micro_revision_names_the_heights_through_every_edit) {
    Seen seen;
    Document doc = microDoc();
    seen.look(doc.mesh);
    const auto changes = [&](const char* what, auto&& f) {
        const Values before = valuesOf(*doc.mesh.micro);
        const uint64_t was = doc.mesh.micro->revision;
        f();
        const bool other = !(valuesOf(*doc.mesh.micro) == before), counted = doc.mesh.micro->revision != was;
        if (!other || !counted) std::printf("  %s: heights changed %d, number changed %d\n", what, int(other), int(counted));
        CHECK(other);
        CHECK(counted);
        seen.look(doc.mesh);
    };
    changes("a stroke", [&] { doc.undo.push(stroke(doc, 0.0f)); });
    changes("a second stroke", [&] { doc.undo.push(stroke(doc, 0.1f, "Smooth", BrushType::Smooth)); });
    changes("undo", [&] { CHECK(doc.undo.undo(doc.mesh, doc.bvh)); });
    changes("undo again", [&] { CHECK(doc.undo.undo(doc.mesh, doc.bvh)); });
    changes("redo", [&] { CHECK(doc.undo.redo(doc.mesh, doc.bvh)); });
    changes("another stroke instead", [&] { doc.undo.push(stroke(doc, -0.3f)); });
    CommandRegistry reg;
    changes("noise", [&] { CHECK(reg.execute(doc, "micro_noise", {{"amplitude", 0.002}}).ok); });
    changes("noise undone", [&] { CHECK(reg.execute(doc, "undo").ok); });
    changes("a wider range", [&] { doc.mesh.micro->widen(doc.mesh.micro->rangeWorld() * 3.0f); });
    changes("a patch written", [&] { microPatch(doc.mesh, 5).heights[1] += 9; });
    // The whole level taken away and back, then sculpted: no number from before it.
    const uint64_t before = doc.mesh.micro->revision;
    CHECK(reg.execute(doc, "micro_delete").ok);
    CHECK(!doc.mesh.micro);
    CHECK(reg.execute(doc, "undo").ok);
    CHECK(doc.mesh.micro && doc.mesh.micro->revision != before);
    seen.look(doc.mesh);
    changes("a stroke on the level that came back", [&] { doc.undo.push(stroke(doc, 0.5f)); });
    CHECK(seen.wrong == 0);
}

TEST(micro_revision_changes_when_streamed_tiles_go_coarse_again) {
    const auto dir = std::filesystem::temp_directory_path() / "sf-micro-revision-test";
    std::filesystem::create_directories(dir);
    const std::string path = (dir / "coarse.sfdetail").string();
    std::string err;
    CHECK(focusWriteSyntheticHead(path, 2000, 5, err));
    Mesh m;
    auto fd = FocusDetail::open(path, m, err);
    CHECK(fd != nullptr);
    if (!fd) return;
    FocusBrush brush;
    brush.present = true;
    brush.position = glm::vec3(-0.3f, 0.1f, 0.9f);
    brush.radius = 0.05f;
    fd->update(m, FocusView{}, brush, 1000.0);
    fd->budgetBytes = size_t(m.micro->samples) * 2; // (one tile's room)
    brush.present = false;                          // nothing wants a tile: from now on they only go
    int went = 0;
    for (int i = 0; i < 40; ++i) {
        const size_t demoted = fd->stats().demoted, promoted = fd->stats().promoted;
        const uint64_t was = m.micro->revision;
        fd->update(m, FocusView{}, brush, 1000.0);
        if (fd->stats().demoted == demoted || fd->stats().promoted != promoted) continue;
        ++went;
        CHECK(m.micro->revision != was);
    }
    CHECK(went > 0);
    // At rest the number rests too (a picture made of these heights stays good).
    const uint64_t rest = m.micro->revision;
    for (int i = 0; i < 4; ++i) fd->update(m, FocusView{}, brush, 1000.0);
    CHECK(m.micro->revision == rest);
}
