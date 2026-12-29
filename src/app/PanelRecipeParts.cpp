// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sculta Parts: the library of exact parts (core/PartRecipes.h) in the Tool panel's place. A picture, then a click or a drag on the
// sculpt places it (Insert does the placing, App.cpp and InsertPreview.cpp); the part then has its measures as sliders,
// three handles (Size, Turn, Depth) and the choice of staying a Part, being joined to the sculpt or cut out of it. The
// recipes run on a worker: the newest values win, and the part on screen stays until the new one is there. What is on screen while
// a slider or a handle is held is thrown away on release and made again by one command, so there is one undo step.
#include "app/App.h"
#include "app/NativeDialog.h"
#include "app/Pickers.h"
#include "app/Theme.h"
#include "app/Ui.h"

#include "core/PartRecipes.h"
#include "core/Parts.h"
#include "core/Undo.h"

#include <IconsLucide.h>
#include <imgui_internal.h> // (the other hints' windows)

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <future>
#include <memory>
#include <optional>
#include <utility>

namespace sf {

namespace assets {
extern const unsigned char partPictures[];
extern const unsigned long long partPictures_size;
} // namespace assets

struct RecipePartsState {
    enum class View { Closed, Library, Part };
    enum Mode { Keep, Join, Cut };
    enum class Handle { None, Size, Turn, Depth };

    View view = View::Closed;
    char search[64] = "";
    PartRecipeUse use;     // what is being placed, or the chosen part's measures as the sliders show them
    bool placed = false;   // a part was placed since the picture was chosen: a click on one picks it
    std::vector<GLuint> pictures;

    // The worker.
    struct Made {
        PartRecipeUse use;
        RecipeMesh raw, mesh; // as the recipe makes it (the ghost), and split
        std::string error;
    };
    std::future<Made> job;
    std::shared_ptr<std::atomic<bool>> cancel;
    PartRecipeUse jobUse;
    Made made;
    std::string error;
    bool jobRaw = false; // the shape being placed or changed (else one that is only needed later)
    std::optional<Args> placing; // clicked before the part was ready: placed when it is
    uint32_t placingOn = 0;

    // The chosen part.
    uint32_t part = 0;  // Part id
    uint32_t host = 0;  // the sculpt it was placed on
    uint32_t result = 0; // what Join or Cut out made of the two (0: still a Part)
    Mode mode = Keep;
    PartRecipeFit fit;
    bool sculpted = false; // sculpted on since: no sliders
    std::vector<PartRecipeUse> fitted; // when `fit` was read
    size_t fittedAt = 0;
    bool fitting = false;  // not known yet: the worker builds `missing` first
    PartRecipeUse missing;
    bool cutWaits = false; // Cut out follows when its outline is ready

    // A slider or a handle being held.
    bool live = false;
    bool released = false; // let go, waiting for the last shape
    Mode liveMode = Keep; // to go back to on release
    Mesh before;
    double scale = 1.0, turn = 0.0, depth = 0.0;
    PartRecipeUse shownUse;
    std::array<double, 3> shown{};
    Handle handle = Handle::None;
    ImVec2 centre{}, press{}, axis{}; // on screen; axis: px for one scene unit along the part
    float unitsPerPx = 0.0f;
    ImVec2 spots[3];
    bool spotsOn = false;

    // A click beside the active Part, on a placed one (a drag there still turns the view).
    uint32_t clicked = 0;
    ImVec2 clickedAt{};

    // Parts placed or changed here and left with Done. Undo is per Part and Done goes back to the sculpt, so Undo right after it
    // would find nothing: it follows these instead (recipePartUndo), as long as nothing else happened on either Part.
    struct Left {
        uint32_t part = 0, host = 0;
        size_t floor = 0; // undo goes back to this many steps; 0: the part was placed here, so it goes as a whole
        bool closed = false; // Done was pressed: the marks count
        Document::StackMark partMark, hostMark;
    };
    std::vector<Left> left;
    std::vector<uint32_t> taken;   // Parts that recipePartUndo took away
    std::vector<uint32_t> results; // Parts that Join or Cut out made here

    double longestMs = 0.0; // tests: the panel's longest work in one frame

