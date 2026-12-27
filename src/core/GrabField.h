// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A Move grab's weights for the graphics card. The grab fixes every vertex's weight at the press (Sculptor::beginGrab, with every
// option in it: Connected only, Front faces only, Auto-masking, the mask, ...), so the card can draw the whole drag from the
// mesh it holds and one vector: vertex v stands at x + sum over its entries of weight * (copy's matrix * drag), and its normal follows
// from the weights' slopes (grabFieldNormal). The mesh itself moves once, when the pen lifts (App::LiveMove).
// Renderer.cpp's vertex shader reads the same words: keep the two in step.
#pragma once

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sf {

struct GrabField {
    static constexpr uint32_t kCountBits = 6, kMaxEntries = (1u << kCountBits) - 1; // entries of one vertex
    static constexpr size_t kMaxCopies = 64;                                        // symmetry copies (the shader's uniform array)

    // Per mesh vertex: its first entry << kCountBits | how many; 0: the drag leaves its position and normal alone.
    std::vector<uint32_t> code;
    // Two words an entry. First: weight (0..1, 20 bits) | copy << 20 (8 bits) | the slope's size, low 4 bits. Second: the slope's direction
    // (octahedral, 11 + 11 bits) | the size's high 10 bits. The size is slope * radius on a log scale (0: none).
    std::vector<uint32_t> words;
    std::vector<glm::mat3> copies; // the drag's matrix for each copy
    std::vector<uint32_t> verts;   // the vertices with a code, ascending
    float radius = 0.0f;

    void clear(); // (keeps `code` all zero and allocated)
};

struct GrabEntry {
    float weight = 0.0f;
    uint32_t copy = 0;
    glm::vec3 slope{0.0f}; // of the weight over the surface, times the radius
};
void packGrabEntry(const GrabEntry& e, uint32_t out[2]);
GrabEntry unpackGrabEntry(uint32_t a, uint32_t b);

// Where the card draws a vertex at x with normal n once the drag is `delta` (the shader's arithmetic).
glm::vec3 grabFieldPosition(const GrabField& f, uint32_t v, const glm::vec3& x, const glm::vec3& delta);
glm::vec3 grabFieldNormal(const GrabField& f, uint32_t v, const glm::vec3& n, const glm::vec3& delta);

} // namespace sf
