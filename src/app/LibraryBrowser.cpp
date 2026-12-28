// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/Theme.h"
#include "app/NativeDialog.h"
#include "app/LibraryBrowser.h"
#include "app/ShellGeometry.h"

#include "app/App.h"
#include "app/Pickers.h"
#include "app/SearchAliases.h"
#include "app/Ui.h"
#include "app/I18n.h"
#include "core/HelpSearch.h"
#include "core/DataDir.h"
#include "core/ListSort.h"
#include "core/LitSphere.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/GnmHead.h"
#include "core/StarterMeshes.h"
#include "core/Mannequins.h"
#include "render/GL.h"

#include <IconsLucide.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>

namespace sf {

namespace {

// The sub-folder of the Lit Spheres folder a Material tile is in ("" for others): a heading in the strip (#124).
std::string materialGroup(const App& app, const AssetEntry& e) {
    return e.kind == AssetKind::Material ? materialListGroup(app, e.index) : std::string(); // Favourites, a family, or a folder of yours
}

namespace fs = std::filesystem;

constexpr const char* kStarterFolder = "Starter meshes"; // the Tool tab's folder of core/StarterMeshes.h
constexpr const char* kMannequinFolder = "Mannequins";   // ... and of core/Mannequins.h
constexpr float kLabel = shell::kLibraryLabel;   // label under it
constexpr float kGap = 8.0f;                     // between tiles
constexpr float kHeader = shell::kLibraryHeader; // tab row
ImU32 kAccent() { return theme::ink(IM_COL32(240, 136, 46, 255)); } // (white in Monochrome)
constexpr ImU32 kStripBg = IM_COL32(20, 20, 22, 250); // #141416 at 98%
constexpr ImU32 kHeaderLine = IM_COL32(46, 46, 50, 255);

fs::path fsPath(const std::string& p) { return fs::path(std::u8string(p.begin(), p.end())); }
std::string utf8(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}
std::string lower(std::string s) {
    for (auto& c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
bool isUnder(const std::string& path, const std::string& root) {
    if (root.empty() || path.size() < root.size() || path.compare(0, root.size(), root) != 0) return false;
    return path.size() == root.size() || path[root.size()] == '/' || path[root.size()] == '\\';
}

const char* glyphFor(AssetKind k) {
    switch (k) {
    case AssetKind::Folder:
        return ICON_LC_FOLDER;
    case AssetKind::Up:
        return ICON_LC_FOLDER_UP;
    case AssetKind::Project:
    case AssetKind::Mesh:
    case AssetKind::Primitive:
        return ICON_LC_BOX;
    case AssetKind::BrushType:
    case AssetKind::Recipe:
    case AssetKind::BrushFile:
        return ICON_LC_BRUSH;
    case AssetKind::Alpha:
    case AssetKind::AlphaFile:
        return ICON_LC_CIRCLE_DASHED;
    case AssetKind::Material:
        return ICON_LC_SUN;
    case AssetKind::Image:
        return ICON_LC_IMAGE;
    case AssetKind::Splat:
        return ICON_LC_SPARKLES;
    case AssetKind::Vdm:
        return ICON_LC_STAMP;
    }
    return ICON_LC_BOX;
}

std::string sizeText(uint64_t bytes) {
    char buf[32];
    if (bytes >= 1024ull * 1024ull)
        std::snprintf(buf, sizeof buf, "%.1f MB", double(bytes) / (1024.0 * 1024.0));
    else
        std::snprintf(buf, sizeof buf, "%.0f KB", std::max(1.0, double(bytes) / 1024.0));
    return buf;
}
std::string dateText(int64_t t) {
    const std::time_t tt = std::time_t(t);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &tt);
#else
    localtime_r(&tt, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", &tm);
    return buf;
}

const std::string& builtinAlphaName(int i) {
    const auto& all = BrushAlpha::libraryNames(); // Round, Square, Noise, the patterns and the catalogue
    return all[size_t(std::clamp(i, 0, int(all.size()) - 1))];
}

void SDLCALL onFolderChosen(void* userdata, const char* const* files, int) {
    wakeMainLoop(); // a file dialog answered (maybe on another thread): redraw now
    if (files && files[0]) static_cast<LibraryBrowser*>(userdata)->folderChosen(files[0]);
}

} // namespace

float LibraryBrowser::height(const UiLayout& layout, float scale) { return libraryStripHeight(layout.libraryRows, layout.libraryTile) * scale; }

void LibraryBrowser::show(LibraryTab tab) {
    open_ = true;
    if (place_.tab != tab || !place_.folder.empty()) {
        back_.push_back(place_);
        forward_.clear();
        place_ = {tab, ""};
        scrollTo_ = 0.0f;
    }
}

void LibraryBrowser::showFolder(LibraryTab tab, const std::string& folder) {
    open_ = true;
    Place to{tab, folder};
    if (to == place_) return;
    back_.push_back(place_);
    forward_.clear();
    place_ = std::move(to);
    filter_[0] = 0;
    scrollTo_ = 0.0f;
}

void LibraryBrowser::folderChosen(const std::string& path) {
    std::lock_guard lock(folderMutex_);
    chosenFolder_ = path;
}

void LibraryBrowser::navigate(App&, Place to) {
    if (to == place_) return;
    back_.push_back(place_);
    if (back_.size() > 64) back_.erase(back_.begin());
    forward_.clear();
    place_ = std::move(to);
    filter_[0] = 0;
    selected_.clear();
    placeable_ = {};
    scrollTo_ = 0.0f;
}

// ---------------------------------------------------------------------------
// What a tab shows
// ---------------------------------------------------------------------------

void LibraryBrowser::rootEntries(App& app, std::vector<AssetEntry>& out) {
    const LibraryTab tab = place_.tab;
    const LibraryRoots& roots = app.library_;
    auto folderTile = [&](const std::string& name, const std::string& path) {
        AssetEntry e;
        e.kind = AssetKind::Folder;
        e.name = name;
        e.path = path;
        out.push_back(std::move(e));
    };
    auto scan = [&](const std::string& dir, bool newestFirst) -> std::vector<AssetEntry> {
        if (dir.empty()) return {};
        const auto* list = app.libraryScanner_.get(
            dir, libraryTabId(tab), [tab](const std::string& p) { return fileKindForTab(tab, p); }, newestFirst);
        std::vector<AssetEntry> files;
        if (list)
            for (const auto& e : *list)
                if (e.kind != AssetKind::Folder) files.push_back(e);
        return files;
    };
    const std::string userDir =
        roots.user.empty() || !*libraryTabFolder(tab) ? std::string() : roots.user + "/" + libraryTabFolder(tab);
    const std::string builtinDir = roots.builtin.empty() ? std::string() : roots.builtin + "/demo";
    // The Built-in and User folders, and folders the artist added.
    const bool folders = tab == LibraryTab::Project || tab == LibraryTab::Tool || tab == LibraryTab::Alpha ||
                         tab == LibraryTab::Image || tab == LibraryTab::Splats || tab == LibraryTab::Brush;
    if (folders) {
        const bool builtinHasFiles = !builtinDir.empty() && (tab == LibraryTab::Tool || tab == LibraryTab::Image);
        if (builtinHasFiles) folderTile("Built-in", builtinDir);
        if (tab == LibraryTab::Tool && !roots.starter.empty()) folderTile(kStarterFolder, roots.starter);
        if (tab == LibraryTab::Tool && !roots.mannequins.empty()) folderTile(kMannequinFolder, roots.mannequins);
        if (!userDir.empty()) folderTile("User", userDir);
        for (const std::string& r : extraRoots_)
            folderTile(utf8(fsPath(r).filename()), r);
    }
    switch (tab) {
    case LibraryTab::Project: {
        std::vector<AssetEntry> files = scan(userDir, true);
        for (const std::string& p : app.recentFiles_)
            if (isProjectFile(p) &&
                std::none_of(files.begin(), files.end(), [&](const AssetEntry& e) { return samePath(e.path, p); })) {
                AssetEntry e;
                e.kind = AssetKind::Project;
                e.name = utf8(fsPath(p).stem());
                e.path = p;
                files.push_back(std::move(e));
            }
        out.insert(out.end(), files.begin(), files.end());
        break;
    }
    case LibraryTab::Tool: {
        for (int i = 0; i < int(Primitive::Count); ++i) {
            AssetEntry e;
            e.kind = AssetKind::Primitive;
            e.index = i;
            e.name = primitiveName(Primitive(i));
            out.push_back(std::move(e));
        }
        const auto files = scan(userDir, false);
        out.insert(out.end(), files.begin(), files.end());
        break;
    }
    case LibraryTab::Brush:
        for (const BrushItem& b : PickerUi::brushItems(app, true)) {
            AssetEntry e;
            e.name = b.name;
            e.path = b.path;
            switch (b.kind) {
            case BrushItem::Kind::Type:
                e.kind = AssetKind::BrushType, e.index = b.index;
                break;
            case BrushItem::Kind::Paint:
                e.kind = AssetKind::BrushType, e.index = kPaintBrush;
                break;
            case BrushItem::Kind::Recipe:
                e.kind = AssetKind::Recipe, e.index = b.index;
                break;
            case BrushItem::Kind::File:
                e.kind = AssetKind::BrushFile;
                break;
            case BrushItem::Kind::Insert:
            case BrushItem::Kind::Guides: // a tool, not a brush file: only in the pickers
            case BrushItem::Kind::FaceGroup:
                continue;
            }
            out.push_back(std::move(e));
        }
        // Vector displacement brushes: the built-ins (#43: thumbnails here too), then the library's.
        for (const auto& v : app.doc_.vdms) {
            AssetEntry e;
            e.kind = AssetKind::Vdm;
            e.name = v->name;
            e.path = v->path;
            out.push_back(std::move(e));
        }
        break;
    case LibraryTab::Alpha: {
        // Favourites (the Alpha list's) first, then every built-in family by family.
        const auto& names = BrushAlpha::libraryNames();
        const auto& favourites = app.uiPrefs_.favouriteAlphas;
        for (const bool starred : {true, false})
            for (int i = 0; i < int(names.size()); ++i) {
                if (starred != (std::find(favourites.begin(), favourites.end(), names[size_t(i)]) != favourites.end())) continue;
                AssetEntry e;
                e.kind = AssetKind::Alpha;
                e.index = i;
                e.name = names[size_t(i)];
                out.push_back(std::move(e));
            }
        const auto files = scan(userDir, false);
        out.insert(out.end(), files.begin(), files.end());
        for (const PackContentItem& it : app.packAlphas()) { // the enabled packs' alphas, tagged with the pack
            AssetEntry e;
            e.kind = AssetKind::AlphaFile;
            e.name = it.label();
            e.path = it.file;
            out.push_back(std::move(e));
        }
        break;
    }
    case LibraryTab::Material:
        app.materialListShown(); // just opened: images added to the Lit Spheres folder since show up
        for (int k = 0; k <= litsphereCount(); ++k) { // the Lit Spheres (the default first), then Studio
            const int i = k < litsphereCount() ? litsphereInListOrder(k) : -1;
            if (i >= 0 && !isLitSphereListed(i)) continue; // removed
            AssetEntry e;
            e.kind = AssetKind::Material;
            e.index = i;
            e.name = i < 0 ? "Studio" : litsphereName(i);
            out.push_back(std::move(e));
        }
        { // grouped like the pickers (#124): ungrouped first, then each sub-folder of the Lit Spheres folder
            std::stable_sort(out.begin(), out.end(), [&](const AssetEntry& a, const AssetEntry& b) {
                const auto rank = [&](const AssetEntry& e) { return materialListGroupRank(app, materialGroup(app, e)); };
                return rank(a) < rank(b);
            });
        }
        break;
    case LibraryTab::Image:
    case LibraryTab::Splats: {
        const auto files = scan(userDir, false);
        out.insert(out.end(), files.begin(), files.end());
        break;
    }
    case LibraryTab::QuickSave: {
        // Autosave first (it is the newest by nature), then snapshots newest first.
        if (!app.prefDir_.empty()) {
            const std::string autosave = app.prefDir_ + "autosave.sfproj";
            std::error_code ec;
            if (fs::is_regular_file(fsPath(autosave), ec)) {
                AssetEntry e;
                e.kind = AssetKind::Project;
                e.name = "Autosave";
                e.path = autosave;
                e.mtime = modifiedTime(autosave);
                out.push_back(std::move(e));
            }
        }
        if (!app.prefDir_.empty()) { // the autosaves a crashed session left, when a later session went on without restoring them
            for (const auto& [file, label] : {std::pair{"autosave.unanswered.sfproj", "Unrestored autosave"}, // (Welcome back's)
                                             std::pair{"autosave.prev.sfproj", "Autosave (previous session)"}}) {
                const std::string kept = app.prefDir_ + file;
                std::error_code ec;
                if (!fs::is_regular_file(fsPath(kept), ec)) continue;
                AssetEntry e;
                e.kind = AssetKind::Project;
                e.name = label;
                e.path = kept;
                e.mtime = modifiedTime(kept);
                out.push_back(std::move(e));
            }
        }
        std::vector<AssetEntry> saves = scan(userDir, true);
        // The other app's too (a beta beside the stable app): each keeps its own, and nobody should think one is lost.
        const size_t own = saves.size();
        const std::string other = userDir.empty() ? std::string() : roots.user + "/" + otherSnapshotFolder();
        if (std::error_code ec; !other.empty() && fs::is_directory(fsPath(other), ec))
            for (AssetEntry e : scan(other, true)) {
                e.name += otherSnapshotNote();
                saves.push_back(std::move(e));
            }
        if (saves.size() > own) std::stable_sort(saves.begin(), saves.end(), [](const AssetEntry& a, const AssetEntry& b) { return a.mtime > b.mtime; });
        // "QuickSave 2026-10-21 23-15-04" reads better as its time: "Oct 21  23:15:04".
        for (AssetEntry e : saves) {
            if ((e.name.rfind("Snapshot ", 0) == 0 || e.name.rfind("QuickSave ", 0) == 0) && e.mtime) { // (older ones: QuickSave)
                const std::time_t t = std::time_t(e.mtime);
                std::tm tm{};
#if defined(_WIN32)
                localtime_s(&tm, &t);
#else
                localtime_r(&t, &tm);
#endif
                char buf[32];
                std::strftime(buf, sizeof buf, "%b %d  %H:%M:%S", &tm);
                const std::string note = otherSnapshotNote();
                e.name = buf + (e.name.ends_with(note) ? note : std::string());
            }
            out.push_back(std::move(e));
        }
        break;
    }
    case LibraryTab::Recent:
        for (const std::string& p : app.recentFiles_) {
            AssetEntry e;
            e.kind = fileKindForTab(LibraryTab::Recent, p);
            if (e.kind == AssetKind::Folder) continue;
            e.name = utf8(fsPath(p).filename());
            e.path = p;
            out.push_back(std::move(e));
        }
        break;
    default:
        break;
    }
}

std::vector<AssetEntry> LibraryBrowser::entries(App& app) {
    std::vector<AssetEntry> out;
    if (place_.folder.empty()) {
        rootEntries(app, out);
    } else {
        AssetEntry up;
        up.kind = AssetKind::Up;
        up.name = "..";
        out.push_back(up);
        const LibraryTab tab = place_.tab;
        if (place_.folder == app.library_.starter) {
            // The Parametric Head first (core/GnmHead.h), then the set's order (heads first), named as the set names them.
            AssetEntry h;
            h.kind = AssetKind::Project;
            h.name = "Parametric Head";
            h.path = utf8(fsPath(place_.folder) / (std::string(kGnmHeadStarterId) + kProjectExtension));
            out.push_back(std::move(h));
            for (const StarterMesh& m : starterMeshes()) {
                AssetEntry e;
                e.kind = AssetKind::Project;
                e.name = m.name;
                e.path = utf8(fsPath(place_.folder) / (std::string(m.id) + kProjectExtension));
                out.push_back(std::move(e));
            }
        } else if (place_.folder == app.library_.mannequins) {
            // The figures in their order (bodies first), their files written on the first visit (the thumbnails).
            app.ensureMannequinFiles();
            for (const MannequinFigure& f : mannequinFigures()) {
                AssetEntry e;
                e.kind = AssetKind::Project;
                e.name = f.name;
                e.path = mannequinFilePath(place_.folder, f);
                out.push_back(std::move(e));
            }
        } else if (const auto* list = app.libraryScanner_.get(
                place_.folder, libraryTabId(tab), [tab](const std::string& p) { return fileKindForTab(tab, p); },
                tab == LibraryTab::QuickSave || tab == LibraryTab::Project))
            out.insert(out.end(), list->begin(), list->end());
        // Files in the chosen order (A-Z by default, or the newest first; folders stay first, A-Z). QuickSaves are
        // always newest first: their names are their times.
        if (tab != LibraryTab::QuickSave && place_.folder != app.library_.starter && place_.folder != app.library_.mannequins) {
            const bool recent = listSortFromId(app.uiPrefs_.librarySort) == ListSort::Recent;
            const auto files = std::stable_partition(out.begin(), out.end(), [](const AssetEntry& e) {
                return e.kind == AssetKind::Up || e.kind == AssetKind::Folder;
            });
            std::stable_sort(files, out.end(), [recent](const AssetEntry& a, const AssetEntry& b) {
                if (recent && a.mtime != b.mtime) return a.mtime > b.mtime;
                return naturalLess(a.name, b.name);
            });
        }
    }
    if (filter_[0]) {
        const std::string f = lower(filter_);
        // A Lit Sphere also answers to its plain words (SearchAliases.h: "material capture", "material image").
        std::string litsphereWords = "lit sphere";
        for (const std::string& w : searchAliasesIn("Lit Sphere")) litsphereWords += ", " + lower(w);
        const std::string needle = helpsearch::lowerUtf8(filter_);
        out.erase(std::remove_if(out.begin(), out.end(),
                                 [&](const AssetEntry& e) {
                                     if (e.kind == AssetKind::Up || lower(e.name).find(f) != std::string::npos) return false;
                                     // A built-in alpha also answers to its family ("scales", "skin").
                                     if (e.kind == AssetKind::Alpha && (BrushAlpha::library()[size_t(e.index)].lowerFamily.find(f) != std::string::npos ||
                                                                        BrushAlpha::library()[size_t(e.index)].words.find(f) != std::string::npos))
                                         return false;
                                     return !(e.kind == AssetKind::Material && e.index >= 0 &&
                                              (litsphereWords.find(f) != std::string::npos || materialMatches(e.index, e.name, needle)));
                                 }),
                  out.end());
    }
    return out;
}

namespace {
bool isActiveBrushType(const App& app, int index) {
    BrushItem b;
    b.kind = index == kPaintBrush ? BrushItem::Kind::Paint : BrushItem::Kind::Type;
    b.index = index;
    return PickerUi::isActive(app, b);
}
} // namespace

ImTextureID LibraryBrowser::thumbnail(App& app, const AssetEntry& e) {
    ThumbnailCache& t = app.thumbs_;
    switch (e.kind) {
    case AssetKind::Project:
    case AssetKind::Mesh:
    case AssetKind::Image:
    case AssetKind::AlphaFile:
        return t.file(e.path);
    case AssetKind::Primitive:
        return t.primitive(e.index);
    case AssetKind::BrushType:
        return app.brushThumbnail(e.index);
    case AssetKind::Recipe:
        return e.index >= 0 && e.index < int(app.doc_.brushes.size()) ? app.recipeThumbnail(app.doc_.brushes[size_t(e.index)])
                                                                      : ImTextureID(0);
    case AssetKind::Alpha:
        return t.namedAlpha(builtinAlphaName(e.index));
    case AssetKind::Material:
        return t.material(e.index);
    case AssetKind::Vdm: {
        const int i = findVdm(app.doc_, e.name);
        return i >= 0 ? t.vdm(app.doc_.vdms[size_t(i)]) : ImTextureID(0);
    }
    default:
        return ImTextureID(0);
    }
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

// Kinds a single click applies (nothing to lose); the rest open, replace or navigate on a double-click.
static bool appliesOnClick(AssetKind k) {
    return k == AssetKind::BrushType || k == AssetKind::Recipe || k == AssetKind::BrushFile || k == AssetKind::Vdm ||
           k == AssetKind::Alpha || k == AssetKind::AlphaFile || k == AssetKind::Material;
}

void LibraryBrowser::activate(App& app, const AssetEntry& e, bool append) {
    switch (e.kind) {
    case AssetKind::Up: {
        const std::string parent = utf8(fsPath(place_.folder).parent_path());
        // Leaving the folder a tab started in goes back to the tab's root.
        const LibraryRoots& r = app.library_;
        const std::string tabUser = r.user.empty() ? std::string() : r.user + "/" + libraryTabFolder(place_.tab);
        const bool atTop = place_.folder == tabUser || place_.folder == r.builtin + "/demo" || place_.folder == r.starter ||
                           (!r.mannequins.empty() && place_.folder == r.mannequins) ||
                           std::find(extraRoots_.begin(), extraRoots_.end(), place_.folder) != extraRoots_.end();
        navigate(app, {place_.tab, atTop ? std::string() : parent});
        return;
    }
    case AssetKind::Folder:
        navigate(app, {place_.tab, e.path});
        return;
    case AssetKind::Primitive: {
        if (append) {
            app.runCommand("part_append", {{"type", lower(primitiveName(Primitive(e.index)))}});
            return;
        }
        const Primitive p = Primitive(e.index);
        app.confirmDiscard([&app, p] {
            if (p == Primitive::Sphere)
                app.runCommand("new_sphere");
            else if (p == Primitive::Plane)
                app.runCommand("new_plane");
            else {
                app.runCommand("new_cube");
                if (app.lastCommandOk_) app.frameView(app.sceneBounds());
            }
        });
        return;
    }
    case AssetKind::Project:
    case AssetKind::Mesh:
        if (const MannequinFigure* f = mannequinForPath(app.library_.mannequins, e.path)) {
            // A mannequin is always added beside the scene, as a Forge Sphere Part to pose (nothing to lose).
            std::string id = std::string("mannequin.") + f->id; // "mannequin.body_neutral" (PanelMannequins.cpp)
            std::replace(id.begin(), id.end(), '-', '_');
            if (const Action* a = app.actions_.find(id); a && a->run) a->run();
            return;
        }
        if (isGnmHeadStarterFile(app.library_.starter, e.path) && !append) { // shaped with sliders first
            if (const Action* a = app.actions_.find("head.new"); a && a->run) a->run();
            return;
        }
        if (const StarterMesh* m = starterMeshForPath(app.library_.starter, e.path); m && !append) {
            const std::string id = m->id;
            app.confirmDiscard([&app, id] { app.runCommand("new_starter_mesh", {{"name", id}}); });
            return;
        }
        if (append)
            app.appendModelFile(e.path);
        else
            app.openPathConfirmed(e.path);
        return;
    case AssetKind::BrushType: {
        BrushItem b;
        b.kind = e.index == kPaintBrush ? BrushItem::Kind::Paint : BrushItem::Kind::Type;
        b.index = e.index;
        b.name = e.name;
        PickerUi::select(app, b);
        return;
    }
    case AssetKind::Recipe: {
        BrushItem b;
        b.kind = BrushItem::Kind::Recipe;
        b.index = e.index;
        b.name = e.name;
        PickerUi::select(app, b);
        return;
    }
    case AssetKind::BrushFile:
        app.runCommand("brush_load", {{"path", e.path}});
        return;
    case AssetKind::Vdm: // the VDM brush with this map (Detail Clone keeps the brush, swapping its map)
        app.runCommand("vdm_set", {{"name", e.name}});
        return;
    case AssetKind::Alpha:
        app.runCommand("brush_set_alpha", {{"name", builtinAlphaName(e.index)}});
        return;
    case AssetKind::AlphaFile:
        app.runCommand("brush_set_alpha", {{"path", e.path}, {"invert", app.alphaInvert_}});
        return;
    case AssetKind::Material:
        app.runCommand("set_material", {{"name", std::string(e.index < 0 ? "studio" : litsphereName(e.index))}});
        return;
    case AssetKind::Image:
        imageMenu_ = e.path;
        return; // what to do with it: a small menu
    case AssetKind::Splat:
        app.runCommand("open", {{"path", e.path}});
        return;
    }
}

void LibraryBrowser::contextMenu(App& app, const AssetEntry& e) {
    if (e.kind == AssetKind::Material && isCustomLitSphere(e.index)) { // as in the pickers (#124)
        litsphereMenu(app, e.index);
        return;
    }
    if (e.kind == AssetKind::Material && e.index >= 0) { // a built-in look: the star
        ImGui::TextDisabled("%s", e.name.c_str());
        ImGui::Separator();
        materialFavouriteItem(app, e.index);
        return;
    }
    ImGui::TextDisabled("%s", e.name.c_str());
    ImGui::Separator();
    const bool mesh = e.kind == AssetKind::Mesh || e.kind == AssetKind::Project || e.kind == AssetKind::Primitive;
    if (ImGui::MenuItem(tr(e.kind == AssetKind::Folder || e.kind == AssetKind::Up ? "Open folder" : "Open")))
        activate(app, e, false);
    if (app.canPlaceFromLibrary(e) && ImGui::MenuItem(tr("Place on model"), "Shift+double-click")) app.armInsertFromLibrary(e);
    if (mesh && ImGui::MenuItem(tr("Append as Part"))) activate(app, e, true);
    if (e.kind == AssetKind::Image) {
        if (ai::aiEnabled() && ImGui::MenuItem(tr("Generate 3D..."))) app.openPath(e.path);
        if (ImGui::MenuItem(tr("Relief from image")))
            app.confirmDiscard([&app, p = e.path] { app.runCommand("image_relief", {{"path", p}}); });
        if (ImGui::MenuItem(tr("Inflate image")))
            app.confirmDiscard([&app, p = e.path] { app.runCommand("image_inflate", {{"path", p}}); });
        if (ImGui::MenuItem(tr("Project onto model"))) app.runCommand("image_project", {{"path", e.path}});
        if (ImGui::MenuItem(tr("Use as alpha")))
            app.runCommand("brush_set_alpha", {{"path", e.path}, {"invert", app.alphaInvert_}});
    }
    if (place_.tab == LibraryTab::Alpha) { // the alpha pool (core/AlphaOptions.h): each dab takes one at random
        if (e.kind == AssetKind::Folder && ImGui::MenuItem(tr("Use folder as alpha pool")))
            app.runCommand("brush_alpha_pool", {{"folder", e.path}});
        if (e.kind == AssetKind::Alpha && e.index >= 3) { // (Round, Square and Noise are always on top)
            auto& favourites = app.uiPrefs_.favouriteAlphas;
            if (std::find(favourites.begin(), favourites.end(), e.name) != favourites.end()) {
                if (ImGui::MenuItem(tr("Remove from favourites")))
                    favourites.erase(std::remove(favourites.begin(), favourites.end(), e.name), favourites.end());
            } else if (ImGui::MenuItem(tr("Add to favourites")))
                favourites.push_back(e.name);
        }
        if (e.kind == AssetKind::Alpha && ImGui::MenuItem(tr("Add to alpha pool")))
            app.runCommand("brush_alpha_pool", {{"name", builtinAlphaName(e.index)}});
        if (e.kind == AssetKind::AlphaFile && ImGui::MenuItem(tr("Add to alpha pool")))
            app.runCommand("brush_alpha_pool", {{"path", e.path}});
    }
    if (e.kind == AssetKind::BrushType && e.index != kPaintBrush && ImGui::MenuItem(tr("Regenerate thumbnail")))
        app.regenerateBrushThumbnail(e.index);
    if (e.kind == AssetKind::Recipe && e.index >= 0 && e.index < int(app.doc_.brushes.size()) &&
        ImGui::MenuItem(tr("Regenerate thumbnail")))
        app.regenerateRecipeThumbnail(app.doc_.brushes[size_t(e.index)]);
    if (!e.path.empty() && e.kind != AssetKind::Up) {
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Show in file manager"))) {
            const std::string dir = e.kind == AssetKind::Folder ? e.path : utf8(fsPath(e.path).parent_path());
            if (!sf::dialogs::openUrl(("file://" + dir).c_str())) app.status_ = "Couldn't open " + dir + ": " + SDL_GetError();
        }
        if (e.kind != AssetKind::Folder && ImGui::MenuItem(tr("Refresh thumbnail"))) app.thumbs_.refresh(e.path);
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

std::string LibraryBrowser::folderLabel(const App& app, const std::string& folder) const {
    const LibraryRoots& r = app.library_;
    if (!r.builtin.empty() && isUnder(folder, r.builtin)) return "Built-in";
    if (!r.starter.empty() && isUnder(folder, r.starter)) return kStarterFolder;
    if (!r.mannequins.empty() && isUnder(folder, r.mannequins)) return kMannequinFolder;
    if (!r.user.empty() && isUnder(folder, r.user)) return "User";
    return utf8(fsPath(folder).filename());
}

void LibraryBrowser::drawBreadcrumb(App& app) {
    // Tab > Built-in/User > sub > sub: each crumb goes back there.
    std::vector<std::pair<std::string, Place>> crumbs;
    crumbs.push_back({tr(libraryTabName(place_.tab)), {place_.tab, ""}});
    if (!place_.folder.empty()) {
        const LibraryRoots& r = app.library_;
        std::string top;
        const std::string tabUser = r.user.empty() ? std::string() : r.user + "/" + libraryTabFolder(place_.tab);
        if (!tabUser.empty() && isUnder(place_.folder, tabUser))
            top = tabUser;
        else if (!r.builtin.empty() && isUnder(place_.folder, r.builtin + "/demo"))
            top = r.builtin + "/demo";
        else
            for (const auto& x : extraRoots_)
                if (isUnder(place_.folder, x)) top = x;
        if (top.empty()) top = place_.folder;
        crumbs.push_back({folderLabel(app, top), {place_.tab, top}});
        const fs::path rel = fsPath(place_.folder).lexically_relative(fsPath(top));
        fs::path acc = fsPath(top);
        for (const auto& part : rel) {
            if (part == ".") continue;
            acc /= part;
            crumbs.push_back({utf8(part), {place_.tab, utf8(acc)}});
        }
    }
    for (size_t i = 0; i < crumbs.size(); ++i) {
        if (i) {
            ImGui::SameLine(0, 2);
            ImGui::TextDisabled(ICON_LC_CHEVRON_RIGHT);
            ImGui::SameLine(0, 2);
        }
        const bool last = i + 1 == crumbs.size();
        ImGui::PushID(int(i));
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_Text, last ? ImGui::GetStyleColorVec4(ImGuiCol_Text)
                                                  : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        if (ImGui::SmallButton(crumbs[i].first.c_str()) && !last) navigate(app, crumbs[i].second);
        ImGui::PopStyleColor(2);
        ImGui::PopID();
    }
}

void LibraryBrowser::drawHeader(App& app, float width) {
    const float scale = app.uiScale_;
    ImGuiStyle& style = ImGui::GetStyle();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();

    // Title (an item, so tests and help find "Library").
    {
        const char* title = ICON_LC_IMAGES "  Library";
        const ImVec2 ts = ImGui::CalcTextSize(title);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("Library", ImVec2(ts.x, ImGui::GetFrameHeight()));
        dl->AddText(ImVec2(p.x, p.y + (ImGui::GetFrameHeight() - ts.y) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text),
                    title);
        ui::HelpTextKey(app, "Library", "ui.library",
                     "Browse projects, models, brushes, alphas, materials, images and splats. Double-click to load; "
                     "Shift+double-click a model to append it as a Part; drag sideways to scrub.",
                     "Library");
    }
    ImGui::SameLine(0, 14 * scale);

    // Tabs: text buttons, the active one underlined in accent. When they don't fit beside the close button (a small
    // screen at a big UI scale, #80), one drop-down lists them instead, so they never run under it.
    float tabsW = 2.0f * (ImGui::GetFrameHeight() + 2.0f) + 10.0f * scale; // (Back / Forward)
    for (int i = 0; i < int(LibraryTab::Count); ++i)
        tabsW += ImGui::CalcTextSize(tr(libraryTabName(LibraryTab(i)))).x + 2.0f * style.FramePadding.x;
    // (and beside the right-hand group at its most compact: a short filter, the rows, icon-only buttons; #105)
    const float iconW = ImGui::CalcTextSize(ICON_LC_FOLDER_PLUS).x + 2.0f * style.FramePadding.x;
    const float compactGroupW = 70.0f * scale + 4 * (ImGui::GetFrameHeight() + 2.0f) + 3.0f * iconW + 4 * 8.0f * scale +
                                (place_.tab == LibraryTab::QuickSave ? iconW + 8.0f * scale : 0.0f);
    const float roomForTabs = origin.x + width - ImGui::GetCursorScreenPos().x - ImGui::GetFrameHeight() - 16.0f * scale -
                              compactGroupW - 16.0f * scale;
    if (tabsW > roomForTabs) {
        float widest = 0.0f;
        for (int i = 0; i < int(LibraryTab::Count); ++i)
            widest = std::max(widest, ImGui::CalcTextSize(tr(libraryTabName(LibraryTab(i)))).x);
        ImGui::SetNextItemWidth(widest + ImGui::GetFrameHeight() + 2.0f * style.FramePadding.x);
        if (ImGui::BeginCombo("##lbtab", tr(libraryTabName(place_.tab)))) {
            for (int i = 0; i < int(LibraryTab::Count); ++i) {
                const auto tab = LibraryTab(i);
                if (ImGui::Selectable(tr(libraryTabName(tab)), place_.tab == tab) && place_.tab != tab)
                    navigate(app, {tab, ""});
            }
            ImGui::EndCombo();
        }
        ui::HelpText("Library tabs", nullptr, "What the Library shows: projects, models, brushes, alphas, materials, "
                     "images, splats, snapshots, recent files and packs.", "Library");
        ImGui::SameLine(0, 10 * scale);
    }
    for (int i = 0; i < int(LibraryTab::Count) && tabsW <= roomForTabs; ++i) {
        const auto tab = LibraryTab(i);
        const bool on = place_.tab == tab;
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(255, 255, 255, 18));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(255, 255, 255, 30));
        ImGui::PushStyleColor(ImGuiCol_Text,
                              on ? IM_COL32(255, 255, 255, 255) : ImGui::GetColorU32(ImGuiCol_TextDisabled));
        if (ImGui::Button(tr(libraryTabName(tab))) && !on) navigate(app, {tab, ""});
        ImGui::PopStyleColor(4);
        if (on) {
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            dl->AddRectFilled(ImVec2(a.x + 4, b.y - 2), ImVec2(b.x - 4, b.y), kAccent(), theme::rounding(1.0f));
        }
        static const char* const tips[] = {
            "Your projects (.sfproj) and recently opened projects.",
            "Models to start from or append as Parts: primitives and model files.",
            "Every brush: built-in, custom and .sfbrush files in your library.",
            "Brush alphas: built-in stamps and images in your Alphas folder.",
            "Viewport materials: Studio and the Lit Spheres.",
            "Reference images: generate 3D, relief, inflate, project onto the model or use as an alpha.",
            "Gaussian splat captures (.ply, .splat) to sculpt against.",
            "Snapshots and the autosave, newest first.",
            "Recently opened files of every kind.",
            "Installed packs (.sfpack): switch them on or off, remove them, make your own. Also macros: record, edit, run.",
        };
        ui::HelpText(libraryTabName(tab), nullptr, tips[i], "Library");
        ImGui::SameLine(0, 0);
        if (i == int(LibraryTab::Count) - 1) ImGui::SameLine(0, 10 * scale);
    }

    // History.
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0, 0, 0, 0));
    ImGui::BeginDisabled(back_.empty());
    if (ImGui::Button(ICON_LC_CHEVRON_LEFT "###Back")) {
        forward_.push_back(place_);
        place_ = back_.back();
        back_.pop_back();
        scrollTo_ = 0.0f;
    }
    ImGui::EndDisabled();
    ui::HelpText("Back", nullptr, "The previous tab or folder.", "Library");
    ImGui::SameLine(0, 2);
    ImGui::BeginDisabled(forward_.empty());
    if (ImGui::Button(ICON_LC_CHEVRON_RIGHT "###Forward")) {
        back_.push_back(place_);
        place_ = forward_.back();
        forward_.pop_back();
        scrollTo_ = 0.0f;
    }
    ImGui::EndDisabled();
    ui::HelpText("Forward", nullptr, "Forward again after going back.", "Library");
    ImGui::PopStyleColor();
    if (!place_.folder.empty()) {
        ImGui::SameLine(0, 8 * scale);
        drawBreadcrumb(app);
    }