    ~RecipePartsState() {
        if (cancel) cancel->store(true);
    }
};

// A parts_* command from outside the panel (console, AI link, UI test) whose shape isn't built yet.
struct PartsCommandJob {
    std::string name;
    Args args;
    // The scene it was given for: every Part's own data (another document has others, though its ids may be the same) and
    // where its history stood. New, Open, an undo, a delete, a stroke: not the same scene any more.
    struct Stand {
        std::weak_ptr<const void> data;
        Document::StackMark mark;
    };
    std::vector<Stand> stood;
    int active = 0;
    static std::vector<Stand> standOf(const Document& doc) {
        std::vector<Stand> all;
        for (int i = 0; i < doc.partCount(); ++i) all.push_back({doc.parts[size_t(i)].data, Document::stackMark(doc.partUndo(i))});
        return all;
    }
    bool sameScene(const Document& doc) const {
        const std::vector<Stand> now = standOf(doc);
        if (doc.activePart != active || now.size() != stood.size()) return false;
        for (size_t i = 0; i < now.size(); ++i)
            if (stood[i].data.expired() || stood[i].data.lock() != now[i].data.lock() || !(stood[i].mark == now[i].mark)) return false;
        return true;
    }
    std::shared_ptr<std::atomic<bool>> cancel = std::make_shared<std::atomic<bool>>(false);
    std::future<void> built;
    ~PartsCommandJob() { cancel->store(true); } // (runs before `built` waits for its thread)
};

namespace {
using State = RecipePartsState;

constexpr int kSheetColumns = 8, kSheetCell = 160;
constexpr float kLeastPx = 45.0f; // half the size a click gives a part on screen

template <class T> bool ready(const std::future<T>& f) {
    return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

int partIndex(const Document& doc, uint32_t id) {
    for (int i = 0; i < doc.partCount(); ++i)
        if (id && doc.parts[size_t(i)].id == id) return i;
    return -1;
}

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string valuesText(const PartRecipeUse& use) {
    std::string out;
    if (const PartRecipe* r = findPartRecipe(use.id))
        for (const PartMeasure& m : r->measures) {
            char one[64];
            std::snprintf(one, sizeof one, "%s%s=%g", out.empty() ? "" : ",", m.id, double(partMeasure(use, m)));
            out += one;
        }
    return out;
}

PartRecipeUse outlineOf(PartRecipeUse use) {
    use.outline = true;
    return use;
}

struct FrameWork { // how long the app's own thread is held up
    State& s;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    ~FrameWork() { s.longestMs = std::max(s.longestMs, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count()); }
};

const char* sayName(const PartRecipeUse& use) {
    const PartRecipe* r = findPartRecipe(use.id);
    return r ? tr(r->name) : "";
}

void uploadPictures(State& s) {
    s.pictures.assign(partRecipes().size() + 3, 0);
    Image sheet;
    std::string error;
    if (!Image::decode(assets::partPictures, size_t(assets::partPictures_size), sheet, error)) return;
    std::vector<uint8_t> cell(size_t(kSheetCell) * kSheetCell * 4);
    for (size_t i = 0; i < s.pictures.size(); ++i) {
        const int x = int(i) % kSheetColumns * kSheetCell, y = int(i) / kSheetColumns * kSheetCell;
        if (x + kSheetCell > sheet.width || y + kSheetCell > sheet.height) break;
        for (int row = 0; row < kSheetCell; ++row)
            std::copy_n(&sheet.rgba[(size_t(y + row) * size_t(sheet.width) + size_t(x)) * 4], size_t(kSheetCell) * 4,
                        &cell[size_t(row) * kSheetCell * 4]);
        gl::GenTextures(1, &s.pictures[i]);
        gl::BindTexture(GL_TEXTURE_2D, s.pictures[i]);
        gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
        gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), kSheetCell, kSheetCell, 0, GL_RGBA, GL_UNSIGNED_BYTE, cell.data());
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
        gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
    }
    gl::BindTexture(GL_TEXTURE_2D, 0);
}

ImTextureID picture(const State& s, size_t i) { return i < s.pictures.size() ? ImTextureID(intptr_t(s.pictures[i])) : ImTextureID(0); }

float distance(ImVec2 a, ImVec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }
} // namespace

bool App::recipePartsOpen() const { return recipeParts_ && recipeParts_->view != State::View::Closed; }

double App::recipePartsTestValue(const std::string& name) {
    // recipe_parts_send_X: a command from outside in a new session, and X happens at once, while it waits for its shape.
    if (const std::string send = "recipe_parts_send_"; name.rfind(send, 0) == 0) {
        const std::string what = name.substr(send.size());
        forgetPartRecipesForTest();
        if (what == "new" || what == "open") runCommand("parts_place", {{"id", std::string("nut")}, {"x", 0.0}, {"y", 0.0}, {"z", 1.0}, {"nx", 0.0}, {"ny", 0.0}, {"nz", 1.0}});
        else if (what == "under") runCommand("parts_finish", {{"mode", std::string("join")}});
        else runCommand("parts_set", {{"values", std::string("w=40")}});
        if (!partsCommand_) return 0.0;
        if (what == "new") runCommand("new_sphere", {{"subdivisions", 4.0}});
        else if (what == "open") runCommand("open_project", {{"path", std::string("recipe-parts.sfproj")}});
        else if (what == "undo") runCommand("undo");
        else if (what == "under") runCommand("part_delete", {{"index", 0.0}});
        else if (what == "delete") runCommand("part_delete", {{"index", double(doc_.activePart)}});
        return lastCommandOk_ && partsCommand_ ? 1.0 : 0.0;
    }
    if (name == "recipe_parts_waiting") return partsCommand_ ? 1.0 : 0.0;
    if (name == "recipe_parts_stopped") { // the last one from outside ended, and said why
        CommandResult r;
        return !partsCommand_ && takeCommandResult(r) && !r.ok && r.message.find("the scene changed") != std::string::npos ? 1.0 : 0.0;
    }
    if (name == "recipe_parts_open") return recipeParts_ ? double(int(recipeParts_->view)) : 0.0;
    if (name == "recipe_parts_ready") return recipeParts_ && recipeParts_->made.mesh && recipeParts_->made.use == recipeParts_->use ? 1.0 : 0.0;
    if (name == "recipe_parts_busy")
        return recipeParts_ && (recipeParts_->job.valid() || recipeParts_->fitting || recipeParts_->released || recipeParts_->cutWaits || recipeParts_->placing) ? 1.0 : 0.0;
    if (name == "recipe_parts_built_here") return double(partRecipeBuildsHere());
    if (name == "recipe_parts_longest_ms") return recipeParts_ ? std::exchange(recipeParts_->longestMs, 0.0) : 0.0;
    if (name == "recipe_parts_forget") return forgetPartRecipesForTest(), 1.0;
    if (name == "recipe_parts_mode") return recipeParts_ ? double(int(recipeParts_->mode)) : 0.0;
    return std::nan("");
}

// The panel's own: what they need is ready, and their result is read right after.
void App::recipePartCommand(const std::string& name, const Args& args) {
    ++partsCommandNow_;
    runCommand(name, args);
    --partsCommandNow_;
}

// True: a worker builds what the command needs, and pollPartsCommand runs it then (its result goes to commandResult_).
bool App::startPartsCommand(const std::string& name, const Args& args) {
    if (partsCommandNow_ > 0 || name.rfind("parts_", 0) != 0 || !exactPartsAvailable()) return false;
    if (!recipeParts_) recipeParts_ = std::make_shared<State>();
    const FrameWork work{*recipeParts_};
    PartRecipeUse missing;
    if (!partCommandMissing(doc_, name, args, missing)) return false;
    if (partsCommand_) {
        status_ = std::string(kExactPartsName) + ": still getting the last part ready";
        lastCommandOk_ = false;
        return true;
    }
    auto job = std::make_shared<PartsCommandJob>();
    job->name = name;
    job->args = args;
    job->stood = PartsCommandJob::standOf(doc_);
    job->active = doc_.activePart;
    job->built = std::async(std::launch::async, [missing, cancel = job->cancel] {
        std::string error;
        buildPartRecipe(missing, error, cancel.get()); // (kept, a failure too: the command finds it and says why)
    });
    commandResult_.reset();
    partsCommand_ = std::move(job);
    status_ = tr("Getting the part ready...");
    lastCommandOk_ = true;
    return true;
}

