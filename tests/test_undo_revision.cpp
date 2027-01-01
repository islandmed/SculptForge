// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// UndoStack::revision() is the key of whatever is worked out from the mesh (the size line, Find Problems, autosave...): no two
// histories of one run may share a number, or a project opened again passes for the model before it.
#include "TestHarness.h"

#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Timeline.h"

#include <filesystem>
#include <set>

using namespace sf;

namespace {

void pushStep(Document& d) {
    UndoRecord r;
    r.label = "Move";
    // (the points that moved, as a stroke keeps them: a step with a whole mesh isn't written to the history file)
    for (uint32_t i = 0; i < d.mesh.positions.size(); ++i) {
        r.positions.add(i, d.mesh.positions[i]);
        d.mesh.positions[i].x += 0.1f;
    }
    d.undo.push(std::move(r));
}

} // namespace

TEST(undo_revision_never_repeats_across_histories) {
    std::set<uint64_t> seen;
    Document d;
    for (int i = 0; i < 5; ++i) {
        d.setMesh(makeIcosphere(1), "Ball");
        CHECK(!d.dirty()); // (a fresh scene has nothing to save)
        CHECK(d.undo.revision() != 0);
        CHECK(d.undo.baseRevision() == d.undo.revision());
        CHECK(seen.insert(d.undo.revision()).second);
        pushStep(d);
        CHECK(d.dirty());
        CHECK(seen.insert(d.undo.revision()).second);
    }
    Document other;
    CHECK(!other.dirty());
    CHECK(seen.insert(other.undo.revision()).second);
}

TEST(undo_revision_new_after_reopening_the_same_project) {
    const std::string path = tempPath("sf_reopen_revision.sfproj");
    std::string err;
    Document d = makeDoc(makeIcosphere(2));
    d.addPart(makeIcosphere(1), "Second", false);
    CHECK(saveProject(path, d, err));
    CHECK(loadProject(path, d, err));
    CHECK(d.partCount() == 2 && !d.dirty());
    const uint64_t first = d.partUndo(0).revision(), second = d.partUndo(1).revision();
    CHECK(first != second);
    CHECK(loadProject(path, d, err));
    CHECK(!d.dirty());
    CHECK(d.partUndo(0).revision() != first && d.partUndo(1).revision() != second);
    d.selectPart(1);
    CHECK(!d.dirty()); // (each Part's saved mark goes with its history)
    pushStep(d);
    CHECK(d.dirty());
    d.selectPart(0);
    CHECK(d.dirty());
    std::filesystem::remove(path);
}

// The history file read after a project's open changes no point of it: the project is still saved.
TEST(undo_revision_history_file_leaves_the_project_saved) {
    const std::string path = tempPath("sf_reopen_history.sfproj");
    std::string err;
    Document d = makeDoc(makeIcosphere(2));
    auto t = Timeline::attach(d);
    pushStep(d);
    t->sync(d);
    CHECK(saveProject(path, d, err));
    CHECK(saveHistorySidecar(d, path, &err));
    CHECK(std::filesystem::exists(historySidecarPath(path)));
    Document e;
    CHECK(loadProject(path, e, err));
    CHECK(!e.dirty());
    CHECK(loadHistorySidecar(e, path, &err) == 1);
    CHECK(e.undo.canUndo());
    CHECK(!e.dirty());
    std::filesystem::remove(path);
    std::filesystem::remove(historySidecarPath(path));
}
