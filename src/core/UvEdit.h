// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One undoable UV edit on the active Part (the uv_* commands, core/UvCommands.cpp, and the UV Editor's drags,
// app/PanelUvEditor.cpp): construct it before changing Document::mesh's UVs or seams, commit() after. The step
// holds the old UVs and flags (UvUndo) and, with keepTexture on a painted Part, moves the texture onto the new
// layout so the model looks the same (core/TextureTransfer.h), the old texture in the same step.
#pragma once

#include "core/Commands.h"
#include "core/Document.h"
#include "core/Uv.h"

#include <string>

namespace sf {

class UvEditStep {
public:
    UvEditStep(Document& doc, std::string label, bool keepTexture);
    UvEditStep(const UvEditStep&) = delete;
    UvEditStep& operator=(const UvEditStep&) = delete;
    // The UVs as they were when the step began.
    const std::vector<glm::vec2>& before() const { return record_.uv->uvs; }
    // Pushes the step if anything changed; returns the texture note ("; paint moved to the new UVs ...").
    std::string commit();

private:
    Document& doc_;
    bool texture_;
    UndoRecord record_;
};

// "Unwrap all Parts" (uv_unwrap all_parts, the UV Editor's button): the Parts it works on, by list index: every one
// with a mesh and no UVs, or with `redo` every one with a mesh. Linked copies share a mesh, so it is listed once.
std::vector<int> uvPartsToUnwrap(const Document& doc, bool redo);
// Ends an edit that pushed steps on several Parts under `batch`, the active Part back in place: when the active Part
// took none, it gets an empty step of the batch, so that Ctrl+Z there undoes the whole edit and not an older step.
void uvAnchorBatch(Document& doc, uint64_t batch, const std::string& label);

// The uv_pack command's options from its arguments, and the status line it ends with (core/UvCommands.cpp; the
// UV Editor's Pack, which runs on a worker thread, uses them too).
UvPackOptions uvPackOptions(const Document& doc, const Args& args);
std::string uvPackNote(const UvPackResult& result, const UvPackOptions& options);

} // namespace sf