void App::pollPartsCommand() {
    if (!partsCommand_) return;
    redrawIn(0.016);
    if (!ready(partsCommand_->built) || jobWaitsForStroke()) return;
    const FrameWork work{*recipeParts_};
    const std::shared_ptr<PartsCommandJob> job = std::exchange(partsCommand_, nullptr);
    if (job->sameScene(doc_)) {
        runCommand(job->name, job->args);
        if (partsCommand_) return; // (one more shape: the new measures, Cut out's outline)
    } else {
        lastCommandOk_ = false;
        status_ = job->name + " stopped: the scene changed while its shape was made ready";
        console_.print(Console::Kind::Error, status_);
        console_.seenStatus(status_);
    }
    commandResult_ = CommandResult{lastCommandOk_, status_};
}

void App::openRecipeParts() {
    if (!exactPartsAvailable()) return;
    if (!recipeParts_) recipeParts_ = std::make_shared<State>();
    State& s = *recipeParts_;
    if (s.pictures.empty()) uploadPictures(s);
    s.view = State::View::Library;
    s.search[0] = 0;
    uiPrefs_.recipePartsSeen = true;
    leaveDrawModes();
    if (s.use.id.empty()) s.use.id = partRecipes().front().id; // (made ready now, so the first picture chosen follows at once)
}

void App::closeRecipeParts() {
    if (!recipeParts_) return;
    recipePartCommit(true);
    State& s = *recipeParts_;
    if (insertMeshKey_ == "recipe") stopInsert();
    for (State::Left& l : s.left) {
        const int part = partIndex(doc_, l.part), host = partIndex(doc_, l.host);
        if (l.closed || part < 0 || host < 0) continue;
        l.closed = true;
        l.partMark = Document::stackMark(doc_.partUndo(part));
        l.hostMark = Document::stackMark(doc_.partUndo(host));
    }
    std::erase_if(s.left, [&](const State::Left& l) { // taken away again, joined or cut (its own undo has it), or only looked at
        const int part = partIndex(doc_, l.part);
        return !l.closed || part < 0 || !doc_.parts[size_t(part)].visible || doc_.partUndo(part).undoCount() <= l.floor;
    });
    // Back to the sculpt, so the next stroke goes there and not on the bolt.
    if (const int host = partIndex(doc_, s.host); s.view == State::View::Part && !s.result && host >= 0 && doc_.activePartInfo().id == s.part)
        runCommand("part_select", {{"index", double(host)}});
    s.view = State::View::Closed;
    s.part = s.host = s.result = 0;
    s.placed = s.fitting = s.cutWaits = false;
    s.placing.reset();
    recipePartDragged_ = false;
}

// Undo on the sculpt right after Done: the part placed last goes again (Redo brings it back), or its last changes do.
bool App::recipePartUndoable() const { // (asked every frame: the Undo button and its shortcut are off while there is nothing to undo)
    if (!recipeParts_ || recipePartsOpen() || recipeParts_->left.empty()) return false;
    const State::Left& l = recipeParts_->left.back();
    const int part = partIndex(doc_, l.part), host = partIndex(doc_, l.host);
    return part >= 0 && host >= 0 && host == doc_.activePart && Document::stackMark(doc_.partUndo(part)) == l.partMark &&
           Document::stackMark(doc_.partUndo(host)) == l.hostMark;
}

bool App::recipePartUndo() {
    if (!recipePartUndoable()) return false;
    const State::Left l = recipeParts_->left.back();
    recipeParts_->left.pop_back();
    runCommand("part_select", {{"index", double(partIndex(doc_, l.part))}});
    if (!lastCommandOk_) return true;
    while (partIndex(doc_, l.part) >= 0 && doc_.activePartInfo().id == l.part && doc_.undo.undoCount() > l.floor) {
        if (UndoRecord* step = doc_.undo.lastUndo(); step && step->part && step->part->id == l.part) // (it may lead to the part placed before)
            step->part->returnTo = l.host; // Undo and Redo both work from the sculpt
        runCommand("undo");
        if (!lastCommandOk_) break;
    }
    if (partIndex(doc_, l.part) < 0) recipeParts_->taken.push_back(l.part);
    if (const int back = partIndex(doc_, l.host); partIndex(doc_, l.part) < 0 && back >= 0 && back != doc_.activePart)
        runCommand("part_select", {{"index", double(back)}});
    return true;
}

// Several taken away by Undo wait at the sculpt: once the first is back, with nothing of its own left to redo, Redo goes on with the next.
bool App::recipePartRedoable() const {
    if (!recipeParts_ || recipePartsOpen() || doc_.canRedo() || !doc_.awayRedo.step) return false;
    const std::vector<uint32_t>& taken = recipeParts_->taken;
    const int at = partIndex(doc_, doc_.awayRedo.activeId);
    return at >= 0 && at != doc_.activePart && std::find(taken.begin(), taken.end(), doc_.awayRedo.step->id) != taken.end() &&
           Document::stackMark(doc_.partUndo(at)) == doc_.awayRedo.at;
}

void App::recipePartRedo() {
    if (recipePartRedoable()) runCommand("part_select", {{"index", double(partIndex(doc_, doc_.awayRedo.activeId))}});
}

// What Join and Cut out made is shown alone because the two it was made of are hidden: that isn't Solo to the user.
bool App::recipePartResultShown() const {
    if (!recipeParts_) return false;
    const uint32_t now = doc_.activePartInfo().id;
    if (std::find(recipeParts_->results.begin(), recipeParts_->results.end(), now) == recipeParts_->results.end()) return false;
    return std::none_of(doc_.parts.begin(), doc_.parts.end(), [](const Part& p) { return !p.visible && p.shownBeforeSolo == 1; });
}