    // A clicked model: a button to put it where it is dragged on the model (click AND drag; no Shift, so touch and pen too).
    if (!placeable_.name.empty()) {
        ImGui::SameLine(0, 8 * scale);
        // The whole phrase while the right-hand group still has its room beside it, else one word (the tooltip says the rest).
        const float longW = ImGui::CalcTextSize((std::string(ICON_LC_CROSSHAIR "  ") + tr("Place on model")).c_str()).x +
                            2.0f * style.FramePadding.x;
        const bool roomy = origin.x + width - ImGui::GetCursorScreenPos().x - longW >
                           compactGroupW + ImGui::GetFrameHeight() + 90.0f * scale;
        const std::string placeLabel =
            std::string(ICON_LC_CROSSHAIR "  ") + tr(roomy ? "Place on model" : "Place") + "###Place on model";
        if (ImGui::Button(placeLabel.c_str()))
            app.armInsertFromLibrary(placeable_);
        ui::HelpText("Place on model", nullptr,
                     "Then press on the model and drag: the chosen model is put there as a new Part, sized and turned by the drag, "
                     "with its mirrored twin when Symmetry is on.",
                     "Library");
    }

    // Right side: [Save now] on the QuickSave tab, filter, rows, open folder, fixes & suggestions, close. Narrow canvases
    // get icon-only buttons and a shorter filter first.
    const bool quickTab = place_.tab == LibraryTab::QuickSave;
    const float right = origin.x + width;
    ImGui::SameLine();
    const float leftEnd = ImGui::GetCursorScreenPos().x;
    auto buttonW = [&](const char* text) {
        return ImGui::CalcTextSize(text, nullptr, true).x + style.FramePadding.x * 2;
    };
    float filterW = 160.0f * scale;
    bool compact = false, compactFeedback = false; // the feedback button keeps its words longest
    auto groupW = [&] {
        const float saveW =
            quickTab ? buttonW(compact ? ICON_LC_SAVE : ICON_LC_SAVE "  Save now") + 8.0f * scale : 0.0f;
        const float folderW = buttonW(compact ? ICON_LC_FOLDER_PLUS : ICON_LC_FOLDER_PLUS "  Open folder...") +
                              buttonW(ICON_LC_SMARTPHONE) + 8.0f * scale;
        const float feedbackW =
            buttonW(compactFeedback ? ICON_LC_MESSAGE_SQUARE_PLUS : ICON_LC_MESSAGE_SQUARE_PLUS "  Fixes & suggestions");
        const float sortW = buttonW("Sort: Recent") + 8.0f * scale;
        return saveW + filterW + sortW + folderW + feedbackW + 3 * 8.0f * scale;
    };
    // The group gets what is left between the tabs and the close button, clipped if even the compact group doesn't fit. The close
    // button is always there, never clipped (fxrtst 12-21: with only the edge line, Esc and comma, the strip looked stuck open).
    const float closeW = ImGui::GetFrameHeight();
    const float groupRight = right - closeW - 8.0f * scale;
    const float room = groupRight - leftEnd - 8.0f;
    if (room < groupW()) compact = true;
    // A shorter filter before an icon-only "Fixes & suggestions" (it is the startup screen's way to reach us).
    if (room < groupW() && filterW - (groupW() - room) < 70.0f * scale) compactFeedback = true;
    if (room < groupW()) filterW = std::max(70.0f * scale, filterW - (groupW() - room));
    ImGui::SetCursorScreenPos(ImVec2(std::max(leftEnd + 8.0f, groupRight - groupW()), origin.y));
    ImGui::PushClipRect(ImVec2(leftEnd, origin.y), ImVec2(groupRight, origin.y + kHeader * scale), true);
    if (quickTab) {
        if (ImGui::Button(tr(compact ? ICON_LC_SAVE "###QuickSave now" : ICON_LC_SAVE "  Save now###QuickSave now")))
            app.quickSave();
        ui::HelpAction(app, "file.quicksave");
        ImGui::SameLine(0, 8 * scale);
    }
    ImGui::SetNextItemWidth(filterW);
    ImGui::InputTextWithHint("##lbfilter", tr(ICON_LC_SEARCH "  Filter"), filter_, sizeof filter_);
    ui::HelpText("Filter", nullptr, "Show only the items whose names contain this text.", "Library");
    ImGui::SameLine(0, 8 * scale);
    SortMenu("lbsort", app.uiPrefs_.librarySort, false);
    ImGui::SameLine(0, 8 * scale);
    // The phone link (PanelPhone.cpp): scans, photos and splats from the phone land in the library's Captures.
    if (ImGui::Button(ICON_LC_SMARTPHONE "###From phone")) app.actions_.find("file.capture_phone")->run();
    ui::DelayedTooltip("Capture from phone");
    ui::HelpAction(app, "file.capture_phone");
    ImGui::SameLine(0, 8 * scale);
    if (ImGui::Button(tr(compact ? ICON_LC_FOLDER_PLUS "###Open folder"
                              : ICON_LC_FOLDER_PLUS "  Open folder...###Open folder")))
        sf::dialogs::openFolder(onFolderChosen, this, app.window_, nullptr, false);
    ui::HelpText("Open folder", nullptr, "Add a folder of your own to the Library (shown at the root of every tab).",
                 "Library");
    ImGui::SameLine(0, 8 * scale);
    if (ImGui::Button(tr(compactFeedback ? ICON_LC_MESSAGE_SQUARE_PLUS "###Fixes & suggestions"
                              : ICON_LC_MESSAGE_SQUARE_PLUS "  Fixes & suggestions###Fixes & suggestions"))) {
        if (app.interactive()) app.actions_.find("help.feedback")->run();
        app.status_ = "Submit a request for a fix or a suggestion: "
                      "https://github.com/islandmed/SculptForge/issues/new/choose";
    }
    ui::HelpAction(app, "help.feedback");
    ImGui::PopClipRect();
    ImGui::SetCursorScreenPos(ImVec2(right - closeW, origin.y));
    if (ui::GlyphButton("###Close Library", ICON_LC_X, ImVec2(closeW, closeW))) open_ = false;
    ui::DelayedTooltip(tr("Close the Library (Esc)"));
    ui::HelpText("Close Library", nullptr, "Closes the Library strip. Esc, the comma key or the Library button open and close it too.",
                 "Library");

