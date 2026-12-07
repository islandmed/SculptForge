// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Forge Notes (File > Export > Forge Notes..., File > Import > Forge Notes...): client markup on a model with no
// server. The pack is one folder the studio hosts or sends however it likes:
//   notes.html          the viewer: one self-contained page (WebGL, no libraries, no network: its Content
//                       Security Policy allows only its own script, by hash, and no connections), the preview
//                       model and the stills inside it, so it opens from a disk, a share or a drive link
//   model_preview.glb   the preview the page shows (decimated), model_full.glb (optional) the full model
//   stills/turntable_NN.jpg  turntable stills when the app rendered them (written before the pack)
//   scene.txt           the scene notes the page shows
// The reviewer orbits, measures and marks up the model; Save notes downloads a
// forge-notes.json with the reviewer's markup (pins with comment threads, pen strokes, arrows, circles, text callouts,
// saved views), which File > Import > Forge Notes shows as an overlay: it never touches the mesh.
#pragma once

#include "core/Image.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace sf {

struct Document;

struct ReviewPackOptions {
    std::string folder;              // made if missing; the pack's files are (over)written inside it
    std::string title;               // empty: the document's name
    std::string notes;               // the artist's scene notes (plain text)
    std::string artist;              // the artist's or studio's name in the page header
    std::string look;                // the page's first look: "clay" (default), "lit" or "gold"; vertex paint shows in each
    std::string logoPath;            // an image for the page header (any format the app reads; re-encoded, at most 256 px)
    size_t previewTriangles = 200000; // the page's model: every visible Part decimated to its share of this
    bool fullModel = false;          // also write model_full.glb
    bool activeOnly = false;         // only the active Part
    // Before / after: an earlier version (.glb, .gltf, .obj, .fbx or .sfproj; an earlier Forge Notes folder's
    // model_preview.glb works) the page can wipe to. Empty: none.
    std::string comparePath;
    std::string compareLabel; // the page's name for it ("Round 1"); empty: "Before"
};

struct ReviewPackResult {
    std::string indexPath;
    std::string packId;
    size_t previewTriangles = 0;
    size_t parts = 0;
    size_t stills = 0;
    size_t pageBytes = 0; // notes.html
};

// Writes the pack. Stills: any stills/turntable_NN.jpg already in the folder (the app renders them just
// before) are embedded in the page. Reports progress and can be cancelled while decimating.
bool writeReviewPack(const Document& doc, const ReviewPackOptions& options, ReviewPackResult& result, std::string& error);

// The page for a pack: exposed for the tests (CSP, escaping). `dataJson` goes into a non-executable
// <script type="application/json">, with '<' escaped so no text in it can close the element.
std::string reviewPageHtml(const std::string& title, const std::string& dataJson);
// The Content-Security-Policy the page carries (script and style allowed by their SHA-256).
std::string reviewPageCsp();

// ---- The reviewer's notes (forge-notes.json, version 1) ----
// Everything is in model space (the scene coordinates the pack was made in), so it lands on later versions too.
// Text is only ever shown as text.

struct ReviewComment {
    std::string author;
    std::string created; // ISO-8601 text, as the page wrote it
    std::string text;
};

struct ReviewPin {
    std::string id;
    std::string part;
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    bool resolved = false;
    std::vector<ReviewComment> thread;
};

struct ReviewMark {
    enum class Kind { Stroke, Arrow, Circle, Text };
    std::string id;
    Kind kind = Kind::Stroke;
    std::string author;
    std::string created;
    uint32_t color = 0xff4040; // 0xRRGGBB
    std::vector<glm::vec3> points; // stroke: the line on the surface; arrow: tail, head; circle: the centre, then its
                                   // ring on the surface (optional); text: the anchor
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float radius = 0.0f; // circle, model units
    float width = 3.0f;  // line width, px
    std::vector<float> widths; // stroke: the pen's pressure per point (0-1, a share of `width`); empty = full
    std::string text;    // text callout
};

struct ReviewView {
    std::string id;
    std::string name;
    std::string author;
    glm::vec3 target{0.0f};
    float yaw = 0.0f, pitch = 0.0f; // radians, the viewer's orbit (yaw 0 looks down -Z from +Z)
    float distance = 1.0f;
    float fovY = 0.7854f; // radians
    std::vector<std::string> marks, pins; // the markup it shows (ids)
};

struct ReviewFeedback {
    std::string pack; // the pack id it answers (may be empty)
    std::string title;
    std::string reviewer;
    std::string saved;
    std::vector<ReviewPin> pins;
    std::vector<ReviewMark> marks;
    std::vector<ReviewView> views;
};

// Hard limits: a file over the size / count ones is refused (it comes from outside); longer text is cut.
constexpr size_t kReviewFeedbackMaxBytes = 32u << 20;
constexpr size_t kReviewMaxPins = 5000;
constexpr size_t kReviewMaxComments = 200; // a pin's thread
constexpr size_t kReviewMaxMarks = 5000;
constexpr size_t kReviewMaxPoints = 1000000; // over all marks
constexpr size_t kReviewMaxViews = 500;
constexpr size_t kReviewTextMax = 4000;
constexpr size_t kReviewShortMax = 200; // names, ids, dates
constexpr float kReviewCoordMax = 1.0e7f;

// Reads forge-notes.json text. Unknown keys are ignored; an item with bad numbers is skipped (counted in `skipped`);
// a wrong format or version, a too-big file or too many items is an error.
bool parseReviewFeedback(const std::string& text, ReviewFeedback& out, std::string& error, size_t* skipped = nullptr);
bool loadReviewFeedback(const std::string& path, ReviewFeedback& out, std::string& error, size_t* skipped = nullptr);
std::string reviewFeedbackJson(const ReviewFeedback& feedback);
bool saveReviewFeedback(const std::string& path, const ReviewFeedback& feedback, std::string& error);
// Text from a feedback file made safe for one line of UI: control characters dropped, cut to `maxChars` (UTF-8
// aware). (cto 12-06: names that become labels.)
std::string reviewLabel(const std::string& text, size_t maxChars);

} // namespace sf