void App::drawRecipePartsButton() {
    if (!exactPartsAvailable()) return;
    const float width = ImGui::GetContentRegionAvail().x;
    const bool fresh = !uiPrefs_.recipePartsSeen;
    if (const Part& part = doc_.activePartInfo(); !part.recipe.empty()) {
        const std::string edit = std::string(tr("Change this part")) + ": " + sayName(part.recipe.back());
        if (ImGui::Button((edit + "###recipeparts.edit").c_str(), ImVec2(width, 0))) editRecipePart(doc_.activePart);
        ui::HelpText("Change this part", nullptr, "Brings back the sliders and handles of a part placed from the library.", "Tool > Parts");
    }
    const std::string label = std::string(ICON_LC_NUT "  ") + kExactPartsName + (fresh ? std::string("   ") + tr("New") : std::string());
    if (ImGui::Button((label + "###recipeparts.open").c_str(), ImVec2(width, 0))) openRecipeParts();
    if (fresh)
        ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), theme::u32(theme::accent), ImGui::GetStyle().FrameRounding, 0,
                                            1.5f * uiScale_);
    ui::HelpText(kExactPartsName, nullptr, "Bolts, vents, pipes, gears: pick a picture and click on the sculpt to place it.", "Tool > Parts");
}

void App::recipePartChosen(int index) {
    if (!recipeParts_ || index < 0 || index >= int(partRecipes().size())) return;
    State& s = *recipeParts_;
    recipePartCommit(true);
    leaveDrawModes();
    s.use = {};
    s.use.id = partRecipes()[size_t(index)].id;
    s.placed = false;
    s.placing.reset();
    s.error.clear();
    insertType_ = "mesh";
    insertMeshKey_ = "recipe";
    insertMeshValue_ = s.use.id;
    insertForcePart_ = true;
}

bool App::recipePartGhost(const glm::vec3& at, const glm::vec3& normal, float size, Mesh& piece, float& sink) {
    if (!recipeParts_) return false;
    const State& s = *recipeParts_;
    if (!s.made.raw || s.made.use.id != s.use.id) return false;
    if (s.view == State::View::Part && drag_ == Drag::None && !recipePartDragged_) { // a click there places nothing (recipePartMouseDown)
        for (int i = 0; s.spotsOn && i < 3; ++i)
            if (distance(s.spots[i], ImVec2(mouseX_, mouseY_)) < 22.0f * uiScale_) return false;
        if (const int there = pickPartExact(mouseX_, mouseY_, nullptr); there >= 0 && !doc_.parts[size_t(there)].recipe.empty()) return false;
    }
    const glm::vec3 extent = partRecipeExtent(*s.made.raw);
    const float whole = std::max({extent.x, extent.y, extent.z});
    if (!(whole > 0.0f)) return false;
    piece = partRecipeMesh(*s.made.raw, {glm::dmat4(glm::dmat3(1.0 / double(whole)))});
    sink = partRecipeSink(doc_, *s.made.raw, at, normal, size / whole);
    return true;
}

void App::recipePartPlace(Args args) {
    if (!recipeParts_) return;
    State& s = *recipeParts_;
    args["size"] = double(2.0f * std::max(insertPx_, kLeastPx * uiScale_) * insertWorldPerPx());
    args["id"] = s.use.id;
    args["values"] = valuesText(s.use);
    if (partRecipeReady(s.use)) return recipePartPlaceNow(args);
    s.placing = std::move(args);
    s.placingOn = doc_.activePartInfo().id;
}

void App::recipePartPlaceNow(const Args& args) {
    State& s = *recipeParts_;
    const uint32_t host = doc_.activePartInfo().id;
    recipePartCommand("parts_place", args);
    if (!lastCommandOk_) return;
    chainInsertUndo();
    const PartRecipeUse use = s.use;
    editRecipePart(doc_.activePart);
    s.host = host;
    s.left.back().host = host;
    s.left.back().floor = 0; // (placed just now: undo takes it away)
    s.use = use;
    s.placed = true;
}

void App::editRecipePart(int part) {
    if (part < 0 || part >= doc_.partCount() || doc_.parts[size_t(part)].recipe.empty()) return;
    if (!recipePartsOpen()) openRecipeParts();
    if (!recipeParts_) return;
    const FrameWork work{*recipeParts_};
    recipePartCommit(true);
    State& s = *recipeParts_;
    if (part != doc_.activePart) {
        runCommand("part_select", {{"index", double(part)}});
        if (!lastCommandOk_) return;
    }
    s.view = State::View::Part;
    s.part = doc_.activePartInfo().id;
    if (std::none_of(s.left.begin(), s.left.end(), [&](const State::Left& l) { return l.part == s.part && !l.closed; })) {
        std::erase_if(s.left, [&](const State::Left& l) { return l.part == s.part; });
        s.left.push_back({s.part, part > 0 ? doc_.parts[size_t(part) - 1].id : 0, doc_.undo.undoCount(), false, {}, {}});
    }
    s.host = part > 0 ? doc_.parts[size_t(part) - 1].id : 0; // (parts_place puts it right below its sculpt)
    s.result = 0;
    s.mode = State::Keep;
    s.placed = true;
    s.cutWaits = false;
    s.placing.reset();
    s.fit = {};
    s.use = doc_.activePartInfo().recipe.back(); // (until the fit is known)
    s.use.outline = false;
    recipePartRefit();
    s.shownUse = s.use;
    if (insertMeshKey_ == "recipe" && insertMeshValue_ != s.use.id) stopInsert();
}

void App::recipePartRefit() {
    State& s = *recipeParts_;
    s.fitted = doc_.activePartInfo().recipe;
    s.fittedAt = doc_.undo.undoCount();
    const PartFit fit = fitReadyPartRecipe(doc_.activePartInfo(), doc_.mesh.positions, doc_.mesh.triangles, s.fit, s.missing);
    s.fitting = fit == PartFit::NotReady;
    s.sculpted = fit == PartFit::No;
    if (fit != PartFit::Fits) return;
    s.use = s.fit.use;
    s.use.outline = false;
}