    const float y = origin.y + kHeader * scale - 2.0f;
    dl->AddLine(ImVec2(origin.x - 8, y), ImVec2(right + 8, y), kHeaderLine, 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + kHeader * scale + 2.0f));
}

void LibraryBrowser::draw(App& app, const CanvasRect& canvas) {
    {
        std::lock_guard lock(folderMutex_);
        if (!chosenFolder_.empty()) {
            if (std::find(extraRoots_.begin(), extraRoots_.end(), chosenFolder_) == extraRoots_.end())
                extraRoots_.push_back(chosenFolder_);
            app.status_ = "Added " + chosenFolder_ + " to the Library";
            Place to{place_.tab, chosenFolder_};
            chosenFolder_.clear();
            open_ = true;
            navigate(app, to);
        }
    }
    // The layout holds what Save Layout keeps (open, rows, tab, placement).
    UiLayout& layout = app.layout_;
    if (!syncedLayout_) {
        syncedLayout_ = true;
        place_.tab = libraryTabFromId(layout.libraryTab);
        open_ = open_ || layout.libraryOpen;
    }
    layout.libraryOpen = open_;
    layout.libraryTab = libraryTabId(place_.tab);
    layout.libraryRows = std::clamp(layout.libraryRows, 1, 4);
    layout.libraryTile = std::round(std::clamp(layout.libraryTile, kLibraryTileMin, kLibraryTileMax));
    app.libraryScanner_.poll(ImGui::GetTime());
    // Esc closes the Library (#80), unless a picker, a pop-up or a text field has the keys (they take Esc first).
    if (open_ && ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::GetIO().WantCaptureKeyboard &&
        !ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
        open_ = false;
    shownMin_ = shownMax_ = ImVec2(0, 0);
    if (!open_) {
        pressing_ = tileDrag_ = false;
        return;
    }

    const float scale = app.uiScale_;
    const int rows = layout.libraryRows;
    const float tileLogical = layout.libraryTile;
    const float h = std::min(height(layout, scale), canvas.h);
    const float y = layout.libraryBottom ? canvas.y + canvas.h - h : canvas.y;
    ImGui::SetNextWindowPos(ImVec2(canvas.x, y));
    ImGui::SetNextWindowSize(ImVec2(canvas.w, h));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, kStripBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8 * scale, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    const bool visible =
        ImGui::Begin(tr("Library"), nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
    if (!visible) {
        ImGui::End();
        return;
    }
    ImDrawList* wdl = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
    shownMin_ = wp;
    shownMax_ = ImVec2(wp.x + ws.x, wp.y + ws.y);
    // 1 px edge toward the canvas.
    const float edge = layout.libraryBottom ? wp.y : wp.y + ws.y - 1.0f;
    wdl->AddLine(ImVec2(wp.x, edge), ImVec2(wp.x + ws.x, edge), IM_COL32(14, 14, 16, 255));

    ImGui::SetCursorPosY(std::round((kHeader * scale - ImGui::GetFrameHeight()) * 0.5f));
    drawHeader(app, ws.x - 16.0f * scale);
    if (place_.tab == LibraryTab::Packs) { // a list, not tiles (PanelPacks.cpp)
        app.drawPacksTab(float(rows) * (tileLogical + kLabel + 4.0f) * scale + 8.0f * scale);
        ImGui::End();
        return;
    }

    const std::vector<AssetEntry> items = entries(app);
    const float tile = tileLogical * scale, rowH = (tileLogical + kLabel + 4.0f) * scale, gap = kGap * scale;
    // Column-major tiles; a Lit Sphere group (#124) starts a new column after a heading column with its name.
    std::vector<ImVec2> at(items.size()); // each tile's place in the strip (x, row)
    struct Heading {
        float x, w;
        std::string text;
    };
    std::vector<Heading> headings;
    float contentW = 0.0f;
    {
        float x = 0.0f;
        int row = 0;
        std::string group;
        for (size_t i = 0; i < items.size(); ++i) {
            if (const std::string g = materialGroup(app, items[i]); g != group) {
                group = g;
                if (row > 0) x += tile + gap, row = 0;
                const float w = std::min(ImGui::CalcTextSize(tr(g.c_str())).x, tile * 1.5f) + 10.0f * scale;
                headings.push_back({x, w, tr(g.c_str())});
                x += w + gap;
            }
            at[i] = ImVec2(x, float(row));
            if (++row == rows) x += tile + gap, row = 0;
        }
        contentW = x + (row > 0 ? tile + gap : 0.0f);
    }

    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 6.0f * scale);
    ImGui::SetNextWindowContentSize(ImVec2(contentW, float(rows) * rowH));
    ImGui::BeginChild("##lbstrip", ImVec2(0, float(rows) * rowH + 8.0f * scale), ImGuiChildFlags_None,
                      ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                          ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();
    if (scrollTo_ >= 0.0f) {
        ImGui::SetScrollX(scrollTo_);
        scrollTo_ = -1.0f;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const bool stripHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    // The wheel scrolls sideways, a tile column per notch.
    if (stripHovered && (io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f))
        ImGui::SetScrollX(ImGui::GetScrollX() - (io.MouseWheel + io.MouseWheelH) * (tile + gap));
    // Left-drag scrubs the strip (after 4 px, so a click stays a click).
    if (stripHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        pressing_ = true;
        scrubbed_ = tileDrag_ = false;
        pressX_ = io.MousePos.x;
        pressY_ = io.MousePos.y;
        pressScroll_ = ImGui::GetScrollX();
        pressTile_ = -1;
    }
    if (pressing_ && ImGui::IsMouseDown(ImGuiMouseButton_Left) && !tileDrag_) {
        if (std::abs(io.MousePos.x - pressX_) > 4.0f) scrubbed_ = true;
        if (scrubbed_) ImGui::SetScrollX(pressScroll_ - (io.MousePos.x - pressX_));
        // Pulled out of the Library onto the canvas: drop it there to load it.
        const float outside = layout.libraryBottom ? wp.y - io.MousePos.y : io.MousePos.y - (wp.y + ws.y);
        if (pressTile_ >= 0 && outside > 12.0f) {
            tileDrag_ = true;
            dragEntry_ = items[size_t(pressTile_)];
            ImGui::SetScrollX(pressScroll_);
        }
    }

    const float scrollX = ImGui::GetScrollX();
    const float viewW = ImGui::GetWindowWidth();
    const ImVec2 base = ImGui::GetCursorScreenPos();
    for (size_t i = 0; i < items.size(); ++i) {
        const AssetEntry& e = items[i];
        const float x = at[i].x;
        const int row = int(at[i].y);
        if (x + tile < scrollX - tile || x > scrollX + viewW + tile) continue; // off screen: no thumbnail work
        ImGui::SetCursorScreenPos(ImVec2(base.x + x, base.y + float(row) * rowH + 4.0f * scale));
        const ImTextureID tex = thumbnail(app, e);
        const std::string key = e.path.empty() ? e.name : e.path;
        const bool selected = key == selected_ ||
                              (e.kind == AssetKind::Material && app.renderSettings_.litsphere == e.index) ||
                              (e.kind == AssetKind::BrushType && isActiveBrushType(app, e.index)) ||
                              (e.kind == AssetKind::Recipe && !app.paintMode_ && app.doc_.activeBrush == e.index);
        const std::string id = e.name + "##lb" + std::to_string(i);
        const bool clicked = AssetTile(id.c_str(), tex, glyphFor(e.kind), e.name, tile, selected);
        if (ImGui::IsItemActivated()) pressTile_ = int(i);
        if (clicked && !scrubbed_) {
            selected_ = key;
            placeable_ = app.canPlaceFromLibrary(e) ? e : AssetEntry{};
        }
        // Brushes, alphas, VDMs and materials apply on a click (#142); the second click of a double-click
        // does not apply again. Files and folders still need a double-click (they replace or navigate).
        const bool oneClick = appliesOnClick(e.kind);
        if (clicked && !scrubbed_ && oneClick && io.MouseClickedLastCount[ImGuiMouseButton_Left] < 2)
            activate(app, e, false);
        const bool doubleClicked = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        if (doubleClicked && !scrubbed_ && !oneClick) {
            selected_ = key;
            const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
            // Shift+double-click: the model becomes the Insert brush, to be dragged onto the spot.
            if (!(shift && app.armInsertFromLibrary(e))) activate(app, e, shift);
        }
        // Plain hover: the full name and path. Ctrl: the details.
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal) && !io.KeyCtrl && !pressing_ &&
            !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId)) {
            ImGui::BeginTooltip();
            ImGui::TextUnformatted(e.name.c_str());
            if (!e.path.empty()) ImGui::TextDisabled("%s", e.path.c_str());
            ImGui::EndTooltip();
        }
        std::string details =
            e.kind == AssetKind::Folder || e.kind == AssetKind::Up ? "Double-click to open the folder."
            : e.kind == AssetKind::Mesh || e.kind == AssetKind::Primitive || e.kind == AssetKind::Project
                ? "Double-click to open (replaces the scene); Shift+double-click appends it as a Part."
            : e.kind == AssetKind::Image ? "Double-click for what to do with the image."
            : oneClick                   ? "Click to use it."
                                         : "Double-click to use it.";
        if (e.size) details += "\n" + sizeText(e.size) + ", modified " + dateText(e.mtime);
        ui::HelpText(e.name.c_str(), nullptr, details.c_str(), e.path.empty() ? "Library" : e.path.c_str());
        if (ImGui::BeginPopupContextItem()) {
            contextMenu(app, e);
            ImGui::EndPopup();
        }
    }
    for (const Heading& h : headings) { // an accent rule down the rows, the folder's name at the top
        if (h.x + h.w < scrollX - tile || h.x > scrollX + viewW + tile) continue;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float x0 = base.x + h.x, y0 = base.y + 4.0f * scale;
        dl->AddLine(ImVec2(x0 + 1.0f, y0), ImVec2(x0 + 1.0f, y0 + float(rows) * rowH - 8.0f * scale), kAccent(), 2.0f * scale);
        const ImVec2 t(x0 + 7.0f * scale, y0);
        dl->PushClipRect(t, ImVec2(x0 + h.w, y0 + float(rows) * rowH), true);
        dl->AddText(t, ImGui::GetColorU32(ImGuiCol_Text), h.text.c_str());
        dl->PopClipRect();
    }
    // Only folders (or nothing): say how things get here.
    const bool onlyFolders = std::all_of(items.begin(), items.end(), [](const AssetEntry& e) {
        return e.kind == AssetKind::Folder || e.kind == AssetKind::Up;
    });
    if (onlyFolders) {
        const char* hint = filter_[0] ? nullptr
                           : place_.tab == LibraryTab::Project
                               ? (app.touchLayout() ? "Nothing here yet." : "Nothing here yet. Projects you save (Ctrl+S) into the User folder show up here.")
                           : place_.tab == LibraryTab::QuickSave
                               ? "Nothing here yet. Save Snapshot keeps timestamped copies of your scene here."
                           : place_.tab == LibraryTab::Recent ? "Nothing here yet. Files you open show up here."
                           : place_.tab == LibraryTab::Image
                               ? "Nothing here yet. Put reference images in the User folder."
                           : place_.tab == LibraryTab::Splats
                               ? "Nothing here yet. Put Gaussian splat captures (.ply, .splat) in the User folder."
                               : "Nothing here yet.";
        const float x =
            base.x +
            (items.empty() ? 8.0f : contentW + 12.0f);
        ImGui::SetCursorScreenPos(ImVec2(x, base.y + 4.0f * scale + tile * 0.5f - ImGui::GetTextLineHeight() * 0.5f));
        if (hint)
            ImGui::TextDisabled("%s", tr(hint));
        else
            ImGui::TextDisabled(tr("Nothing here matches \"%s\"."), filter_);
    }
    AssetTileHoverGlow();
    ImGui::EndChild();

    // Image tiles: what to do with the picture.
    if (!imageMenu_.empty()) {
        ImGui::OpenPopup("##lbimage");
        if (ImGui::BeginPopup("##lbimage")) {
            AssetEntry e;
            e.kind = AssetKind::Image;
            e.path = imageMenu_;
            e.name = utf8(fsPath(imageMenu_).filename());
            ImGui::TextDisabled("%s", e.name.c_str());
            ImGui::Separator();
            bool done = false;
            if (ai::aiEnabled() && ImGui::MenuItem(tr(ICON_LC_SPARKLES "  Generate 3D..."))) app.openPath(e.path), done = true;
            if (ImGui::MenuItem(tr("Relief from image"))) {
                app.confirmDiscard([&app, p = e.path] { app.runCommand("image_relief", {{"path", p}}); });
                done = true;
            }
            if (ImGui::MenuItem(tr("Inflate image"))) {
                app.confirmDiscard([&app, p = e.path] { app.runCommand("image_inflate", {{"path", p}}); });
                done = true;
            }
            if (ImGui::MenuItem(tr("Project onto model"))) app.runCommand("image_project", {{"path", e.path}}), done = true;
            if (ImGui::MenuItem(tr("Use as alpha")))
                app.runCommand("brush_set_alpha", {{"path", e.path}, {"invert", app.alphaInvert_}}), done = true;
            if (done) imageMenu_.clear();
            ImGui::EndPopup();
        } else {
            imageMenu_.clear();
        }
    }
    ImGui::End();

    // A tile dragged out of the strip follows the cursor; releasing it over the canvas loads it.
    if (tileDrag_) {
        const ImTextureID tex = thumbnail(app, dragEntry_);
        const float s = 64.0f * scale;
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        const ImVec2 a(io.MousePos.x - s * 0.5f, io.MousePos.y - s * 0.5f), b(a.x + s, a.y + s);
        fg->AddRectFilled(a, b, IM_COL32(42, 42, 46, 220), theme::rounding(4.0f));
        if (tex) fg->AddImageRounded(tex, a, b, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 220), theme::rounding(4.0f));
        fg->AddRect(a, b, kAccent(), theme::rounding(4.0f), 0, 1.5f);
    }
    if (pressing_ && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        if (tileDrag_ && canvas.contains(io.MousePos.x, io.MousePos.y) && !ImGui::GetCurrentContext()->HoveredWindow) {
            const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
            // Shift-dropped on the model: it stands where it was let go (else it is appended beside the scene).
            bool placed = false;
            if (shift && (dragEntry_.kind == AssetKind::Primitive ||
                          ((dragEntry_.kind == AssetKind::Mesh || dragEntry_.kind == AssetKind::Project) &&
                           !mannequinForPath(app.library_.mannequins, dragEntry_.path)))) {
                Args what;
                if (dragEntry_.kind == AssetKind::Primitive) {
                    std::string type = primitiveName(Primitive(dragEntry_.index));
                    for (char& c : type) c = char(std::tolower(static_cast<unsigned char>(c)));
                    what["type"] = type;
                } else {
                    what["path"] = dragEntry_.path;
                }
                placed = app.dropPartOnModel(io.MousePos.x, io.MousePos.y, std::move(what));
            }
            if (!placed) activate(app, dragEntry_, shift);
        }
        pressing_ = tileDrag_ = false;
    }
}

