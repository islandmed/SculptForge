// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Folder bridge commands (io/FolderBridge.h): maya_send / maya_receive and max_send / max_receive, the same two for
// each partner. They take the exchange folder explicitly: the app passes the one the user picked (File > Maya or
// File > 3ds Max > Exchange folder...). Registered by CommandRegistry's constructor.
#pragma once

#include "core/Commands.h"
#include "io/MeshObject.h"

#include <vector>

namespace sf {

void registerMayaCommands(CommandRegistry& registry);

// Drops the objects whose Part (by Bridge name) already has that mesh (folderMeshesMatch: an echo, or a send of
// untouched objects). Returns how many were dropped.
size_t folderDropUnchanged(const Document& doc, std::vector<MeshObject>& objects);
size_t mayaDropUnchanged(const Document& doc, std::vector<MeshObject>& objects);

} // namespace sf