// While a slider or a handle is held: the part as it will be.
void App::recipePartLive() {
    State& s = *recipeParts_;
    if (s.fitting) return;
    if (!s.live) {
        s.liveMode = s.mode;
        recipePartFinishMode(State::Keep); // (a cut is made again on release)
        if (doc_.activePartInfo().id != s.part || s.sculpted) return;
        s.before = doc_.mesh;
        s.scale = 1.0, s.turn = s.depth = 0.0;
        s.shown = {1.0, 0.0, 0.0};
        s.shownUse = s.fit.use;
        s.live = true;
    }
    const std::array<double, 3> now{s.scale, s.turn, s.depth};
    const bool made = s.made.mesh && s.made.use == s.use; // (else the last shape stands, moved)
    const PartRecipeUse& shape = made ? s.use : s.shownUse;
    if (shape == s.shownUse && now == s.shown) return;
    std::string error;
    const RecipeMesh mesh = made ? s.made.mesh : shape == s.fit.use ? s.fit.mesh : partRecipeReady(shape) ? buildPartRecipe(shape, error) : nullptr;
    if (!mesh) return;
    std::vector<glm::dmat4> places = s.fit.places;
    adjustPartPlaces(places, s.scale, s.turn, s.depth);
    doc_.mesh = partRecipeMesh(*mesh, places);
    doc_.mesh.topologyDirty = true;
    doc_.bvhDirty = true;
    s.shownUse = shape;
    s.shown = now;
}

void App::recipePartLetGo() {
    State& s = *recipeParts_;
    if (partRecipeReady(s.use)) recipePartCommit(true);
    else s.released = s.live;
}

void App::recipePartSettle() {
    if (recipeParts_->released) recipePartCommit(true);
}

void App::recipePartCommit(bool keep) {
    if (!recipeParts_ || !recipeParts_->live) return;
    State& s = *recipeParts_;
    const PartRecipeUse use = partRecipeReady(s.use) ? s.use : s.shownUse; // (never built here)
    s.live = s.released = false;
    s.handle = State::Handle::None;
    if (doc_.activePartInfo().id != s.part) return;
    doc_.mesh = std::move(s.before);
    s.before = {};
    doc_.mesh.topologyDirty = true;
    doc_.bvhDirty = true;
    if (keep && (use != s.fit.use || s.scale != 1.0 || s.turn != 0.0 || s.depth != 0.0))
        recipePartCommand("parts_set", {{"values", valuesText(use)}, {"scale", s.scale}, {"turn", s.turn}, {"depth", s.depth}});
    s.scale = 1.0, s.turn = s.depth = 0.0;
    recipePartRefit();
    recipePartFinishMode(s.liveMode);
}

// Keep as Part, Join or Cut out: made at once, so what is on screen is what there is. Choosing another takes the last one back first.
void App::recipePartFinishMode(int mode) {
    State& s = *recipeParts_;
    s.cutWaits = mode == State::Cut && s.mode != State::Cut && !s.sculpted && !partRecipeReady(outlineOf(s.use));
    if (s.cutWaits || mode == s.mode) return;
    if (s.result) {
        const UndoRecord* last = doc_.undo.lastUndo();
        if (doc_.activePartInfo().id != s.result || !last || !last->part || last->part->id != s.result) return; // sculpted on since
        runCommand("undo");
        s.result = 0;
        s.mode = State::Keep;
        if (const int i = partIndex(doc_, s.part); i >= 0 && i != doc_.activePart) runCommand("part_select", {{"index", double(i)}});
    }
    if (mode == State::Keep || doc_.activePartInfo().id != s.part) return;
    const int host = partIndex(doc_, s.host);
    if (host < 0) return;
    recipePartCommand("parts_finish", {{"mode", std::string(mode == State::Join ? "join" : "cut")}, {"on", doc_.parts[size_t(host)].name}});
    if (!lastCommandOk_) return;
    s.result = doc_.activePartInfo().id;
    s.results.push_back(s.result);
    s.mode = State::Mode(mode);
}

bool App::recipePartMouseDown(float x, float y, SDL_Keymod mod) {
    if (mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT | SDL_KMOD_GUI)) return false;
    if (!recipePartsOpen()) {
        const int other = doc_.partCount() > 1 && insertType_.empty() ? pickPart(x, y) : -1;
        if (other >= 0 && other != doc_.activePart && !doc_.parts[size_t(other)].recipe.empty()) {
            if (!recipeParts_) recipeParts_ = std::make_shared<State>();
            recipeParts_->clicked = doc_.parts[size_t(other)].id;
            recipeParts_->clickedAt = ImVec2(x, y);
        }
        return false;
    }
    recipePartSettle();
    State& s = *recipeParts_;
    if (s.spotsOn) {
        int nearest = -1;
        float best = 22.0f * uiScale_;
        for (int i = 0; i < 3; ++i)
            if (const float d = distance(s.spots[i], ImVec2(x, y)); d < best) best = d, nearest = i;
        if (nearest >= 0) {
            s.handle = State::Handle(nearest + 1);
            s.press = ImVec2(x, y);
            drag_ = Drag::RecipePart;
            return true;
        }
    }
    if (s.view == State::View::Part) {
        const int there = pickPartExact(x, y, nullptr);
        if (there >= 0 && !doc_.parts[size_t(there)].recipe.empty() && doc_.parts[size_t(there)].id != s.part) {
            editRecipePart(there);
            drag_ = Drag::RecipePart;
            return true;
        }
        if (there >= 0 && doc_.parts[size_t(there)].id == s.part) { // a click on the chosen part changes nothing
            drag_ = Drag::RecipePart;
            return true;
        }
    }
    return false;
}

void App::recipePartRelease() {
    if (recipeParts_ && recipeParts_->handle != State::Handle::None) recipePartLetGo();
    if (recipeParts_) recipeParts_->handle = State::Handle::None;
}

bool App::recipePartEscape() {
    if (!recipePartsOpen()) return false;
    if (recipePartDragged_) {
        recipePartDragged_ = false;
        return true;
    }
    if (drag_ == Drag::Insert) return false; // (App.cpp drops the piece)
    if (recipeParts_->placing) {
        recipeParts_->placing.reset();
        return true;
    }
    if (recipeParts_->live) {
        recipePartCommit(false);
        return true;
    }
    if (insertMeshKey_ == "recipe" && !insertType_.empty()) {
        stopInsert();
        return true;
    }
    closeRecipeParts();
    return true;
}

