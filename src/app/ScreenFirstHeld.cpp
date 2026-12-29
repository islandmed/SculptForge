// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// --measure-stroke with SF_MEASURE_HELD=1: the stroke went on the picture, what a mask or hidden faces hold kept its place to the bit, and Undo and
// Redo give back the mesh from before and after it.
#include "app/App.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace sf {

bool App::verifyHeld(uint64_t before, const std::vector<glm::vec3>& from) {
    screenFirstFlush();
    const bool onPicture = pictureWhy_.empty() && (pictureRest_ || pictureSpare_);
    const Mesh& mesh = doc_.mesh;
    size_t held = 0, heldMoved = 0, moved = 0;
    if (from.size() == mesh.vertexCount())
        for (uint32_t v = 0; v < mesh.vertexCount(); ++v) {
            const bool same = mesh.positions[v] == from[v];
            if (PictureWeights::of(mesh, v) <= 0.0f) ++held, heldMoved += !same;
            else moved += !same;
        }
    const bool wantsHeld = mesh.hasMask() || mesh.hasHidden();
    const uint64_t after = meshStateHash(mesh);
    runCommand("undo");
    const bool undone = meshStateHash(doc_.mesh) == before;
    runCommand("redo");
    const bool redone = meshStateHash(doc_.mesh) == after;
    // (Laid beside the mesh while the pen was down: that has to hold it too, so a run without it says nothing about it.)
    const char* const set = std::getenv("SF_PICTURE_LAY_AHEAD");
    const bool ahead = pictureAheadUsed_.load() > 0 || (set && *set == '0');
    const std::shared_ptr<PictureStroke>& last = pictureRest_ ? pictureRest_ : pictureSpare_;
    const bool mirrored = last && last->copy, wantsMirror = onPicture && Sculptor::copies(symmetry_).size() == 2; // (both sides, each with what is held there)
    const bool ok = onPicture && mirrored == wantsMirror && ahead && moved > 0 && heldMoved == 0 && (held > 0) == wantsHeld && after != before && undone && redone;
    std::printf("held%s: %s%s, %zu points moved, %zu held of which %zu moved, layers %zu, Undo %s, Redo %s, %s: %s\n", mirrored ? ", both sides" : "", onPicture ? "on the picture" : "NOT on the picture: ", onPicture ? "" : pictureWhy_.c_str(), moved, held,
                heldMoved, mesh.layers.size(), undone ? "exact" : "WRONG", redone ? "exact" : "WRONG", ahead ? "laid ahead" : "NOT laid ahead", ok ? "ok" : "FAILED");
    std::fflush(stdout);
    return ok;
}

void App::changeMaskWhileStrokesWait(const char* how, glm::vec2 centre, float r) {
    // (No frame goes by in here: a stroke whose last dabs still wait after its lift gets them now, or the next press would wait for it and nothing be laid later.)
    const auto caughtUp = [&] { if (pictureLiftWaits_) drainStrokeDabs(0.0); };
    caughtUp();
    const auto stroke = [&](glm::vec2 from, glm::vec2 to) {
        onMouseDown(from.x, from.y, SDL_BUTTON_LEFT);
        for (int k = 1; k <= 8; ++k) {
            const glm::vec2 at = glm::mix(from, to, float(k) / 8.0f), by = (to - from) / 8.0f;
            onMouseMove(at.x, at.y, by.x, by.y, false);
        }
        onMouseUp();
        caughtUp();
    };
    stroke(centre - glm::vec2(r, 0.0f), centre + glm::vec2(r, 0.0f)); // (across the mask's edge)
    heldThen_.waiting = pictureStrokes_.size();
    if (std::strcmp(how, "paint") == 0) { // over what the strokes went over on the free side, with the key held
        SDL_SetModState(SDL_KMOD_LCTRL);
        stroke(centre, centre + glm::vec2(r, 0.0f));
        SDL_SetModState(SDL_KMOD_NONE);
    } else {
        runInteractive([this, how] { runCommand(how); });
    }
    heldThen_.now = doc_.mesh.mask != heldThen_.mask && !pictureStrokes_.empty();
}

// The strokes have the mask of their press: what it held kept its place, what it left free moved though it is masked now. Undo takes the mask's change first.
bool App::verifyHeldThen(uint64_t before, const std::vector<glm::vec3>& from) {
    const bool settled = settleStrokes();
    const Mesh& mesh = doc_.mesh;
    const HeldThen& was = heldThen_;
    const bool onPicture = was.waiting >= 2, ahead = pictureAheadUsed_.load() > 0, changed = mesh.mask != was.mask;
    size_t held = 0, heldMoved = 0, moved = 0, newlyHeld = 0;
    if (from.size() == mesh.vertexCount() && was.mask.size() == from.size())
        for (uint32_t v = 0; v < mesh.vertexCount(); ++v) {
            const bool same = mesh.positions[v] == from[v];
            if (was.mask[v] >= 1.0f) ++held, heldMoved += !same;
            else moved += !same, newlyHeld += !same && mesh.maskAt(v) > was.mask[v];
        }
    const bool wantsNew = doc_.mesh.hasMask(); // (cleared: nothing is held now)
    const uint64_t after = meshStateHash(mesh);
    const size_t steps = doc_.undo.undoCount() - std::min(was.steps, doc_.undo.undoCount());
    runCommand("undo");
    const bool maskBack = doc_.mesh.mask == was.mask && meshStateHash(doc_.mesh) != before;
    for (size_t k = 1; k < steps; ++k) runCommand("undo");
    const bool undone = meshStateHash(doc_.mesh) == before;
    for (size_t k = 0; k < steps; ++k) runCommand("redo");
    const bool redone = meshStateHash(doc_.mesh) == after;
    const bool ok = settled && onPicture && ahead && changed && !was.now && steps == was.waiting + 1 && held > 0 && heldMoved == 0 && moved > 0 && (newlyHeld > 0) == wantsNew && maskBack && undone && redone;
    std::printf("held, then the mask changed: %s%s, %zu strokes waited%s, %zu steps, %zu points moved, %zu of them masked more now, %zu held at the press of which %zu moved, mask %s, its Undo %s, all undone %s, all redone %s, %s: %s\n",
                onPicture ? "on the picture" : "NOT on the picture: ", onPicture ? "" : pictureWhy_.c_str(), was.waiting, was.now ? " and the mask changed BEFORE they were laid" : "", steps, moved, newlyHeld, held, heldMoved,
                changed ? "changed" : "NOT changed", maskBack ? "exact" : "WRONG", undone ? "exact" : "WRONG", redone ? "exact" : "WRONG", ahead ? "laid ahead" : "NOT laid ahead", ok ? "ok" : "FAILED");
    std::fflush(stdout);
    return ok;
}

} // namespace sf
