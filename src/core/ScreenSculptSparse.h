// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The points of a mesh's coarse surfaces, by how far they lie apart. Of a heavy mesh one point in some thirty goes along with a stroke on the picture: enough for its fine
// body, but of coarse eyes or teeth beside it hardly one comes. Where the pen looks round an edge for what surfaces are there (ScreenSculptNow.cpp) these say so.
#pragma once

#include "core/Mesh.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace sf {

class ThreadPool;

struct SparsePoints {
    static constexpr size_t kEach = size_t(1) << 16, kAll = 3 * kEach; // points: of one kind, of all
    struct Kind { // the points whose surface has its own that far apart
        int wide = 0;                // apart()
        size_t found = 0;            // in the whole mesh
        uint32_t from = 0, to = 0;   // those kept, in `who`: any first part of them is scattered over all of the kind
    };
    std::vector<uint32_t> who; // numbers only: where they are is asked when it matters
    std::vector<Kind> kinds;   // the finest first
    uint64_t stamp = 0;        // of the triangles (Mesh::triangleStamp). Strokes since have moved points, but hardly from one kind to another
    size_t points = 0;
    double ms = 0.0;           // it took, from asking to having it

    bool fits(const Mesh& mesh) const { return stamp != 0 && stamp == mesh.triangleStamp && !mesh.trianglesDirty() && points == mesh.vertexCount(); }
    // How far the points of its surface lie apart round a point, as a power of two: by the first of its edges, as the mesh has it. kNone: it has no edge.
    static constexpr int kNone = -1000;
    static int apart(const Mesh& mesh, uint32_t v);
    // `most` shared out among those who want `wants`: whoever wants little gets it all, the others the same.
    static std::vector<size_t> shared(const std::vector<size_t>& wants, size_t most);
};

// Finds them on a thread of its own. Nobody says beforehand that he changes a mesh, so it is read only while the thread that owns it does nothing: between open() and
// close(), a small part at a time.
class SparseSearch {
public:
    explicit SparseSearch(int threads);
    ~SparseSearch();
    SparseSearch(const SparseSearch&) = delete;
    SparseSearch& operator=(const SparseSearch&) = delete;

    // All of these from the thread that owns the mesh. begin(): for these triangles, from the start; whatever was searched or found before is dropped.
    void begin(const Mesh& mesh);
    void drop();
    // Searching for, or having, the mesh's as it is.
    bool of(const Mesh& mesh) const;
    // From here on the mesh stands still (not if its triangles are others by now: nothing is read then) ...
    void open(const Mesh& mesh);
    // ... until here: back when nothing is read any more, well under a tenth of a millisecond.
    void close();
    std::shared_ptr<const SparsePoints> made() const; // null: not yet
    double longestWait() const { return waited_; }    // ms, of one close()

private:
    struct Work;
    void run(int threads);
    mutable std::mutex mutex_; // of all below
    std::condition_variable wake_;
    const Mesh* mesh_ = nullptr;
    uint64_t stamp_ = 0;
    size_t points_ = 0;
    bool anew_ = false, over_ = false;
    std::shared_ptr<const SparsePoints> made_;
    double waited_ = 0.0;
    // Odd: the mesh rests. Whoever reads a piece of it says so first (readers_) and then looks whether it is still the rest he was called for: close() waits for those
    // in a piece and for nobody to wake up.
    std::atomic<uint64_t> gate_{0};
    std::atomic<int> readers_{0};
    std::thread thread_; // (last: it uses the others)
};

} // namespace sf