bool LibraryBrowser::takeDrop(App& app, float x, float y, const std::string& path) {
    if (!open_ || place_.tab != LibraryTab::Material || !isLitSphereFile(path)) return false;
    if (x < shownMin_.x || y < shownMin_.y || x >= shownMax_.x || y >= shownMax_.y) return false;
    app.runCommand("load_litsphere", {{"path", path}}); // the loader Load Lit Sphere... uses, nothing new
    return true;
}

void LibraryBrowser::drawPreferences(App& app) {
    UiLayout& layout = app.layout_;
    ImGui::Checkbox(tr("Show at startup##library"), &showAtStartup);
    ui::HelpText("Show at startup", nullptr,
                 "Open the Library on the Project tab when SculptForge starts.",
                 "Preferences > Library");
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderInt("##lbrowspref", &layout.libraryRows, 1, 4, tr("Rows %d"));
    ui::HelpText("Rows", nullptr, "Rows of thumbnails in the Library strip.", "Preferences > Library");
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##lbtilepref", &layout.libraryTile, kLibraryTileMin, kLibraryTileMax, tr("Thumbnails %.0f px"));
    ui::HelpText("Thumbnail size", nullptr,
                 "Size of the Library's thumbnails (64 by default); dragging the strip's edge toward the canvas does the same.",
                 "Preferences > Library");
    int placement = layout.libraryBottom ? 1 : 0;
    ImGui::TextUnformatted(tr("Placement"));
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("Top##lbplace"), placement == 0)) layout.libraryBottom = false;
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("Bottom##lbplace"), placement == 1)) layout.libraryBottom = true;
    ui::HelpText("Placement", nullptr, "Show the Library along the top or the bottom of the canvas.",
                 "Preferences > Library");
    ImGui::TextDisabled("%s", tr("Library folder"));
    ImGui::TextWrapped("%s", app.library_.user.empty() ? "(none)" : app.library_.user.c_str());
    if (!app.library_.user.empty() && ImGui::Button(tr(ICON_LC_FOLDER_OPEN "  Show library folder")))
        sf::dialogs::openUrl(("file://" + app.library_.user).c_str());
}

