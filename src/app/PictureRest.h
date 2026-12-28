// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// How long the picture of the last strokes stays up once they are on the mesh (App::screenFirstShow). What it shows is right; the scene drawn anew is the
// slowest frame there is on a heavy model, so it waits for a frame with no other work of the stroke in it.
#pragma once

namespace sf {

struct PictureRest {
    // Whatever else happens ends it in the same frame: an undo or redo, any other change of the mesh, another Part, a view that turned.
    bool sameMesh = true, sameView = true;
    bool busy = false;   // the stroke's points, boxes and levels are still on their way to the graphics card (App::afterLiftBusy): as long as it takes
    bool owed = false;   // coarse levels of clusters it moved aren't made yet: the next sync does
    double syncMs = 0.0; // what the last frame gave to the card, in time
    int strokes = 1;     // drawn on this one picture, one after the other
    int frames = 0;      // it has stayed up since the stroke was on the mesh (its first frame is the one that finished the stroke)

    static constexpr int kStrokes = 3;       // (each goes on from the one before: from the fifth they lay beside where the mesh had them)
    static constexpr int kMost = 12;         // for work nobody announced, or that never comes (a Part with no coarse levels)
    static constexpr double kShort = 8.0;    // ms, a frame beside which the scene still fits into 33
    bool stays() const { return sameMesh && sameView && (busy || (strokes < kStrokes && frames < kMost && (frames == 0 || owed || syncMs > kShort))); }
};

} // namespace sf
