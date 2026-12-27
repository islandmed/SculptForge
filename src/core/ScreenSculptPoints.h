// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The points a small brush's press left out, for the strokes to come on the same picture (ScreenSculpt::Points): the thread that lays takes them once, before the first
// stroke, and sends them through each it lays; a press takes them whole. Whoever takes them and has no use for them puts them back.
#pragma once

#include "core/ScreenSculpt.h"

#include <mutex>
#include <span>
#include <utility>

namespace sf {

class PicturePoints { // one for all strokes on a picture
public:
    enum class Did { Nothing, Took, Moved };
    // The laying thread, before `stroke` moves the mesh. `final`: the stroke as it is laid (itself, or done again).
    Did laying(const ScreenSculpt& stroke, const ScreenSculpt& final, const Mesh& mesh, const ScreenSculpt::Press& press) {
        if (!stroke.thinned()) return Did::Nothing;
        bool make = false;
        ScreenSculpt::Points points;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            make = !std::exchange(made_, true);
            points = std::exchange(ready_, {});
        }
        if (make) points = stroke.pointsNow(mesh, press);
        const bool moved = final.through(points, stroke.strokesOn()); // (not where a press has sent them past this stroke already)
        putBack(points);
        return !moved ? Did::Nothing : make ? Did::Took : Did::Moved;
    }
    // The pen's thread, after next.beginOn(): `waiting`, the picture's strokes not known to be laid, oldest first. False: it does without.
    bool press(ScreenSculpt& next, const ScreenSculpt::Dab& brush, std::span<const ScreenSculpt* const> waiting) {
        ScreenSculpt::Points points;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            points = std::exchange(ready_, {});
        }
        if (!points) return false;
        for (const ScreenSculpt* s : waiting)
            if (s->strokesOn() > points.strokes()) s->through(points, s->strokesOn());
        const bool taken = next.goOnWith(points, brush);
        putBack(points);
        return taken;
    }
    int strokes() { // how many strokes the points have been through; -1: none here
        const std::lock_guard<std::mutex> lock(mutex_);
        return ready_ ? ready_.strokes() : -1;
    }

private:
    void putBack(ScreenSculpt::Points& points) {
        if (!points) return; // (never nothing over something)
        const std::lock_guard<std::mutex> lock(mutex_);
        ready_ = std::move(points);
    }
    std::mutex mutex_; // of all below; held only to give or take
    ScreenSculpt::Points ready_;
    bool made_ = false;
};

} // namespace sf