// ---------------------------------------------------------------------------
// App glue: library folders, actions, QuickSave, project thumbnails
// ---------------------------------------------------------------------------

void App::showStarterMeshes() {
    if (library_.starter.empty()) {
        status_ = "The starter meshes could not be unpacked (see the log)";
        return;
    }
    libraryBrowser_.showFolder(LibraryTab::Tool, library_.starter);
}

// A 256 px picture of the current view (what a saved project carries as its thumbnail; the recovery card shows it too).
bool App::renderViewThumbnail(Image& out) {
    constexpr GLenum kFramebufferBinding = 0x8CA6, kViewport = 0x0BA2;
    GLint fbo = 0, viewport[4] = {};
    gl::GetIntegerv(kFramebufferBinding, &fbo);
    gl::GetIntegerv(kViewport, viewport);
    Camera cam = camera_;
    cam.aspect = 1.0f;
    std::string err;
    out.width = out.height = kProjectThumbnailSize;
    const bool ok = renderer_.renderToImage(cam, out.width, out.height, renderSettings_, out.rgba, err);
    gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    return ok;
}

void App::initLibraryBrowser() {
    if (const char* base = SDL_GetBasePath()) library_.builtin = findBuiltinAssets(base);
    const bool recording = !options_.recordPath.empty() || !options_.renderPath.empty();
    if (!options_.uiTest.empty()) {
        // UI tests get an empty library of their own (like their brush library), never the artist's.
        const fs::path base =
            options_.uiOutDir.empty() ? fs::temp_directory_path() / "sculptforge-ui-test" : fsPath(options_.uiOutDir);
        library_.user = utf8(base / "library");
        std::error_code ec;
        fs::remove_all(fsPath(library_.user), ec);
    } else if (!recording) {
        const char* docs = dataLocation().portable ? nullptr : SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS); // (a portable copy's library is data/library)
        library_.user = !uiPrefs_.libraryFolder.empty() ? uiPrefs_.libraryFolder // Preferences > Library
                                                        : defaultUserLibrary(docs ? docs : "", prefDir_);
    }
    if (!library_.user.empty()) {
        std::string err;
        if (!ensureUserLibrary(library_.user, err)) {
            SDL_Log("Library library: %s", err.c_str());
            library_.user.clear();
        }
    }
    // The starter meshes, unpacked where the thumbnails and the Tool tab's "Starter meshes" folder find them.
    {
        fs::path dir;
        if (!options_.uiTest.empty())
            dir = fsPath(library_.user).parent_path() / "starter-meshes";
        else if (!prefDir_.empty())
            dir = fsPath(prefDir_) / "starter-meshes";
        std::string err;
        if (!dir.empty() && writeStarterMeshes(utf8(dir), err)) {
            library_.starter = utf8(dir);
            if (!writeGnmHeadStarterFile(library_.starter, err)) SDL_Log("Parametric Head: %s", err.c_str());
        }
        else if (!dir.empty())
            SDL_Log("Starter meshes: %s", err.c_str());
    }
    // The mannequins' files (core/Mannequins.h): written when the Library first shows their folder. The name carries
    // the figures' version, so changed figures get fresh files and thumbnails.
    if (!options_.uiTest.empty()) { // fresh for each test, as its library
        library_.mannequins = utf8(fsPath(library_.user).parent_path() / "mannequins-1");
        std::error_code ec;
        fs::remove_all(fsPath(library_.mannequins), ec);
    }
    else if (!prefDir_.empty())
        library_.mannequins = utf8(fsPath(prefDir_) / "mannequins-1");
    loadLitSphereLibrary(); // custom Lit Spheres (PanelVertex paint.cpp): the library's Lit Spheres folder exists by now
    // Thumbnails are cached on disk for the artist; tests and recordings render fresh ones.
    if (interactive() && options_.uiTest.empty() && !prefDir_.empty()) thumbs_.setCacheDir(prefDir_ + "thumbs");
    if (const char* dir = SDL_getenv("SCULPTFORGE_THUMBNAIL_CACHE")) thumbs_.setCacheDir(dir); // to look at them

    // Cube is a Library primitive like Sphere and Plane (new_sphere / new_plane live in the core).
    commands_.add({"new_cube",
                   "Replace the scene with a new cube ready for sculpting (one face group per side).",
                   {{"resolution", ParamSpec::Type::Number, "Cells along each edge (1-256). Default 48.", false}},
                   [](Document& doc, const Args& a) -> CommandResult {
                       const int res = std::clamp(int(argNumber(a, "resolution", 48)), 1, 256);
                       doc.setMesh(makeCube(res), "Cube");
                       doc.path.clear();
                       return {true, "Created cube with " + std::to_string(doc.mesh.triangleCount()) + " triangles"};
                   }});

    // Projects carry a 256 px picture of the current view, so the Library shows them without loading.
    setProjectThumbnailProvider([this](const Document& doc, Image& out) {
        if (!glContext_ || SDL_GL_GetCurrentContext() != glContext_) return false; // not the UI thread
        // Another document (the mannequins' files): no picture of this view; the Library renders its own mesh.
        if (&doc != &doc_) return false;
        return renderViewThumbnail(out);
    });

    registerLibraryActions();

    // classic opens the Library at startup on the Project tab (never in tests, renders or recordings).
    if (uiPrefs_.libraryAtStartup && interactive() && options_.uiTest.empty() && options_.openPath.empty() &&
        !options_.blender && !calmFirstStart_ && !(touchLayout() && uiPrefs_.preview2027)) // (not over a new install, nor a tablet's 2027)
        libraryBrowser_.show(LibraryTab::Project);
}

