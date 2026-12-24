// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Moving along the scene's history as a whole. Every Part has its own undo stack; steps carry a number (UndoRecord::seq)
// that orders them across Parts, and the steps of one batch (an AI agent's `batch`, a checkpoint restore) share an id,
// so the undo and redo commands take them as ONE step. Checkpoints and a failed batch's rollback are walks along that
// numbering: nothing is copied, they reuse the steps the history already keeps.
#pragma once

#include "core/Document.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace sf {

// One undo / redo step on the active Part (with its Part add / remove and Figure Pose group); false when there is none.
// Does not follow a batch: the undo and redo commands do (undoStepOrBatch).
bool undoOnce(Document& doc);
bool redoOnce(Document& doc);
// undoOnce / redoOnce, then the rest of the step's batch (on whichever Parts it touched). The active Part stays active.
bool undoStepOrBatch(Document& doc);
bool redoStepOrBatch(Document& doc);

// What the Parts list looked like at a mark, for the changes in it that are not undo steps: Parts added by a command that
// records none (extract, forgesphere_new...), the shading, the folders and the order. (What is shown and the glass have steps of their
// own; they are kept too, for commands that set them without one.) A failed batch and a checkpoint restore put it back after the walk
// along the history.
struct PartListState {
    struct Entry {
        uint32_t id;
        bool visible;
        int8_t shownBeforeSolo;
        Shading shading;
        uint32_t folder;
        PartGlass glass;
    };
    std::vector<Entry> parts;
    std::vector<PartFolder> folders;

    explicit PartListState(const Document& doc) : folders(doc.partFolders) {
        for (const Part& p : doc.parts) parts.push_back({p.id, p.visible, p.shownBeforeSolo, p.shading, p.folder, p.glass});
    }
    bool had(uint32_t id) const {
        return std::any_of(parts.begin(), parts.end(), [&](const Entry& e) { return e.id == id; });
    }
    // Takes away the Parts that were not there. Their own steps are undone by then.
    bool removeAdded(Document& doc) const {
        bool any = false;
        for (int i = doc.partCount() - 1; i >= 0; --i)
            if (doc.partCount() > 1 && !had(doc.parts[size_t(i)].id)) any = doc.removePart(i) || any;
        return any;
    }
    // True when something was not as it was here. After the walk that is what no undo step brings back.
    bool restore(Document& doc) const {
        bool changed = !std::equal(folders.begin(), folders.end(), doc.partFolders.begin(), doc.partFolders.end(),
                                   [](const PartFolder& a, const PartFolder& b) { return a.id == b.id && a.name == b.name && a.collapsed == b.collapsed; });
        doc.partFolders = folders;
        for (const Entry& e : parts)
            if (const int i = doc.partIndex(e.id); i >= 0) {
                Part& p = doc.parts[size_t(i)];
                changed |= p.visible != e.visible || p.shownBeforeSolo != e.shownBeforeSolo || p.shading != e.shading || p.folder != e.folder ||
                           p.glass != e.glass;
                p.visible = e.visible;
                p.shownBeforeSolo = e.shownBeforeSolo;
                p.shading = e.shading;
                p.folder = e.folder;
                p.glass = e.glass;
            }
        // The order too: a folder pulls its Parts together (Document::setPartFolder).
        const uint32_t activeId = doc.activePartInfo().id;
        int at = 0;
        for (const Entry& e : parts)
            if (const int i = doc.partIndex(e.id); i >= 0) {
                if (i > at) {
                    std::rotate(doc.parts.begin() + at, doc.parts.begin() + i, doc.parts.begin() + i + 1);
                    changed = true;
                }
                ++at;
            }
        doc.activePart = doc.partIndex(activeId);
        return changed;
    }
};

// How much of the scene a hash covers. Mesh: each Part's name, visibility, placement and its mesh (positions, triangles,
// mask, paint, face groups, hidden, UVs, creases, sculpt layers) and the splat count: what a batch's rollback checks, at
// the cost it always had. Everything adds paint layers, UV flags, quad pairs, selection sets (hashed once per list), the
// Part folders, the reference images and the splats' content and version: what a checkpoint checks (a whole-scene scan, ~10
// GB/s: about 100 ms for a 28M-triangle scene with its layers and sets).
enum class HashScope { Mesh, Everything };
// Same scene, same hash.
uint64_t sceneHash(const Document& doc, HashScope scope = HashScope::Mesh);

// The place the history is at now (includes sceneHash of `scope`; a restore compares with the same scope).
HistoryMark markHistory(const Document& doc, HashScope scope = HashScope::Mesh);

struct HistoryWalk {
    int undone = 0, redone = 0; // steps taken
    bool exact = false;         // the history is now exactly at the mark
    std::string problem;        // why not (cleared history, a Part gone, steps the byte budget dropped...)
};
// Undoes / redoes steps, newest first / oldest first across all Parts, until the history is at `mark`. With
// `groupId` every step it moves gets that batch id, so one undo (or redo) undoes (or redoes) the whole walk.
HistoryWalk walkToMark(Document& doc, const HistoryMark& mark, uint64_t groupId = 0);

// Why `mark` can't be reached, found WITHOUT touching the scene (empty = nothing against it): the history was cleared, or a
// step the mark points at is gone (replaced by a newer edit, or dropped by the byte budget).
std::string markUnreachable(const Document& doc, const HistoryMark& mark);

// walkToMark as a transaction (a checkpoint restore): checks markUnreachable first, and when the walk still ends off the
// mark (or the scene's hash is not `mark.hash`) walks back to where it started, so a failed restore leaves the scene,
// the history and the active Part as they were. `untouched` says so (true too when nothing was tried); on failure the
// step counts are 0. `exact` = at the mark, hash and all.
struct HistoryRestore : HistoryWalk {
    bool untouched = false;
    bool list = false;       // the Parts list was put back too: shading, folders, order (no undo step brings that back)
    bool offHistory = false; // the steps are all there, but the scene differs from the checkpoint's (changed outside the history)
};
HistoryRestore restoreToMark(Document& doc, const HistoryMark& mark, uint64_t groupId);

// How far the history is from `mark`: steps to undo and to redo to get there (-1, -1: the history was cleared since).
struct HistoryDistance {
    int back = 0, ahead = 0;
    bool valid = true;
};
HistoryDistance distanceToMark(const Document& doc, const HistoryMark& mark);

} // namespace sf