// One job at a time: first which recipe an old part is, then the newest values, then the outline Cut out will want. What waited for it follows.
void App::recipePartWorker() {
    State& s = *recipeParts_;
    if (ready(s.job)) {
        State::Made made = s.job.get();
        if (s.jobRaw && !s.cancel->load()) {
            if (made.mesh) s.made = std::move(made), s.error.clear();
            else if (made.use == s.use) s.made = {made.use, nullptr, nullptr, {}}, s.error = made.error;
        }
    }
    std::optional<PartRecipeUse> want;
    bool raw = false;
    if (s.fitting && !partRecipeReady(s.missing)) want = s.missing;
    else if (!s.use.id.empty() && s.made.use != s.use) want = s.use, raw = true;
    else if (s.view == State::View::Part && !s.fitting && !s.sculpted && !partRecipeReady(outlineOf(s.use))) want = outlineOf(s.use);
    if (want && !s.job.valid()) {
        s.jobUse = *want;
        s.jobRaw = raw;
        s.cancel = std::make_shared<std::atomic<bool>>(false);
        s.job = std::async(std::launch::async, [use = *want, raw, cancel = s.cancel] {
            State::Made made;
            made.use = use;
            made.mesh = buildPartRecipe(use, made.error, cancel.get());
            if (!raw || !made.mesh) return made;
            auto plain = std::make_shared<ExactPartMesh>();
            if (buildExactPart(partRecipeText(use), *plain, made.error, cancel.get()) == ExactPartFailure::None) made.raw = plain;
            else made.mesh = nullptr;
            return made;
        });
    } else if (want && (s.jobUse.id != want->id || (s.jobUse.outline && !want->outline))) {
        s.cancel->store(true); // (don't wait for this one)
    }
    if (s.job.valid()) redrawIn(0.016);

    if (s.live && s.released && partRecipeReady(s.use)) recipePartCommit(true);
    if (s.cutWaits && !s.live && partRecipeReady(outlineOf(s.use))) recipePartFinishMode(State::Cut);
    if (s.placing && partRecipeReady(s.use)) {
        const Args args = std::move(*s.placing);
        s.placing.reset();
        if (doc_.activePartInfo().id == s.placingOn) recipePartPlaceNow(args);
    }
}

