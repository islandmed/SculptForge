// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke's dabs laid beside the mesh while the pen still draws: the mesh stands still, each point the dabs reach has its place here until lay() hands it out.
#pragma once

#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCells.h"

#include <glm/glm.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace sf {

struct LayPairs;

class LayAhead {
public:
    static constexpr size_t kPage = 1024;
    struct Alive { // how many pages there are, everybody's together (copies())
        inline static std::atomic<size_t> all{0};
        Alive() { all.fetch_add(1, std::memory_order_relaxed); }
        Alive(const Alive&) : Alive() {}
        Alive& operator=(const Alive&) = default;
        ~Alive() { all.fetch_sub(1, std::memory_order_relaxed); }
    };
    struct Page { // kPage points of the mesh, by their numbers, those no dab has moved too
        struct Rest {
            glm::vec3 normal;
            float note;
        };
        glm::vec3 lo, hi; // where they are now
        uint32_t at = 0;  // it last changed with the dabs up to this one
        std::vector<glm::vec3> x, from; // Point's. `from`: from the first dab on that keeps one (Clay, a rule); empty: none
        std::vector<uint8_t> parted;    // Point's, from the first point on that is; empty: none
        std::vector<Rest> rest;         // from the first dab on whose rule reads normals or remembers; empty: the mesh's normals, 0
        Alive alive;
    };
    // The points after the stroke's first `dabs` dabs, for other threads while the next ones are laid: nothing in it ever changes. It is of the mesh and the
    // weights begin() had.
    struct Seen {
        const Mesh* mesh = nullptr;
        size_t dabs = 0;
        std::vector<std::shared_ptr<const Page>> pages; // null: no dab has come near; new since n dabs: at > n
        // What the dabs have made of point v goes into p. -> false: not reached, all of it is the mesh's
        bool at(uint32_t v, ScreenSculpt::Point& p) const;
        std::shared_ptr<const void> beside; // what Beside made, of this one or of one some dabs before
        size_t besideDabs = 0;              // ... after so many
    };
    // Called by add(), on its thread, before a Seen is handed over: what a reader wants made of it and kept with it. It takes longer than some dabs do, so not of each. `before`: the one handed over last, with
    // what was made the last time, or null. `unread` (never empty): nobody wants it any more, asked often and on any thread; null then.
    using Beside = std::function<std::shared_ptr<const void>(const Seen* before, const Seen& now, const std::function<bool()>& unread)>;

    // For a stroke whose dabs' places are settled as they are drawn (ScreenSculpt::stand()). The mesh, the weights and the image must stay as they are until hand().
    void begin(const Mesh& mesh, const ScreenSculpt::Scratch& scratch, const SymCopy* image = nullptr, bool shows = false, Beside beside = {});
    // The stroke's dabs so far: those it hasn't had yet are laid, in order.
    // `stop` says so meanwhile: out within a page, and what it holds is good for clear() only.
    // `more` wait already: Beside is asked again only kBesideEvery dabs after the last time. Else kBesideIdle after it.
    // `unread`: nobody reads what it shows any more, though the points are wanted: out of Beside at once.
    void add(const std::vector<ScreenSculpt::OnMesh>& dabs, const std::function<bool()>& stop = {}, bool more = false, const std::function<bool()>& unread = {});
    static constexpr size_t kBesideEvery = 64, kBesideIdle = 16;
    // begun with `shows`: what each add() has left, all of it at once; before the first and after clear(): null. Any thread.
    std::shared_ptr<const Seen> seen() const;
    void unshow(); // nobody reads any more: add() makes no more of it, and no page is copied for it
    size_t dabs() const { return dabs_; }
    bool images(const SymCopy* image) const; // begun with this very image, or without as this is null: else half of the stroke is missing here
    size_t bytes() const; // of the points it keeps
    size_t copies() const; // ... and about so much of older pages that somebody still reads
    // What has moved, by the points' numbers. -> points left alone because their way was no number. `pairs`: twins as lay() writes them, else each point by itself.
    size_t hand(std::vector<uint32_t>& points, std::vector<glm::vec3>& moves, const LayPairs* pairs = nullptr) const;
    struct Cost { // since begin()
        double points = 0.0, boxes = 0.0, hand = 0.0; // ms of add(): the dabs on the points, copies too; what a reader wants made (Beside); the rest of handing over
        double copying = 0.0;                         // ms of all threads together: pages somebody still read
        size_t copied = 0, pages = 0, made = 0;       // those; all pages laid on; times Beside was asked
    };
    Cost cost() const { return {cost_.points, cost_.boxes, cost_.hand, double(copying_.load()) * 1e-6, copied_.load(), cost_.pages, cost_.made}; }
    size_t deep() const; // points a Clay dab found far below its plane, so they kept that place (Point::from; tests)
    void clear();

private:
    struct Box {
        glm::vec3 lo, hi;
    };
    struct Keeps { // what the dabs being laid need of a point besides its place
        bool from, rest;
    };
    void lay(std::shared_ptr<Page>& page, size_t number, const DabCells& cells, const std::vector<ScreenSculpt::OnMesh>& dabs, Keeps keeps) const;

    LayWay way_;
    std::unique_ptr<SymCopy> copy_;
    std::vector<Box> boxes_; // the pages' on the mesh
    std::vector<std::shared_ptr<Page>> pages_;
    Cost cost_;
    mutable std::atomic<uint64_t> copying_{0}; // ns
    mutable std::atomic<size_t> copied_{0};
    size_t dabs_ = 0;
    bool shows_ = false;
    Beside beside_;
    mutable std::mutex handing_; // seen_
    std::shared_ptr<const Seen> seen_;
};

} // namespace sf
