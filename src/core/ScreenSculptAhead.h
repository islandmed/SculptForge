// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stroke's dabs laid beside the mesh while the pen still draws: the mesh stands still, each point the dabs reach has its place here until lay() hands it out.
#pragma once

#include "core/ScreenSculpt.h"
#include "core/ScreenSculptCells.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace sf {

class LayAhead {
public:
    // For a stroke whose dabs' places are settled as they are drawn (ScreenSculpt::stand()). The mesh, the weights and the image must stay as they are until hand().
    void begin(const Mesh& mesh, const ScreenSculpt::Scratch& scratch, const SymCopy* image = nullptr);
    // The stroke's dabs so far: those it hasn't had yet are laid, in order.
    void add(const std::vector<ScreenSculpt::OnMesh>& dabs);
    size_t dabs() const { return dabs_; }
    size_t bytes() const; // of the points it keeps
    // What has moved, by the points' numbers. -> points left alone because their way was no number
    size_t hand(std::vector<uint32_t>& points, std::vector<glm::vec3>& moves) const;
    size_t deep() const; // points a Clay dab found far below its plane, so they kept that place (Point::from; tests)
    void clear();

private:
    struct More { // what only some brushes keep of a point
        glm::vec3 from, normal;
        float note;
    };
    struct Page { // kPage points of the mesh, by their numbers
        glm::vec3 from, to; // where they are now
        std::vector<glm::vec3> x; // empty: no dab has come near
        std::vector<More> more;
    };
    static constexpr size_t kPage = 1024;
    void lay(Page& page, size_t number, const DabCells& cells, const std::vector<ScreenSculpt::OnMesh>& dabs, bool more) const;

    LayWay way_;
    std::unique_ptr<SymCopy> copy_;
    std::vector<Page> pages_;
    size_t dabs_ = 0;
};

} // namespace sf