void App::drawRecipePartsOverlay() {
    if (!recipeParts_) return;
    State& s = *recipeParts_;
    const ImGuiIO& io = ImGui::GetIO();
    if (s.clicked && !io.MouseDown[0]) {
        const int part = partIndex(doc_, s.clicked);
        s.clicked = 0;
        if (part >= 0 && distance(io.MousePos, s.clickedAt) < 5.0f * uiScale_) editRecipePart(part);
    }
    s.spotsOn = false;
    if (s.view == State::View::Closed) return;

    const FrameWork work{s};
    recipePartWorker();

    const CanvasRect cr = canvasRect();
    // A picture dragged onto the sculpt.
    if (recipePartDragged_) {
        mouseX_ = io.MousePos.x, mouseY_ = io.MousePos.y;
        if (!io.MouseDown[0]) {
            recipePartDragged_ = false;
            RayHit hit;
            doc_.syncBvh();
            if (cr.contains(mouseX_, mouseY_) && insertPick(mouseX_, mouseY_, hit, true)) {
                insertAt_ = hit.position, insertNormal_ = hit.normal;
                insertPx_ = 0.0f;
                recipePartPlace(withSymmetryArgs({{"x", double(hit.position.x)}, {"y", double(hit.position.y)}, {"z", double(hit.position.z)},
                                                  {"nx", double(hit.normal.x)}, {"ny", double(hit.normal.y)}, {"nz", double(hit.normal.z)}}));
            }
        }
    }

    const int index = partIndex(doc_, s.part);
    if (s.view == State::View::Part && index < 0) { // undone, or deleted in the list
        s.live = s.released = s.fitting = s.cutWaits = false;
        s.view = State::View::Library;
        s.part = s.result = 0;
    }
    if (s.view == State::View::Part && !s.live && !s.result) {
        if (doc_.activePart != index) s.view = State::View::Library, s.fitting = s.cutWaits = false; // another Part was picked in the list
        else if (doc_.activePartInfo().recipe != s.fitted || doc_.undo.undoCount() != s.fittedAt || // undo, redo, a move
                 (s.fitting && partRecipeReady(s.missing)))
            recipePartRefit();
    }

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (s.view == State::View::Part && !s.sculpted && !s.fitting && s.fit.mesh && !s.fit.places.empty() && index >= 0 && (!s.result || s.live)) {
        // The handles: beside the part, along the surface (Size, Turn) and out of it (Depth); never on top of each other.
        std::vector<glm::dmat4> places = s.fit.places;
        adjustPartPlaces(places, s.live ? s.scale : 1.0, s.live ? s.turn : 0.0, s.live ? s.depth : 0.0);
        const glm::dmat4 place = glm::dmat4(doc_.parts[size_t(index)].transform) * places.front();
        const glm::vec3 extent = partRecipeExtent(*s.fit.mesh);
        float top = 0.0f;
        for (const glm::vec3& p : s.fit.mesh->positions) top = std::max(top, p.y);
        const float half = std::max(extent.x, extent.z) * 0.5f;
        const auto screen = [&](const glm::vec3& p, ImVec2& out) { return gizmoProject(glm::vec3(place * glm::dvec4(glm::dvec3(p), 1.0)), out); };
        ImVec2 centre, side, front, up;
        if (screen({0, top * 0.5f, 0}, centre) && screen({half * 1.25f, 0, 0}, side) && screen({0, 0, half * 1.25f}, front) && screen({0, top, 0}, up)) {
            const float apart = 58.0f * uiScale_;
            const auto out = [&](ImVec2 p, ImVec2 fallback) {
                ImVec2 d(p.x - centre.x, p.y - centre.y);
                float l = std::hypot(d.x, d.y);
                if (l < 2.0f) d = fallback, l = 1.0f;
                const float to = std::max(l + 18.0f * uiScale_, apart);
                return ImVec2(centre.x + d.x / l * to, centre.y + d.y / l * to);
            };
            if (s.handle == State::Handle::None) {
                s.centre = centre;
                s.axis = ImVec2(up.x - centre.x, up.y - centre.y);
                const float unit = float(glm::length(glm::dvec3(place[1]))), rise = std::max(top * 0.5f * unit, 1e-9f);
                s.unitsPerPx = rise / std::max(std::hypot(s.axis.x, s.axis.y), 1.0f);
            }
            s.spots[0] = out(side, ImVec2(1, 0));
            s.spots[1] = out(front, ImVec2(0, 1));
            s.spots[2] = out(up, ImVec2(0, -1));
            for (int i = 1; i < 3; ++i)
                for (int k = 0; k < i; ++k)
                    if (distance(s.spots[i], s.spots[k]) < 44.0f * uiScale_) // (seen from a side: the other way round)
                        s.spots[i] = ImVec2(2.0f * centre.x - s.spots[i].x, 2.0f * centre.y - s.spots[i].y);
            s.spotsOn = true;
            if (s.handle != State::Handle::None && drag_ == Drag::RecipePart) {
                const ImVec2 mouse(mouseX_, mouseY_), c = s.centre;
                if (distance(mouse, s.press) > 2.0f * uiScale_ || s.live) {
                    recipePartLive();
                    if (s.handle == State::Handle::Size) {
                        s.scale = std::clamp(double(distance(mouse, c)) / std::max(double(distance(s.press, c)), 1.0), 0.05, 20.0);
                    } else if (s.handle == State::Handle::Turn) {
                        const double by = std::atan2(mouse.y - c.y, mouse.x - c.x) - std::atan2(s.press.y - c.y, s.press.x - c.x);
                        const glm::vec3 axis = glm::normalize(glm::vec3(place[1]));
                        s.turn = glm::degrees(by) * (glm::dot(axis, camera_.forward()) < 0.0f ? -1.0 : 1.0);
                    } else {
                        const float l = std::hypot(s.axis.x, s.axis.y);
                        const ImVec2 dir = l > 6.0f * uiScale_ ? ImVec2(s.axis.x / l, s.axis.y / l) : ImVec2(0, -1); // (looking straight down: up is out)
                        const float px = (mouse.x - s.press.x) * dir.x + (mouse.y - s.press.y) * dir.y;
                        const float perPx = l > 6.0f * uiScale_ ? s.unitsPerPx : s.unitsPerPx * l / (40.0f * uiScale_);
                        const float unit = std::max(glm::length(glm::vec3(doc_.parts[size_t(index)].transform[1])), 1e-9f);
                        s.depth = double(px * perPx / unit);
                    }
                    recipePartLive();
                }
            }
            static const char* const kNames[] = {"Size", "Turn", "Depth"};
            static const char* const kIcons[] = {ICON_LC_MOVE_DIAGONAL, ICON_LC_ROTATE_CW, ICON_LC_MOVE_VERTICAL};
            for (int i = 0; i < 3; ++i) {
                const bool held = int(s.handle) == i + 1;
                const bool hot = held || (s.handle == State::Handle::None && !io.WantCaptureMouse && distance(io.MousePos, s.spots[i]) < 22.0f * uiScale_);
                const ImVec2 p = s.spots[i];
                dl->AddLine(centre, p, theme::u32(theme::accent, 0.5f), 1.5f * uiScale_);
                dl->AddCircleFilled(p, 15.0f * uiScale_, hot ? theme::u32(theme::accent) : IM_COL32(28, 26, 28, 235), 32);
                dl->AddCircle(p, 15.0f * uiScale_, theme::u32(theme::accent), 32, 1.5f * uiScale_);
                const ImVec2 icon = ImGui::CalcTextSize(kIcons[i]);
                dl->AddText(ImVec2(p.x - icon.x * 0.5f, p.y - icon.y * 0.5f), hot ? IM_COL32(20, 18, 20, 255) : IM_COL32_WHITE, kIcons[i]);
                const char* name = tr(kNames[i]);
                const ImVec2 size = ImGui::CalcTextSize(name);
                const ImVec2 text(p.x - size.x * 0.5f, p.y + 18.0f * uiScale_);
                dl->AddText(ImVec2(text.x + 1, text.y + 1), IM_COL32(0, 0, 0, 200), name);
                dl->AddText(text, IM_COL32_WHITE, name);
                ImGui::LogText("%s\n", name);
            }
        }
    }
    if (s.live && s.handle == State::Handle::None) recipePartLive(); // a slider: the worker's newest shape

    // One line that says what a click does.
    const bool placing = insertMeshKey_ == "recipe" && !insertType_.empty();
    std::string line;
    if (!s.error.empty()) line = s.error;
    else if ((placing && !s.made.raw) || s.placing || s.fitting || s.cutWaits) line = tr("Getting the part ready...");
    else if (s.view == State::View::Part && s.result && !placing) return; // (joined or cut out: no handles)
    else if (s.view == State::View::Part && !s.result && placing) line = tr("Drag a handle to change it. Click the sculpt to place another.");
    else if (s.view == State::View::Part && !s.result) line = tr("Drag a handle to change it.");
    else if (placing) line = tr("Click the sculpt to place it. Press and drag to size it.");
    else line = tr("Pick a part, then click the sculpt.");
    // Below the History strip when that is along the top, and below the other hints; the Solo chip measures "##hint." windows and goes under it.
    const CanvasRect whole = wholeCanvasRect();
    float top = std::max(cr.y, whole.y + timelineTopInset_) + 14.0f * uiScale_;
    for (const ImGuiWindow* w : ImGui::GetCurrentContext()->Windows)
        if ((w->Active || w->WasActive) && !w->Hidden && std::strncmp(w->Name, "##hint.", 7) == 0 && std::strcmp(w->Name, "##hint.recipe_parts") != 0 &&
            w->Pos.y < whole.y + 0.5f * whole.h)
            top = std::max(top, w->Pos.y + w->Size.y + 6.0f * uiScale_);
    ImGui::SetNextWindowPos(ImVec2(cr.x + cr.w * 0.5f, top), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.88f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * uiScale_, 7.0f * uiScale_));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    if (ImGui::Begin("##hint.recipe_parts", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs))
        ImGui::TextUnformatted(line.c_str());
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void App::drawRecipePartsPanel() {
    State& s = *recipeParts_;
    const float ui = uiScale_, width = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
    const bool library = s.view == State::View::Library;
    const bool settling = s.released || s.cutWaits; // the worker is at the last change: a moment
    ImGui::PushID("recipeparts");
    ImGui::BeginDisabled(settling);
    const bool back = ImGui::Button((std::string(ICON_LC_CHEVRON_LEFT " ") + (library ? tr("Parts") : tr("All parts")) + "###back").c_str());
    ImGui::EndDisabled();
    if (back) {
        if (library) {
            closeRecipeParts();
            ImGui::PopID();
            return;
        }
        recipePartCommit(true);
        stopInsert();
        s.view = State::View::Library;
        s.fitting = false;
        s.part = s.result = 0;
        ImGui::PopID();
        return;
    }
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    if (fontBold_) ImGui::PushFont(fontBold_);
    ImGui::TextUnformatted(library ? kExactPartsName : sayName(s.use));
    if (fontBold_) ImGui::PopFont();

    if (library) {
        ImGui::SetNextItemWidth(width);
        ImGui::InputTextWithHint("##search", (std::string(ICON_LC_SEARCH "  ") + tr("Search: bolt, vent, pipe...")).c_str(), s.search, sizeof s.search);
        const std::string want = lower(s.search);
        const int columns = std::max(2, int((width + gap) / (84.0f * ui + gap)));
        const float tile = std::floor((width - gap * float(columns - 1)) / float(columns));
        int shown = 0;
        for (size_t i = 0; i < partRecipes().size(); ++i) {
            const PartRecipe& r = partRecipes()[i];
            const std::string name = tr(r.name);
            if (!want.empty() && lower(name + " " + r.name + " " + r.words).find(want) == std::string::npos) continue;
            if (shown++ % columns) ImGui::SameLine();
            const bool chosen = insertMeshKey_ == "recipe" && !insertType_.empty() && s.use.id == r.id;
            if (AssetTile(r.id, picture(s, i), ICON_LC_NUT, name, tile, chosen, nullptr, false, 2)) recipePartChosen(int(i));
            if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 6.0f * ui) && !recipePartDragged_) { // onto the sculpt
                recipePartChosen(int(i));
                recipePartDragged_ = true;
            }
        }
        if (!shown) ImGui::TextWrapped("%s", tr("Nothing by that name. Try another word."));
    } else if (const PartRecipe* r = findPartRecipe(s.use.id)) {
        if (s.sculpted) {
            ImGui::TextWrapped("%s", tr("This part was sculpted on, so its sliders are off. Undo brings them back."));
        } else {
            const auto slider = [&](const PartMeasure& m) {
                float v = partMeasure(s.use, m);
                const std::string format = std::string(tr(m.label)) + (m.step >= 1.0f ? "  %.0f" : "  %.1f") + (*m.unit ? std::string(" ") + m.unit : std::string());
                ImGui::SetNextItemWidth(width);
                if (ui::SliderInside((std::string("##") + m.id).c_str(), &v, m.min, m.max, format.c_str(), ImGuiSliderFlags_AlwaysClamp)) {
                    s.released = false;
                    recipePartLive(); // (first: it starts from the part as it is)
                    s.use.values[m.id] = m.min + std::round((v - m.min) / m.step) * m.step;
                    s.use.values[m.id] = partMeasure(s.use, m);
                    recipePartLive();
                }
                if (ImGui::IsItemDeactivated()) recipePartLetGo();
            };
            ImGui::BeginDisabled(s.fitting);
            bool more = false;
            for (const PartMeasure& m : r->measures)
                if (m.more) more = true;
                else slider(m);
            if (more && ImGui::TreeNodeEx(tr("More"), ImGuiTreeNodeFlags_NoTreePushOnOpen))
                for (const PartMeasure& m : r->measures)
                    if (m.more) slider(m);
            ImGui::EndDisabled();
        }
        ImGui::Dummy(ImVec2(0, 4.0f * ui));
        if (partIndex(doc_, s.host) >= 0) {
            static const char* const kModes[] = {"Keep as Part", "Join", "Cut out"};
            const float third = std::floor((width - gap * 2.0f) / 3.0f);
            for (int i = 0; i < 3; ++i) {
                if (i) ImGui::SameLine();
                const bool off = s.fitting || settling || (i == State::Cut && !s.sculpted && !partRecipeReady(outlineOf(s.use)));
                ImGui::BeginDisabled(off);
                if (AssetTile(kModes[i], picture(s, partRecipes().size() + size_t(i)), ICON_LC_NUT, tr(kModes[i]), third, int(s.mode) == i, nullptr, false, 2))
                    recipePartFinishMode(i);
                ImGui::EndDisabled();
                if (off) // (the picture doesn't dim by itself)
                    ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_WindowBg, 0.6f));
            }
        }
        ImGui::Dummy(ImVec2(0, 4.0f * ui));
        ImGui::BeginDisabled(settling);
        const bool done = ui::AccentButton((std::string(tr("Done")) + "###done").c_str(), ImVec2(width, 0));
        ImGui::EndDisabled();
        if (done) {
            closeRecipeParts();
            ImGui::PopID();
            return;
        }
        ImGui::BeginDisabled(settling || s.fitting);
        const bool remove = ImGui::Button((std::string(tr("Remove this part")) + "###remove").c_str(), ImVec2(width, 0));
        ImGui::EndDisabled();
        if (remove) {
            recipePartCommit(false);
            recipePartFinishMode(State::Keep);
            if (const int i = partIndex(doc_, s.part); i >= 0 && !s.result) {
                const uint32_t host = s.host;
                runCommand("part_delete", {{"index", double(i)}});
                if (const int h = partIndex(doc_, host); h >= 0 && h != doc_.activePart) runCommand("part_select", {{"index", double(h)}});
                s.view = State::View::Library;
                s.part = 0;
            }
        }
    }
    AssetTileHoverGlow(false); // (the tile lifts a little; the big picture would cover the names beside it)
    ImGui::Dummy(ImVec2(0, 6.0f * ui));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", kExactPartsCredit);
    ImGui::PopStyleColor();
    // (without its https://)
    if (ImGui::TextLink(kExactPartsCreditUrl + 8) && !dialogs::openUrl(kExactPartsCreditUrl)) status_ = kExactPartsCreditUrl;
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", kExactPartsCreditNote);
    ImGui::PopStyleColor();
    ImGui::PopID();
}

} // namespace sf
