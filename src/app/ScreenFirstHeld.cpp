// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// --measure-stroke with SF_MEASURE_HELD=1: the stroke went on the picture, what a mask or hidden faces hold kept its place to the bit, and Undo and
// Redo give back the mesh from before and after it.
#include "app/App.h"

#include <cstdio>
#include <cstdlib>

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
    const bool ok = onPicture && ahead && moved > 0 && heldMoved == 0 && (held > 0) == wantsHeld && after != before && undone && redone;
    std::printf("held: %s%s, %zu points moved, %zu held of which %zu moved, layers %zu, Undo %s, Redo %s, %s: %s\n", onPicture ? "on the picture" : "NOT on the picture: ", onPicture ? "" : pictureWhy_.c_str(), moved, held,
                heldMoved, mesh.layers.size(), undone ? "exact" : "WRONG", redone ? "exact" : "WRONG", ahead ? "laid ahead" : "NOT laid ahead", ok ? "ok" : "FAILED");
    std::fflush(stdout);
    return ok;
}

} // namespace sf
