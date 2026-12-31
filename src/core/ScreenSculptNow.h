// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The mesh for a pen that is down while strokes before its own still go onto it: where each point is with the strokes laid so far, whole, at any moment, and how many
// those are. The pen never waits; the thread that lays waits until nobody looks, a fraction of a millisecond.
#pragma once

#include "core/Mesh.h"
#include "core/ScreenSculptSparse.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

namespace sf {

class MeshNow { // one for all strokes on a picture
    struct Moving { // the points of the stroke going onto the mesh, by their numbers, and where they were before it
        std::vector<uint32_t> points;
        std::vector<glm::vec3> before;
    };

public:
    // `mesh` as it is with none of the picture's strokes on it; borrowed: its triangles and lists stay as they are while this one is asked.
    // `weight`: of a point by its number, a mask's and hidden faces' (ScreenSculpt::Press::weight); nothing that looks at places. Empty: 1.
    MeshNow(const Mesh& mesh, bool frontOnly, std::function<float(uint32_t)> weight = {}) : mesh_(&mesh), frontOnly_(frontOnly), weight_(std::move(weight)) {}

    // The mesh's coarse surfaces, for an edge's sake (ScreenSculptNow.cpp); null: not found yet, or none asked for. Before the first stroke asks.
    std::shared_ptr<const SparsePoints> sparse;

    // The thread that lays, before it moves these ... and after: `strokes` of the picture's are on the mesh now.
    void moves(std::span<const uint32_t> points) {
        auto of = std::make_shared<Moving>();
        of->points.assign(points.begin(), points.end()), of->before.resize(points.size());
        if (!std::is_sorted(of->points.begin(), of->points.end())) std::sort(of->points.begin(), of->points.end()); // (place() searches them)
        for (size_t i = 0; i < points.size(); ++i) of->before[i] = mesh_->positions[of->points[i]];
        std::unique_lock<std::mutex> lock(mutex_);
        moving_ = std::move(of);
        nobody_.wait(lock, [&] { return looking_ == 0; });
    }
    void moved(int strokes) {
        const std::lock_guard<std::mutex> lock(mutex_);
        strokes_ = strokes, moving_.reset();
    }
    // Something else changes the mesh (a stroke taken back): nothing is to be asked here any more.
    void end() {
        std::unique_lock<std::mutex> lock(mutex_);
        over_ = true;
        nobody_.wait(lock, [&] { return looking_ == 0; });
    }

    class Look { // the pen's thread, for one question
    public:
        explicit Look(MeshNow& of) : of_(of) {
            const std::lock_guard<std::mutex> lock(of_.mutex_);
            on_ = !of_.over_, strokes_ = of_.strokes_, moving_ = of_.moving_;
            of_.looking_ += on_;
        }
        ~Look() {
            if (!on_) return;
            const std::lock_guard<std::mutex> lock(of_.mutex_);
            if (--of_.looking_ == 0) of_.nobody_.notify_all();
        }
        Look(const Look&) = delete;
        Look& operator=(const Look&) = delete;
        explicit operator bool() const { return on_; }
        int strokes() const { return strokes_; } // on the mesh, as place() has it
        glm::vec3 place(uint32_t v) const {
            if (moving_) {
                const auto at = std::lower_bound(moving_->points.begin(), moving_->points.end(), v);
                if (at != moving_->points.end() && *at == v) return moving_->before[size_t(at - moving_->points.begin())];
            }
            return of_.mesh_->positions[v];
        }

    private:
        MeshNow& of_;
        bool on_ = false;
        int strokes_ = 0;
        std::shared_ptr<const Moving> moving_;
    };
    const Mesh& mesh() const { return *mesh_; } // its triangles and lists; the places are Look's
    bool frontOnly() const { return frontOnly_; }
    float weight(uint32_t v) const { return weight_ ? weight_(v) : 1.0f; }

private:
    const Mesh* mesh_;
    bool frontOnly_;
    std::function<float(uint32_t)> weight_;
    std::mutex mutex_; // of all below
    std::condition_variable nobody_;
    int strokes_ = 0, looking_ = 0;
    bool over_ = false;
    std::shared_ptr<const Moving> moving_;
};

} // namespace sf