// After initActions (and after the input style was first applied): the style's keys still reach them (#147).
void App::registerLibraryActions() {
    auto add = [this](const char* id, const char* label, const char* icon, const char* palette, const char* shortcut,
                      const char* description, std::function<void()> run, std::function<bool()> checked = nullptr) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = palette;
        a.shortcut = shortcut;
        a.description = description;
        a.run = std::move(run);
        a.checked = std::move(checked);
        actions_.add(std::move(a));
    };
    add(
        "ui.library", "Library", ICON_LC_IMAGES, "Library", ",",
        "Show or hide the Library: thumbnails of your projects, models, brushes, alphas, materials, images, splats "
        "and "
        "Snapshots along the top of the canvas. Double-click to load.",
        [this] { libraryBrowser_.toggle(); }, [this] { return libraryBrowser_.open(); });
    add("ui.picker.brush", "Brush picker", ICON_LC_BRUSH, "Brush", "B",
        "Pop up every brush under the cursor. Type the first letter of a brush, then the orange letter on its tile "
        "(B S T = Standard).",
        [] { openPicker(Picker::Brush, ImVec2(-1, -1)); });
    add("ui.picker.stroke", "Stroke picker", ICON_LC_SPLINE, "Stroke", "",
        "Pop up the stroke types: Dots, Drag Stamp, Slide Stamp, Spray and Lazy Stroke.",
        [] { openPicker(Picker::Stroke, ImVec2(-1, -1)); });
    add("ui.picker.alpha", "Alpha picker", ICON_LC_CIRCLE_DASHED, "Alpha", "",
        "Pop up the brush alphas: built-in stamps and images from your library.",
        [] { openPicker(Picker::Alpha, ImVec2(-1, -1)); });
    add("ui.picker.material", "Material picker", ICON_LC_SUN, "Material", "M",
        "Pop up the materials under the cursor. Hover one to preview it on the model; click to keep it.",
        [] { openPicker(Picker::Material, ImVec2(-1, -1)); });
    add("ui.size_popup", "Size at cursor", ICON_LC_CIRCLE, "Draw", "S",
        "A Size slider under the cursor: drag it, or type a number and press Enter.",
        [this] { PickerUi::sizePopup(*this, PickerUi::Slider::DrawSize); });
    // U / I / O (Intensity, Colour intensity, Falloff) are in Input.cpp.
    add("file.quicksave", "Save Snapshot", ICON_LC_SAVE, "File", "",
        "Save a timestamped snapshot of the whole scene to your library (the last 10 are kept). "
        "Your project file is not changed. Find them in the Library's Snapshots tab.",
        [this] { quickSave(); });
    add("render.save_image", "Save Render", ICON_LC_CAMERA, "Material", "",
        "Render the view (without the interface) to an image in your library: Library > Image lists it, and the "
        "status bar names the file. Material sets its size (twice the view by default), shape (the view's, 1:1, "
        "16:9, 9:16, 4:3) and format (PNG or JPG).",
        [this] { runSaveRender(); });
}

