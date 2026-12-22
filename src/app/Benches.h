// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Benches: one layout per stage of a job (Sculpt, Paint, Pose, Topology, Render, and the user's own), switched from a
// tab strip under the menu bar. A Bench is a whole UiLayout (trays, shelves, open sections) plus the Tool sections its
// trays show; everything else stays one click away in the menus and F3. Editing the layout while in a Bench edits that
// Bench (it saves itself like the layout always did). Pure data and JSON, no ImGui (tests/test_benches.cpp).
#pragma once

#include "app/UiLayout.h"
#include "core/Json.h"

#include <string>
#include <vector>

namespace sf {

// The built-in Benches, in tab order.
struct BenchDef {
    const char* id;   // "sculpt", "paint", "pose", "topology", "render"
    const char* name; // English, for tr()
    const char* icon; // a Lucide glyph
    const char* help; // the tab's Ctrl-help text, English
    const char* mode; // "paint": entering it turns Paint mode on; "sculpt": off; "": leaves it
};
const BenchDef* builtinBenches(int& count);
const BenchDef* findBuiltinBench(const std::string& id);

struct Bench {
    std::string id;      // a built-in's id, or "my.<n>" for one the user made
    std::string name;    // a user Bench's own name; empty for a built-in (its translated name is shown)
    std::string mode;    // as BenchDef::mode
    Json layout;         // the Bench's layout as toJson writes it; null = the built-in arrangement, never edited yet
    bool builtIn() const { return findBuiltinBench(id) != nullptr; }
};

struct BenchState {
    bool known = false;           // the file had a "benches" block (false: an older file, migrated as below)
    std::string active = "sculpt";
    std::vector<Bench> benches;   // the built-ins first (always all of them), then the user's
};

// The built-in Benches, untouched (layout null), Sculpt active.
BenchState defaultBenches();
// The arrangement a built-in Bench starts from, for a shell layout (0 Classic, 1 SculptForge), keeping the parts of
// `keep` that belong to the person rather than to a Bench (console, Library, left-handed, My Panel, shelf tile size,
// tray widths, the left shelf's width, custom brush ids). Sculpt is the standard layout with every Tool section;
// `beginner` (a new install) gives it the short Sculpt list too.
void keepPersonalLayout(UiLayout& l, const UiLayout& keep);
// pins2027: the 2027 right panel's short lists (Sculpt: Parts, Masking, Visibility, Reshape, Layers; Topology and Paint their own), the rest in All tools.
UiLayout builtinBenchLayout(const std::string& id, int shellLayout, const UiLayout& keep, bool beginner = false, bool pins2027 = false);
// Sculpt's short list of Tool sections for a new install (the whole Tool palette stays under Mesh and F3).
const std::vector<std::string>& beginnerSculptSections();

// ui.json's "benches": {"active": id, "list": [{"id", "name"?, "mode"?, "layout"?}]}. Unknown or repeated ids, user
// Benches past kBenchMax and names past 40 bytes are dropped or cut; the built-ins are always there, in order.
constexpr size_t kBenchMax = 16;
Json benchesToJson(const BenchState& s);
BenchState benchesFromJson(const Json& j);

// A Bench shared as a file (.sfbench): {"sculptforgeBench": 1, "name", "mode", "layout"}. Importing makes a new user
// Bench (a built-in shared this way comes back as the user's own copy).
Json benchFileJson(const Bench& b, const std::string& shownName);
bool benchFromFile(const Json& j, Bench& out, std::string& error);
// A .sfbench file from disk (+ > Open Bench file... on the Bench tabs): a file over kBenchFileMax is refused before anything is read (and
// never more than that is read), then parsed strictly, checked as above, and its layout read by the layout reader (with
// that reader's limits) and written back from what it read. Fuzzed by tests/fuzz/fuzz_parsers.cpp ("sfbench").
constexpr size_t kBenchFileMax = 4u << 20;
bool readBenchFile(const std::string& path, int shellLayout, Bench& out, std::string& error);

// A new user Bench id ("my.1", "my.2", ...) not used in `s`.
std::string newBenchId(const BenchState& s);
// The name a Bench shows (a built-in's English name; tr() it to show).
std::string benchName(const Bench& b);

} // namespace sf
