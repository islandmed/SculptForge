// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A drag the graphics card draws while the pen is down and the mesh takes once, when it lifts: a list of steps, and one formula that says what a
// step does to a point (a CardKind). Each point goes through the whole list from where it stood at the press, every step from where the one before
// left it, and carries the derivative of its way along, which turns its normal. Card and mesh read the same numbers (cardNumbers): the card by the
// kind's shader text (render/CardShader.h), the mesh by its `move` (Sculptor::layCard).
//
// A new kind is a file of its own: `move`, the same arithmetic as shader text, `reach` and `most`; then one line in cardKinds() (CardSteps.cpp).
// Its tests: cardCheck (reach and most hold), and a row in tests/tools/card_steps.cpp (the card shows what is laid).
#pragma once

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace sf {

class Mesh;
struct GrabField;
struct SymCopy;
struct CardRun;

// What the first three of four numbers are, so that each symmetry copy gets its own: mirrored as a place, as a direction, as an axis to turn about
// (a mirror flips it once more), or left alone. The fourth is always left alone.
enum class CardNumber : uint8_t { Plain, Place, Way, Turn };

// The point a step works on, as it was when the list began: at the press, or, in a long drag, when its first steps were laid on the mesh while the pen went
// on (App::liveStepsLay): start = the last lay's, normal = the surface's there. A kind that reads them so that this shows ("so far from the press", a frame
// off the press's normal) says pieces = false, or brings what it needs from the press in its steps or its numbers per point. Its test: cardPieces.
struct CardPoint {
    glm::vec3 start{0.0f}, normal{0.0f, 0.0f, 1.0f};
    glm::vec4 own[2]{};     // the kind's numbers for this very point (CardRun::own)
};

struct CardKind {
    const char* name;             // the shader's function is card<name>
    std::vector<CardNumber> head; // the drag's own numbers, four at a time
    std::vector<CardNumber> step; // a step's; the first is a Place: `reach` is measured from it
    int own;                      // numbers per point, four at a time (0..2)
    bool pieces; // a long drag may be laid in pieces (CardPoint::start is then the last lay's); false: always whole, however long the list grows
    // How far the step takes a point that now stands at x: adds it to u, and to G (null: not wanted) its derivative by x.
    // `head`, `step`: this copy's numbers. `way`: d x / d start up to here (null with G): a term that hangs on the point's start (a target of its own, say),
    // whose derivative by the start is A, goes into G as A * inverse(way).
    void (*move)(const CardRun& run, const glm::vec4* head, const glm::vec4* step, const CardPoint& p, const glm::vec3& x, const glm::mat3* way, glm::vec3& u, glm::mat3* G);
    // No point farther than this from the step's place is moved by it. Too small, and the card leaves clusters out (cardCheck finds it).
    float (*reach)(const CardRun& run, const glm::vec4* step);
    // No point ends farther than this from where it stood, over all steps and `copies` copies.
    float (*most)(const CardRun& run, size_t copies);
    // GLSL 3.30 and ES 3.20:
    // void card<name>(int head, int step, CardPoint p, vec3 x, mat3 way, inout vec3 u, inout mat3 G)
    // with cardNumber(head + i), cardNumber(step + i) for the numbers above and cardMap(uv) for the map.
    const char* shader;
    // `move` for kCardLanes points at once, to the bit, for laying: x, y, z += what the step moves them * share. Null: point by point. Only for kinds that
    // read nothing of the point but where it stands. (Plain loops of a fixed length, which the compiler makes vectors of: Elastic Grab at 28M, 3 s of laying.)
    void (*lanes)(const glm::vec4* head, const glm::vec4* step, float* x, float* y, float* z, const float* share) = nullptr;
};
inline constexpr int kCardLanes = 16;

// A picture the steps read (a stamp): bilinear, clamped at its edges, worked out alike on the card and here.
struct CardMap {
    int width = 0, height = 0;
    std::vector<glm::vec4> texels; // row after row
    glm::vec4 at(glm::vec2 uv) const;
};

struct CardRun {
    const CardKind* kind = nullptr;
    std::vector<glm::vec4> head;  // kind->head.size()
    std::vector<glm::vec4> steps; // kind->step.size() each
    size_t before = 0;            // steps of the drag that went before these (they are on the mesh)
    size_t whole = 0;             // so many steps stay as they are from here on; the rest may still change (the one the pen has begun)
    float radius = 1.0f;          // the brush's
    std::shared_ptr<const std::vector<glm::vec4>> own; // kind->own per mesh vertex, from the press on
    std::shared_ptr<const CardMap> map;

    void drop(size_t n) { // the first n whole steps are on the mesh
        steps.erase(steps.begin(), steps.begin() + std::ptrdiff_t(n * kind->step.size()));
        whole -= n, before += n;
    }
    size_t count() const { return kind && !kind->step.empty() ? steps.size() / kind->step.size() : 0; }
    const glm::vec4* step(size_t i) const { return steps.data() + i * kind->step.size(); }
};

// Every kind the app has; the shader is made of these. A kind's number is its place here.
std::span<const CardKind* const> cardKinds();

// The numbers as the card gets them: [0] steps, copies, numbers of a head, of a step | [1] the kind, the radius of the weights (0: every point goes whole)
// | each copy's head | step after step, in each copy after copy. [1].w: where the numbers of the drag behind it begin (0: it is the last).
constexpr size_t kCardHead = 2;
std::vector<glm::vec4> cardNumbers(const CardRun& run, std::span<const SymCopy> copies, const GrabField* shares, int kind);
// Drags one behind the other, each begun where the one before it left the surface: with its own radius, head and copies.
struct CardDrag {
    CardRun run;
    std::vector<SymCopy> copies;
    int kind = 0;
};
std::vector<glm::vec4> cardNumbers(std::span<const CardDrag> drags);

// Takes x through the list by `numbers` (the card's loop, line by line: render/CardShader.cpp). `v`: the point, for its share. `way`: d x / d start.
void cardMove(const CardRun& run, std::span<const glm::vec4> numbers, const GrabField* shares, uint32_t v, CardPoint p, glm::vec3& x, glm::mat3* way);
CardPoint cardPoint(const CardRun& run, const Mesh& mesh, uint32_t v);
// A normal taken along: by the cofactors of `way`.
glm::vec3 cardNormal(const glm::mat3& way, const glm::vec3& n);
// The balls that hold every point the steps from `from` on move: centre and reach, copy after copy.
std::vector<glm::vec4> cardReaches(const CardRun& run, std::span<const SymCopy> copies, size_t from = 0);

// Points with weights: how much of the drag each takes (a mask, hidden faces, a falloff that is not by distance), once at the press. A table as a Move's
// (core/GrabField.h) read the other way round: a point without an entry goes whole; an entry of kEveryCopy holds for each copy, one of a copy for that alone.
constexpr uint32_t kEveryCopy = 255;
float cardShare(const GrabField& f, uint32_t v, uint32_t copy, glm::vec3& slope); // (`slope`: how it changes across the surface, per length)
// Makes it. share(copy, vertex) 0..1; `apart`: it differs from copy to copy (else asked for copy 0 only). False: too many entries.
bool cardShares(const Mesh& mesh, size_t copies, bool apart, float radius, const std::function<float(size_t, uint32_t)>& share, GrabField& out);

// Whether a drag laid in two goes, cut after any of its whole steps, is the drag laid once, to the bit; for a kind's tests.
bool cardPieces(const CardRun& run, std::span<const SymCopy> copies, const Mesh& mesh, const GrabField* shares = nullptr);
// Whether a kind keeps its word, over every point of `mesh`: for its tests.
struct CardCheck {
    size_t moved = 0;   // points the list moves
    size_t beyond = 0;  // ... that stood outside every step's reach: the card would not draw them moved
    float farthest = 0.0f, said = 0.0f; // how far one went, and `most`
    bool holds() const { return beyond == 0 && farthest <= said; }
};
CardCheck cardCheck(const CardRun& run, std::span<const SymCopy> copies, const Mesh& mesh, const GrabField* shares = nullptr);

} // namespace sf
