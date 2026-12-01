// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/UsdWatch.h"

#include "core/Commands.h"
#include "core/Utf8Path.h"

#include <algorithm>
#include <filesystem>

namespace sf {

namespace {

// Reads `path` into a scratch scene through `open`, so every USD feature (blend shapes as layers, Z-up stages,
// winding) comes out as File > Import gives it. Names and meshes of its objects.
bool readObjects(const std::string& path, bool keepWinding, std::vector<std::pair<std::string, Mesh>>& out, std::string& error) {
    Document scratch;
    CommandResult r = CommandRegistry().execute(scratch, "open", {{"path", path}, {"keep_winding", keepWinding}});
    if (!r.ok) {
        error = r.message;
        return false;
    }
    for (int i = 0; i < scratch.partCount(); ++i) {
        if (scratch.partMesh(i).triangleCount() == 0) continue;
        out.emplace_back(scratch.parts[size_t(i)].name, std::move(scratch.partMesh(i)));
    }
    if (out.empty()) {
        error = fileNameUtf8(path) + " has no mesh";
        return false;
    }
    return true;
}

std::string partsText(size_t n) { return std::to_string(n) + (n == 1 ? " Part" : " Parts"); }

} // namespace

UsdWatch::Stamp UsdWatch::stampOf(const std::string& path) {
    Stamp s;
    std::error_code ec;
    const std::filesystem::path p = pathFromUtf8(path);
    const auto t = std::filesystem::last_write_time(p, ec);
    if (ec) return s;
    const auto size = std::filesystem::file_size(p, ec);
    if (ec) return s;
    s.time = static_cast<long long>(t.time_since_epoch().count());
    s.size = static_cast<long long>(size);
    return s;
}

bool UsdWatch::start(Document& doc, const std::string& path, bool keepWinding, std::string& message) {
    std::vector<std::pair<std::string, Mesh>> objects;
    const Stamp stamp = stampOf(path);
    if (!readObjects(path, keepWinding, objects, message)) return false;
    stop();
    path_ = path;
    applied_ = stamp;
    int first = -1;
    size_t tris = 0;
    for (auto& [name, mesh] : objects) {
        tris += mesh.triangleCount();
        const int i = doc.addPart(std::move(mesh), name, false);
        if (first < 0) first = i;
        entries_.push_back({doc.parts[size_t(i)].id, name, doc.partUndo(i).revision()});
    }
    doc.selectPart(first);
    message = "Watching " + fileNameUtf8(path) + " (" + partsText(objects.size()) + ", " + std::to_string(tris) +
              " triangles): its Parts reload when the file is saved";
    return true;
}

void UsdWatch::stop() {
    *this = UsdWatch{};
}

void UsdWatch::replace(Document& doc, Entry& e, Mesh&& mesh) {
    const uint32_t activeId = doc.activePartInfo().id;
    const int i = doc.partIndex(e.part);
    if (i < 0) return;
    doc.selectPart(i);
    doc.replaceMeshUndoable(std::move(mesh), "Reload USD");
    e.revision = doc.undo.revision();
    if (const int a = doc.partIndex(activeId); a >= 0) doc.selectPart(a);
}

UsdWatch::Result UsdWatch::poll(Document& doc, double now, bool keepWinding) {
    if (!active() || conflicted()) return {};
    std::erase_if(entries_, [&](const Entry& e) { return doc.partIndex(e.part) < 0; });
    if (entries_.empty()) {
        stop();
        return {Event::Stopped, "Watch USD file stopped: its Parts are gone"};
    }
    const Stamp s = stampOf(path_);
    if (s.size < 0) return {}; // missing for a moment (a save that renames over it): wait
    if (s == applied_) {
        settling_ = false;
        return {};
    }
    if (!settling_ || s != seen_) { // new, or still being written: start the quiet time again
        settling_ = true;
        seen_ = s;
        changedAt_ = now;
        return {};
    }
    if (now - changedAt_ < debounce) return {};

    settling_ = false;
    applied_ = s; // (a file that fails to read is tried again when it is saved again, not every second)
    std::vector<std::pair<std::string, Mesh>> objects;
    std::string error;
    if (!readObjects(path_, keepWinding, objects, error)) return {Event::Failed, "Watch USD file: " + error + "; the Parts stay as they are"};

    size_t reloaded = 0, added = 0;
    for (auto& [name, mesh] : objects) {
        auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.prim == name; });
        if (it == entries_.end()) {
            const int i = doc.addPart(std::move(mesh), name, false);
            entries_.push_back({doc.parts[size_t(i)].id, name, doc.partUndo(i).revision()});
            ++added;
            continue;
        }
        const int i = doc.partIndex(it->part);
        if (doc.partUndo(i).revision() != it->revision) { // changed here since it was loaded
            conflict_.push_back({size_t(it - entries_.begin()), std::move(mesh)});
            continue;
        }
        replace(doc, *it, std::move(mesh));
        ++reloaded;
    }
    std::string msg = "Reloaded " + partsText(reloaded) + " from " + fileNameUtf8(path_);
    if (added) msg += ", " + partsText(added) + " new";
    if (conflicted()) return {Event::Conflict, msg + "; " + partsText(conflict_.size()) + " changed here too: choose in the dialog"};
    return {Event::Reloaded, msg};
}

std::vector<std::string> UsdWatch::conflicts(const Document& doc) const {
    std::vector<std::string> names;
    for (const Waiting& w : conflict_)
        if (const int i = doc.partIndex(entries_[w.entry].part); i >= 0) names.push_back(doc.parts[size_t(i)].name);
    return names;
}

std::string UsdWatch::resolve(Document& doc, bool useFile) {
    const size_t n = conflict_.size();
    if (useFile)
        for (Waiting& w : conflict_) replace(doc, entries_[w.entry], std::move(w.mesh));
    conflict_.clear();
    return useFile ? "Reloaded " + partsText(n) + " from the file (Undo brings back your changes)"
                   : "Kept your changes to " + partsText(n) + "; the file's version waits for its next save";
}

} // namespace sf