void App::drawLibraryBrowserUi() {
    thumbs_.pump(renderer_);
    if (!cleanView_) libraryBrowser_.draw(*this, canvasRect()); // (Clean view hides the panel; its pop-ups below stay)
    drawPickers(*this);
}

bool App::libraryKey(SDL_Keycode key, SDL_Keymod mod) {
    // Ctrl+B / Ctrl+Shift+B: the brush picker with the mask / selection brushes (B with Ctrl held).
    const bool heldPicker = key == SDLK_B && (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) && !(mod & SDL_KMOD_ALT);
    if (!heldPicker && (mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI | SDL_KMOD_SHIFT))) return false;
    const char* id = key == SDLK_COMMA ? "ui.library"
                     : key == SDLK_B   ? "ui.picker.brush"
                     : key == SDLK_M   ? "ui.picker.material"
                     : key == SDLK_S   ? "ui.size_popup"
                                       : nullptr;
    const Action* a = id ? actions_.find(id) : nullptr;
    if (!a || !a->run) return false;
    if (!heldPicker) { // only while the key is still the action's (the Blender style gives S and M to brushes)
        const std::vector<Chord> chords = parseChords(actions_.shortcutText(a->id));
        if (std::find(chords.begin(), chords.end(), chordFromEvent(key, mod)) == chords.end()) return false;
    }
    actions_.touch(a->id);
    a->run();
    return true;
}

