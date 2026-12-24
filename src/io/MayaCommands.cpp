// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "io/MayaCommands.h"

#include "core/Parts.h"
#include "io/BridgeCommands.h"
#include "io/FolderBridge.h"

namespace sf {

size_t folderDropUnchanged(const Document& doc, std::vector<MeshObject>& objects) {
    return std::erase_if(objects, [&](const MeshObject& o) {
        for (int i = 0; i < doc.partCount(); ++i) {
            const Part& part = doc.parts[size_t(i)];
            const std::string& bridge = doc.checkedOut(i) ? doc.bridgeName : part.data->bridgeName;
            // (a linked copy goes by its Part name, a moved Part is sent placed: bridgeObjects)
            if (doc.linkCount(i) > 1 ? part.name == o.name : bridge == o.name) {
                if (part.moved()) return folderMeshesMatch(placedMesh(doc.partMesh(i), part.transform), o.mesh);
                return folderMeshesMatch(doc.partMesh(i), o.mesh);
            }
        }
        return false;
    });
}

size_t mayaDropUnchanged(const Document& doc, std::vector<MeshObject>& objects) { return folderDropUnchanged(doc, objects); }

namespace {

// <id>_send and <id>_receive for one folder-bridge partner (Maya, 3ds Max): the same two commands, the partner's names.
void addFolderCommands(CommandRegistry& reg, const FolderApp& app) {
    using T = ParamSpec::Type;
    const std::string name = app.name;
    const std::string script = app.script;

    reg.add({std::string(app.id) + "_send",
             "Send the visible Parts to " + name + " through the exchange folder the SculptForge " + script +
                 " reads (OBJ with quads and UVs, plus a manifest). Objects that came from " + name +
                 " replace their mesh there by name; the others become new objects.",
             {{"folder", T::String, "The exchange folder (the same one chosen in " + name + "'s " + script + ").", true}},
             [&app](Document& doc, const Args& a) -> CommandResult {
                 std::vector<int> indices;
                 const auto objects = bridgeObjects(doc, indices);
                 std::vector<std::string> sent;
                 std::string msg;
                 if (!folderSend(app, objects, argString(a, "folder"), msg, &sent)) return {false, msg};
                 // The partner's next send of these objects updates the same Parts.
                 for (size_t k = 0; k < sent.size() && k < indices.size(); ++k) partBridgeName(doc, indices[k]) = sent[k];
                 return {true, msg};
             }});

    reg.add({std::string(app.id) + "_receive",
             "Load what " + name + " last sent with the SculptForge " + script +
                 ". Each object replaces the Part with its name (an undoable step on that Part) or becomes a new "
                 "Part; the first object replaces a fresh scene. Objects that match their Part already (sent back "
                 "unchanged) are skipped.",
             {{"folder", T::String, "The exchange folder (the same one chosen in " + name + "'s " + script + ").", true}},
             [&app](Document& doc, const Args& a) -> CommandResult {
                 std::vector<MeshObject> objects;
                 std::string msg;
                 if (!folderReceive(app, argString(a, "folder"), objects, nullptr, msg)) return {false, msg};
                 // What comes back as it went out (Live's echo, or a send of untouched objects) is no new step.
                 const size_t received = objects.size();
                 folderDropUnchanged(doc, objects);
                 if (objects.empty())
                     return {true, std::string(app.name) + " sent " + (received == 1 ? "it" : "them") +
                                       " back unchanged: nothing to update"};
                 receiveObjects(doc, objects, std::string("Get from ") + app.name, true);
                 return {true, msg};
             }});
}

} // namespace

void registerMayaCommands(CommandRegistry& reg) {
    addFolderCommands(reg, kMayaApp);
    addFolderCommands(reg, kMaxApp);
}

} // namespace sf