void App::quickSave() {
    if (library_.user.empty()) {
        status_ = "Snapshot needs a library folder (Preferences > Library)";
        return;
    }
    const std::string folder = library_.user + "/" + libraryTabFolder(LibraryTab::QuickSave);
    std::error_code ec;
    fs::create_directories(fsPath(folder), ec);
    const auto now = std::chrono::system_clock::now();
    const std::string path =
        nextQuickSavePath(folder, std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count());
    if (!settleStrokes()) {
        lastCommandOk_ = false;
        return;
    }
    storeProjectSettings();
    std::string err;
    // A copy: the document keeps its own path and unsaved state QuickSave.
    if (!saveProject(path, doc_, err)) {
        status_ = "Snapshot failed: " + err;
        lastCommandOk_ = false;
        return;
    }
    pruneQuickSaves(folder);
    libraryScanner_.invalidate();
    status_ = "Saved " + utf8(fsPath(path).filename());
    lastCommandOk_ = true;
}

bool App::saveRender(const RenderRequest& request, std::string& message) {
    std::string path = request.path;
    const char* ext = request.jpg ? ".jpg" : ".png";
    std::error_code ec;
    if (path.empty()) {
        if (library_.user.empty()) {
            message = "Save Render needs a library folder (Preferences > Library)";
            return false;
        }
        const std::string folder = library_.user + "/Images";
        fs::create_directories(fsPath(folder), ec);
        const std::time_t t = std::time(nullptr);
        std::tm tm{};
#if defined(_WIN32)
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        char buf[64];
        std::strftime(buf, sizeof buf, "Render %Y-%m-%d %H-%M-%S", &tm);
        path = folder + "/" + buf + ext;
        for (int serial = 1; fs::exists(fsPath(path), ec); ++serial)
            path = folder + "/" + buf + " (" + std::to_string(serial) + ")" + ext;
    }
    // The canvas's shape (or the one asked for), at twice the canvas's size (at most 4096 px) unless a size is
    // given: what you see, without the interface. A narrower shape than the view's widens the field of view so
    // the picture still shows everything the view does.
    const CanvasRect c = canvasRect();
    const float viewAspect = c.h > 1.0f ? c.w / c.h : 1.0f;
    const float aspect = request.aspect > 0.0f ? request.aspect : viewAspect;
    const int longSide = request.size > 0 ? request.size : std::clamp(int(std::max(c.w, c.h) * 2.0f), 512, 4096);
    Image img;
    if (aspect >= 1.0f) {
        img.width = longSide;
        img.height = std::max(1, int(std::lround(float(longSide) / aspect)));
    } else {
        img.height = longSide;
        img.width = std::max(1, int(std::lround(float(longSide) * aspect)));
    }
    Camera cam = camera_;
    cam.aspect = aspect;
    if (aspect < viewAspect)
        cam.fovY = 2.0f * std::atan(std::tan(camera_.fovY * 0.5f) * viewAspect / aspect);
    RenderSettings settings = renderSettings_;
    settings.dimInactive = false; // every Part at full brightness
    settings.showMask = false;
    settings.resolutionScale = 1.0f;
    constexpr GLenum kFramebufferBinding = 0x8CA6, kViewport = 0x0BA2;
    GLint fbo = 0, viewport[4] = {};
    gl::GetIntegerv(kFramebufferBinding, &fbo);
    gl::GetIntegerv(kViewport, viewport);
    std::string err;
    bool ok = renderer_.renderToImage(cam, img.width, img.height, settings, img.rgba, err);
    gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    if (ok) ok = request.jpg ? img.saveJpg(path, 92, err) : img.savePng(path, err);
    if (!ok) {
        message = "Save Render failed: " + err;
        return false;
    }
    libraryScanner_.invalidate();
    message = "Saved " + utf8(fsPath(path).filename()) + " (" + std::to_string(img.width) + " x " +
              std::to_string(img.height) + (request.path.empty() ? ", Library > Image)" : ")");
    memberMoment(MemberMoment::SavedRender); // the membership card may follow (Support.h)
    return true;
}

} // namespace sf
