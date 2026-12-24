// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Transactions for AI agents (cli/McpBatch.h): `batch` is one undo step and rolls back whole when a command fails
// (the scene is byte-identical afterwards: sceneHash), and checkpoints walk the undo history, across Parts too.
#include "TestHarness.h"

#include "ai/AiCommands.h"
#include "cli/McpBatch.h"
#include "cli/McpServer.h"
#include "core/Commands.h"
#include "core/Json.h"
#include "core/ManagedPolicy.h"
#include "core/SelectionSets.h"
#include "core/Timeline.h"
#include "core/UndoBatch.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace sf;

namespace {

Json call(const CommandRegistry& reg, Document& d, const std::string& tool, const std::string& arguments = "{}") {
    static int id = 100;
    Json j;
    std::string err;
    const std::string line = R"({"jsonrpc":"2.0","id":)" + std::to_string(++id) + R"(,"method":"tools/call","params":{"name":")" +
                             tool + R"(","arguments":)" + arguments + "}}";
    CHECK(Json::parse(handleMcpMessage(reg, d, line), j, err));
    return j;
}

bool failed(const Json& r) { return r["result"]["isError"].asBool(false); }
const Json& structured(const Json& r) { return r["result"]["structuredContent"]; }
std::string text(const Json& r) { return r["result"]["content"][0]["text"].asString(); }

const char* kStroke = R"({"points":"-0.3,0,2 0.3,0,2","radius":0.4,"strength":0.8})";
const char* kBadStroke = R"({"points":"nonsense"})";

Document sphere(const CommandRegistry& reg) {
    Document d;
    call(reg, d, "new_sphere", R"({"subdivisions":4})");
    return d;
}

std::string batchOf(std::initializer_list<std::pair<const char*, const char*>> commands, const char* extra = "") {
    std::string s = R"({"commands":[)";
    bool first = true;
    for (const auto& [name, args] : commands) {
        s += std::string(first ? "" : ",") + R"({"name":")" + name + R"(","arguments":)" + args + "}";
        first = false;
    }
    return s + "]" + extra + "}";
}

} // namespace

TEST(mcp_batch_is_one_undo_step) {
    CommandRegistry reg;
    Document d = sphere(reg);
    const uint64_t start = sceneHash(d);
    const Json r = call(reg, d, "batch",
                        batchOf({{"stroke", kStroke}, {"mask_all", "{}"}, {"subdivide", "{}"}, {"stroke", kStroke}}));
    CHECK(!failed(r));
    CHECK(structured(r)["ok"].asBool() && structured(r)["steps"].size() == 4 && !structured(r)["rolled_back"].asBool(true));
    const uint64_t done = sceneHash(d);
    CHECK(done != start);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(sceneHash(d) == start); // all four back with one undo
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(sceneHash(d) == done); // and forward with one redo
    CHECK(failed(call(reg, d, "redo")));
}

TEST(mcp_batch_rolls_back_byte_identical) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "stroke", kStroke))); // some history of its own first
    const uint64_t start = sceneHash(d);
    const size_t depth = d.undo.undoCount();
    const size_t tris = d.mesh.triangleCount();
    const Json r = call(reg, d, "batch",
                        batchOf({{"subdivide", "{}"}, {"mask_all", "{}"}, {"stroke", kStroke}, {"stroke", kBadStroke}, {"subdivide", "{}"}}));
    CHECK(failed(r));
    CHECK(structured(r)["rolled_back"].asBool() && structured(r)["verified"].asBool());
    CHECK(structured(r)["failed_index"].asNumber() == 4);
    CHECK(structured(r)["executed"].asNumber() == 4 && structured(r)["steps"].size() == 4); // the fifth never ran
    CHECK(!structured(r)["steps"][3]["ok"].asBool(true) && structured(r)["steps"][2]["ok"].asBool());
    CHECK(text(r).find("command 4 of 5") != std::string::npos && text(r).find("exactly as before") != std::string::npos);
    CHECK(sceneHash(d) == start);
    CHECK(d.mesh.triangleCount() == tris);
    CHECK(d.undo.undoCount() == depth); // the earlier history is untouched
    CHECK(!failed(call(reg, d, "undo")) && sceneHash(d) != start); // the stroke before the batch is still one step
}

TEST(mcp_batch_rolls_back_part_changes) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "mask_all")));
    const uint64_t start = sceneHash(d);
    CHECK(d.partCount() == 1);
    // A copy of the masked Part is added (undoable), the new one is made active and edited, then a command fails.
    const Json r = call(reg, d, "batch",
                        batchOf({{"part_split_masked", R"({"keep":true})"}, {"part_select", R"({"index":1})"}, {"stroke", kStroke},
                                 {"part_select", R"({"index":0})"}, {"subdivide", "{}"}, {"stroke", kBadStroke}}));
    CHECK(failed(r) && structured(r)["verified"].asBool());
    CHECK(d.partCount() == 1);
    CHECK(d.activePart == 0);
    CHECK(sceneHash(d) == start);
    // Without a failure the same batch is one undo step across both Parts.
    const Json ok = call(reg, d, "batch",
                         batchOf({{"part_split_masked", R"({"keep":true})"}, {"part_select", R"({"index":1})"}, {"stroke", kStroke},
                                  {"part_select", R"({"index":0})"}, {"subdivide", "{}"}}));
    CHECK(!failed(ok));
    CHECK(d.partCount() == 2);
    const uint64_t after = sceneHash(d);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(d.partCount() == 1 && sceneHash(d) == start);
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(d.partCount() == 2 && sceneHash(d) == after);
}

TEST(mcp_batch_stop_on_error_false_keeps_the_rest) {
    CommandRegistry reg;
    Document d = sphere(reg);
    const uint64_t start = sceneHash(d);
    const Json r = call(reg, d, "batch", batchOf({{"stroke", kStroke}, {"stroke", kBadStroke}, {"mask_all", "{}"}}, R"(,"stop_on_error":false)"));
    CHECK(failed(r) && !structured(r)["rolled_back"].asBool(true));
    CHECK(structured(r)["executed"].asNumber() == 3 && structured(r)["failed_index"].asNumber() == 2);
    CHECK(sceneHash(d) != start);
    CHECK(!failed(call(reg, d, "undo")) && sceneHash(d) == start); // still one undo step
}

TEST(mcp_batch_refuses_before_running_anything) {
    CommandRegistry reg;
    Document d = sphere(reg);
    const uint64_t start = sceneHash(d);
    const size_t depth = d.undo.undoCount();
    for (const std::string& bad : {
             batchOf({{"stroke", kStroke}, {"batch", R"({"commands":[]})"}}),         // no nesting
             batchOf({{"stroke", kStroke}, {"undo", "{}"}}),                         // undo inside would undo the user's steps
             batchOf({{"stroke", kStroke}, {"checkpoint_save", R"({"name":"a"})"}}), //
             batchOf({{"stroke", kStroke}, {"viewport_image", "{}"}}),               // pictures are not steps
             batchOf({{"stroke", kStroke}, {"no_such_tool", "{}"}}),
             batchOf({{"stroke", kStroke}, {"pack_install", "{}"}}), // hidden from agents
             std::string(R"({"commands":[]})"),
             std::string(R"({})")}) {
        const Json r = call(reg, d, "batch", bad);
        CHECK(failed(r));
        CHECK(sceneHash(d) == start && d.undo.undoCount() == depth);
    }
    std::string many = R"({"commands":[)";
    for (size_t i = 0; i < kMaxBatchCommands + 1; ++i) many += std::string(i ? "," : "") + R"({"name":"mask_all"})";
    const Json r = call(reg, d, "batch", many + "]}");
    CHECK(failed(r) && text(r).find("at most 64") != std::string::npos);
    CHECK(sceneHash(d) == start && d.undo.undoCount() == depth);
}

TEST(mcp_batch_commands_pass_the_studio_policy_one_by_one) {
    CommandRegistry reg;
    Document d = sphere(reg);
    const uint64_t start = sceneHash(d);
    policy::Policy p;
    std::string error;
    CHECK(policy::parsePolicy(R"({"format": "sculptforge-policy", "version": 1, "mcp": {"categories": ["edit"]}})", "test", p, error));
    policy::setPolicyForTests(p);
    // mask_all is an edit and runs; mesh_info is "info": the policy refuses it exactly as if called alone, so the batch rolls back.
    const Json r = call(reg, d, "batch", batchOf({{"mask_all", "{}"}, {"mesh_info", "{}"}}));
    CHECK(failed(r) && structured(r)["failed_index"].asNumber() == 2);
    CHECK(text(r).find("policy") != std::string::npos);
    CHECK(sceneHash(d) == start);
    CHECK(!failed(call(reg, d, "batch", batchOf({{"mask_all", "{}"}}))));
    policy::resetPolicyForTests();
}

TEST(mcp_checkpoints_walk_the_history_across_parts) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "mask_all")));
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"start"})")));
    const uint64_t atStart = sceneHash(d);
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "part_split_masked", R"({"keep":true})"))); // a Part is added
    CHECK(d.partCount() == 2);
    CHECK(!failed(call(reg, d, "part_select", R"({"index":1})")));
    const uint64_t beforePartStroke = sceneHash(d);
    CHECK(!failed(call(reg, d, "stroke", kStroke))); // on the new Part
    CHECK(sceneHash(d) != beforePartStroke);
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"two parts"})")));
    const uint64_t atTwo = sceneHash(d);
    CHECK(!failed(call(reg, d, "part_select", R"({"index":0})")));
    CHECK(!failed(call(reg, d, "subdivide")));
    const uint64_t atEnd = sceneHash(d);

    const Json list = call(reg, d, "checkpoint_list");
    CHECK(structured(list)["checkpoints"].size() == 2);
    CHECK(structured(list)["checkpoints"][0]["steps_back"].asNumber() > 0);

    // Back to the start: the added Part is gone again.
    const Json back = call(reg, d, "checkpoint_restore", R"({"name":"start"})");
    if (failed(back) || structured(back)["steps_undone"].asNumber() < 3) std::printf("    %s\n", text(back).c_str());
    CHECK(!failed(back) && structured(back)["steps_undone"].asNumber() >= 3);
    CHECK(d.partCount() == 1 && sceneHash(d) == atStart);
    // Forward again to the later one (nothing was edited in between): the Part comes back, with its stroke.
    const Json fwd = call(reg, d, "checkpoint_restore", R"({"name":"two parts"})");
    CHECK(!failed(fwd) && structured(fwd)["steps_redone"].asNumber() >= 2);
    CHECK(d.partCount() == 2 && sceneHash(d) == atTwo);
    // The whole restore is one undo step, and one redo.
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(d.partCount() == 1 && sceneHash(d) == atStart);
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(d.partCount() == 2 && sceneHash(d) == atTwo);
    // The last edit was undone by the restores, so it is gone for good only after a new edit.
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(sceneHash(d) == atEnd);
    CHECK(text(call(reg, d, "checkpoint_restore", R"({"name":"two parts"})")).find("Restored") == 0);
    CHECK(failed(call(reg, d, "checkpoint_restore", R"({"name":"nope"})")));
    CHECK(text(call(reg, d, "checkpoint_restore", R"({"name":"two parts"})")).find("Already") == 0);
}

TEST(mcp_checkpoint_after_a_new_edit_says_what_was_lost) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"a"})")));
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"b"})")));
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"a"})")));
    CHECK(!failed(call(reg, d, "mask_all"))); // a new edit: "b"'s step is gone
    const Json r = call(reg, d, "checkpoint_restore", R"({"name":"b"})");
    CHECK(failed(r) && !text(r).empty());
    // A new scene clears the history: every checkpoint is lost, and says so.
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"c"})")));
    CHECK(!failed(call(reg, d, "new_sphere", R"({"subdivisions":2})")));
    const Json lost = call(reg, d, "checkpoint_restore", R"({"name":"c"})");
    CHECK(failed(lost) && text(lost).find("cleared") != std::string::npos);
    CHECK(call(reg, d, "checkpoint_list")["result"]["content"][0]["text"].asString().find("lost") != std::string::npos);
}

TEST(mcp_checkpoints_are_capped_and_named) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(failed(call(reg, d, "checkpoint_save", R"({"name":""})")));
    CHECK(failed(call(reg, d, "checkpoint_save", "{}")));
    for (size_t i = 0; i < kMaxCheckpoints + 3; ++i)
        CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"c)" + std::to_string(i) + R"("})")));
    CHECK(d.checkpoints.size() == kMaxCheckpoints);
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"c5"})"))); // the same name replaces
    CHECK(d.checkpoints.size() == kMaxCheckpoints && d.checkpoints.back().first == "c5");
}

TEST(mcp_history_tools_are_listed) {
    CommandRegistry reg;
    Document d;
    Json list;
    std::string err;
    CHECK(Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})"), list, err));
    int found = 0;
    for (const Json& t : list["result"]["tools"].items()) {
        const std::string& n = t["name"].asString();
        if (n == "batch" || n == "checkpoint_save" || n == "checkpoint_restore" || n == "checkpoint_list") ++found;
    }
    CHECK(found == 4);
}

namespace {
// What a failed restore must leave alone: the scene, the history's depth both ways, and which Part is active.
struct Snapshot {
    uint64_t hash;
    size_t undoDepth, redoDepth;
    int active, parts;
    bool operator==(const Snapshot&) const = default;
};
Snapshot snapshotOf(const Document& d) {
    return {sceneHash(d, HashScope::Everything), d.undo.undoCount(), d.undo.redoCount(), d.activePart, d.partCount()};
}
} // namespace

TEST(mcp_failed_checkpoint_restore_changes_nothing) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"old"})")));
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"now"})")));
    // The memory budget drops every step but the newest: "old" is no longer in the undo history.
    d.undo.byteBudget = 1;
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(d.undo.undoCount() == 1);
    const Snapshot before = snapshotOf(d);
    const uint64_t revision = d.undo.revision();

    for (int attempt = 0; attempt < 3; ++attempt) { // repeated failures don't drift
        const Json r = call(reg, d, "checkpoint_restore", R"({"name":"old"})");
        CHECK(failed(r));
        CHECK(text(r).find("checkpoint no longer in undo history") != std::string::npos);
        CHECK(text(r).find("not changed") != std::string::npos);
        CHECK(structured(r)["scene_unchanged"].asBool(false));
        CHECK(snapshotOf(d) == before);
        CHECK(d.undo.revision() == revision); // nothing was undone or redone, not even to be put back
    }
    // The newest step is still ordinary: one undo takes it back.
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(sceneHash(d, HashScope::Everything) != before.hash);
}

TEST(mcp_checkpoint_restore_that_ends_off_the_mark_puts_the_scene_back) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"start"})"))); // before any step: the walk goes to the bottom
    d.undo.byteBudget = 1;
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "stroke", kStroke))); // the first stroke was dropped: the bottom is not "start"
    CHECK(d.undo.undoCount() == 1);
    const Snapshot before = snapshotOf(d);
    for (int attempt = 0; attempt < 3; ++attempt) {
        const Json r = call(reg, d, "checkpoint_restore", R"({"name":"start"})");
        CHECK(failed(r));
        CHECK(text(r).find("checkpoint no longer in undo history") != std::string::npos);
        CHECK(snapshotOf(d) == before);
    }
    CHECK(!failed(call(reg, d, "undo"))); // and the history still works
}

TEST(mcp_checkpoint_replaced_by_a_new_edit_leaves_the_scene_alone) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"a"})")));
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"b"})")));
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"a"})")));
    CHECK(!failed(call(reg, d, "mask_all"))); // "b"'s step is gone for good
    const Snapshot before = snapshotOf(d);
    const Json r = call(reg, d, "checkpoint_restore", R"({"name":"b"})");
    CHECK(failed(r) && text(r).find("checkpoint no longer in undo history") != std::string::npos);
    CHECK(snapshotOf(d) == before);
    // A cleared history (a new scene) is the same: the error, and the new scene untouched.
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"c"})")));
    CHECK(!failed(call(reg, d, "new_sphere", R"({"subdivisions":2})")));
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    const Snapshot fresh = snapshotOf(d);
    const Json lost = call(reg, d, "checkpoint_restore", R"({"name":"c"})");
    CHECK(failed(lost) && text(lost).find("cleared") != std::string::npos);
    CHECK(snapshotOf(d) == fresh);
    // A valid restore still works afterwards, and keeps batch grouping of earlier steps intact.
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"d"})")));
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"d"})")));
    CHECK(sceneHash(d, HashScope::Everything) == fresh.hash);
}

// ---- The root and the retained base, the hash's reach, and a history that was replaced (#236) ----

namespace {
const char* kNoLonger = "checkpoint no longer in undo history";
const char* kNotExact = "could not be restored exactly";

// A restore that must fail with `phrase`, three times over, and leave the scene and the history exactly as they were.
void expectRefused(const CommandRegistry& reg, Document& d, const char* name, const char* phrase) {
    const Snapshot before = snapshotOf(d);
    const uint64_t revision = d.undo.revision();
    for (int attempt = 0; attempt < 3; ++attempt) {
        const Json r = call(reg, d, "checkpoint_restore", std::string(R"({"name":")") + name + R"("})");
        CHECK(failed(r));
        CHECK(text(r).find(phrase) != std::string::npos);
        CHECK(structured(r)["scene_unchanged"].asBool(false));
        CHECK(snapshotOf(d) == before);
        CHECK(d.undo.revision() == revision);
    }
}
void save(const CommandRegistry& reg, Document& d, const char* name) {
    CHECK(!failed(call(reg, d, "checkpoint_save", std::string(R"({"name":")") + name + R"("})")));
}
} // namespace

TEST(mcp_root_checkpoint_after_budget_eviction_is_refused) {
    CommandRegistry reg;
    Document d = sphere(reg);
    save(reg, d, "root"); // before any step: the bottom of the history
    d.undo.byteBudget = 1;
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    // One step, nothing dropped yet: the root is still there.
    CHECK(d.undo.retainedBase() == 0);
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"root"})")));
    CHECK(d.undo.redoCount() == 1);
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(!failed(call(reg, d, "stroke", kStroke))); // the first stroke is dropped: the empty stack is no longer "root"
    CHECK(d.undo.undoCount() == 1 && d.undo.retainedBase() != 0);
    expectRefused(reg, d, "root", kNoLonger);
    // Every step undone, the stack is empty: that is still not the root, and a restore may not call it one.
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(d.undo.undoCount() == 0);
    expectRefused(reg, d, "root", kNoLonger);
}

TEST(mcp_checkpoint_at_the_retained_base_is_still_reachable) {
    CommandRegistry reg;
    Document d = sphere(reg);
    d.undo.byteBudget = 1;
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    const uint64_t atBase = sceneHash(d, HashScope::Everything);
    save(reg, d, "base");
    CHECK(!failed(call(reg, d, "stroke", kStroke))); // drops the step "base" points at: the empty stack IS "base"
    CHECK(d.undo.undoCount() == 1);
    CHECK(sceneHash(d, HashScope::Everything) != atBase);
    const Json r = call(reg, d, "checkpoint_restore", R"({"name":"base"})");
    CHECK(!failed(r));
    CHECK(sceneHash(d, HashScope::Everything) == atBase);
    CHECK(!failed(call(reg, d, "redo"))); // and the way forward is kept
    CHECK(sceneHash(d, HashScope::Everything) != atBase);
}

TEST(mcp_root_checkpoint_across_an_evicted_selection_set_is_refused) {
    CommandRegistry reg;
    Document d = sphere(reg);
    save(reg, d, "root");
    d.undo.byteBudget = 1;
    CHECK(!failed(call(reg, d, "selection_set_store", R"({"name":"keep"})")));
    CHECK(d.mesh.selectionSets != nullptr);
    CHECK(!failed(call(reg, d, "transform", R"({"translate":"0.2,0,0","masked":false})"))); // drops the set's step
    CHECK(d.undo.undoCount() == 1);
    expectRefused(reg, d, "root", kNoLonger);
    CHECK(d.mesh.selectionSets != nullptr); // the set is still there
}

TEST(mcp_scene_hash_sees_what_the_history_does_not) {
    CommandRegistry reg;
    Document d = sphere(reg);
    uint64_t h = sceneHash(d, HashScope::Everything);
    const auto changed = [&] {
        const uint64_t now = sceneHash(d, HashScope::Everything);
        const bool differs = now != h;
        h = now;
        return differs;
    };
    // Same number of splats, different content: a splat edit.
    d.splats.resize(3, 0);
    d.splatsChanged();
    CHECK(changed());
    save(reg, d, "splats");
    d.splats.positions[1] = glm::vec3(1.0f, 2.0f, 3.0f);
    CHECK(changed());
    d.splats.opacities[2] = 0.25f;
    CHECK(changed());
    d.splatsChanged();
    CHECK(changed());
    // Nothing the undo history knows about: the steps are all there, the scene is not the checkpoint's.
    expectRefused(reg, d, "splats", kNotExact);
    // The rest of what the hash reaches: UV seams and paint layers (made through commands), quad pairs, Part folders,
    // reference images.
    CHECK(!failed(call(reg, d, "uv_seam", R"({"op":"path","from":0,"to":40})")));
    CHECK(changed());
    CHECK(!failed(call(reg, d, "paint_layer_add", R"({"name":"L"})")));
    CHECK(changed());
    d.mesh.paintLayers[0].opacity = 0.5f;
    CHECK(changed());
    d.mesh.paintLayers[0].blend = BlendMode::Multiply;
    CHECK(changed());
    d.mesh.quadPartners.assign(d.mesh.triangleCount(), Mesh::kNoQuad);
    CHECK(changed());
    d.mesh.quadPartners[0] = 1, d.mesh.quadPartners[1] = 0;
    CHECK(changed());
    d.partFolders.push_back({7, "Folder", false});
    CHECK(changed());
    d.partFolders[0].collapsed = true;
    CHECK(changed());
    d.references.emplace_back();
    d.references[0].name = "ref";
    CHECK(changed());
    d.references[0].opacity = 0.9f;
    CHECK(changed());
    // Selection sets, by name and by content.
    CHECK(!failed(call(reg, d, "selection_set_store", R"({"name":"a"})")));
    CHECK(changed());
    CHECK(!failed(call(reg, d, "mask_all")));
    CHECK(!failed(call(reg, d, "selection_set_store", R"({"name":"a"})"))); // replaced: a set with other content
    CHECK(changed());
}

TEST(mcp_checkpoint_restore_covers_subdivision_uv_and_paint) {
    CommandRegistry reg;
    Document d = sphere(reg);
    save(reg, d, "plain");
    const uint64_t plain = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "subdivide", R"({"levels":1})")));
    CHECK(!failed(call(reg, d, "uv_seam", R"({"op":"path","from":0,"to":40})")));
    CHECK(!failed(call(reg, d, "paint_layer_add", R"({"name":"L"})")));
    CHECK(sceneHash(d, HashScope::Everything) != plain);
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"plain"})")));
    CHECK(sceneHash(d, HashScope::Everything) == plain && d.mesh.paintLayers.empty());
    CHECK(!failed(call(reg, d, "redo"))); // the restore only undid steps: one redo puts it all back
    CHECK(sceneHash(d, HashScope::Everything) != plain);
    CHECK(d.undo.redoCount() == 0);
    // The same with the budget dropping the early steps: refused, nothing moves.
    save(reg, d, "later");
    d.undo.byteBudget = 1;
    CHECK(!failed(call(reg, d, "uv_seam", R"({"op":"clear_all"})")));
    expectRefused(reg, d, "plain", kNoLonger);
}

TEST(mcp_checkpoint_does_not_point_into_a_replaced_history) {
    CommandRegistry reg;
    Document d = sphere(reg);
    auto timeline = Timeline::attach(d);
    CHECK(timeline != nullptr);
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    save(reg, d, "before");
    CHECK(!failed(call(reg, d, "undo")));
    save(reg, d, "mid");
    std::vector<uint8_t> blob;
    CHECK(timeline->save(blob, d.mesh));
    std::string err;
    CHECK(Timeline::load(d, blob, &err));
    // The loaded steps have numbers of their own: unique, rising, and none of them is a step "before" or "mid" knew.
    uint64_t last = 0;
    for (size_t k = d.undo.undoCount(); k-- > 0;) {
        const uint64_t seq = d.undo.undoStep(k)->seq;
        CHECK(seq > last);
        last = seq;
    }
    CHECK(d.undo.undoCount() == 1 && d.undo.redoCount() == 1);
    CHECK(last > 0);
    expectRefused(reg, d, "before", "cleared");
    expectRefused(reg, d, "mid", "cleared");
    // A checkpoint made on the new history works as usual.
    save(reg, d, "after");
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"after"})")));
}

// The hash of a selection set list is kept on the list (SelectionSetList::hashCache). Every way a list changes must show in the
// hash anyway: a stale one would let a restore pass (it fails open).
TEST(mcp_selection_set_hash_is_never_stale) {
    CommandRegistry reg;
    Document d = sphere(reg);
    const auto hash = [&] { return sceneHash(d, HashScope::Everything); };
    // Each command after a hash that has warmed the cache: the hash moves, and undo / redo bring back exactly the old / new value.
    const auto edit = [&](const char* tool, const char* args) {
        const uint64_t before = hash();
        CHECK(hash() == before); // (cached: stable)
        CHECK(!failed(call(reg, d, tool, args)));
        const uint64_t after = hash();
        CHECK(after != before);
        CHECK(hash() == after);
        CHECK(!failed(call(reg, d, "undo")));
        CHECK(hash() == before);
        CHECK(!failed(call(reg, d, "redo")));
        CHECK(hash() == after);
    };
    edit("selection_set_store", R"({"name":"a","channels":"mask"})");
    edit("selection_set_store", R"({"name":"a","channels":"visibility"})"); // same name, other content: replaced
    edit("selection_set_rename", R"({"name":"a","to":"b"})");
    edit("selection_set_store", R"({"name":"m","channels":"morph"})");
    edit("selection_set_morph_target", R"({"name":"m"})");
    edit("selection_set_morph_target", R"({"name":""})");
    edit("selection_set_delete", R"({"name":"m"})");
    edit("selection_set_delete", R"({"name":"b"})"); // the last one: no list at all
    // A set made from a mask, then the mask changed: the stored mask runs are what the hash sees, whatever the mesh holds now.
    CHECK(!failed(call(reg, d, "mask_all")));
    edit("selection_set_store", R"({"name":"c","channels":"mask"})");
    CHECK(!failed(call(reg, d, "selection_set_store", R"({"name":"c","channels":"mask"})")));
    const uint64_t withMask = hash();
    CHECK(!failed(call(reg, d, "mask_clear")));
    CHECK(!failed(call(reg, d, "selection_set_store", R"({"name":"c","channels":"mask"})")));
    CHECK(hash() != withMask);

    // Outside the history: a copy of a list that was already hashed, then edited, carries no stale hash (the cache starts empty on a
    // copy), and a checkpoint made on the old one refuses the new one.
    CHECK(d.mesh.selectionSets != nullptr);
    save(reg, d, "cp"); // (hashes the list: the cache is warm)
    auto copy = std::make_shared<SelectionSetList>(*d.mesh.selectionSets);
    copy->morphTarget = "elsewhere";
    d.mesh.selectionSets = copy;
    expectRefused(reg, d, "cp", kNotExact);
    auto fewer = std::make_shared<SelectionSetList>(*d.mesh.selectionSets);
    fewer->sets.clear();
    fewer->morphTarget.clear();
    d.mesh.selectionSets = fewer;
    expectRefused(reg, d, "cp", kNotExact);
}

// #266: part_append, part_rename and part_delete are undo steps, so a batch holding them rolls back and `undo` / `redo` work.
namespace {

std::string partNames(const Document& d) {
    std::string s;
    for (const Part& p : d.parts) s += (s.empty() ? "" : "|") + p.name;
    return s;
}

// Three Parts (Sphere, Cube, Cylinder) in a folder each for the second, the first one active.
Document threeParts(const CommandRegistry& reg) {
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "part_append", R"({"type":"cube"})")));
    CHECK(!failed(call(reg, d, "part_append", R"({"type":"cylinder"})")));
    CHECK(!failed(call(reg, d, "part_folder_new", R"({"folder":"Props","index":1})")));
    CHECK(!failed(call(reg, d, "part_select", R"({"index":0})")));
    return d;
}

} // namespace

TEST(mcp_undo_and_redo_part_rename) {
    CommandRegistry reg;
    Document d = threeParts(reg);
    const std::string names = partNames(d);
    const uint64_t start = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "part_rename", R"({"to":"Head"})")));
    CHECK(d.parts[0].name == "Head");
    const uint64_t renamed = sceneHash(d, HashScope::Everything);
    CHECK(renamed != start);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(partNames(d) == names && sceneHash(d, HashScope::Everything) == start);
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(d.parts[0].name == "Head" && sceneHash(d, HashScope::Everything) == renamed);
    // Another Part by name, while the first stays active: the one undo takes it back.
    CHECK(!failed(call(reg, d, "part_rename", R"({"name":"Cube","to":"Box"})")));
    CHECK(d.parts[1].name == "Box" && d.activePart == 0);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(d.parts[1].name == "Cube");
    // A name already in use is made unique, and the undo still restores the old one exactly.
    CHECK(!failed(call(reg, d, "part_rename", R"({"index":2,"to":"Cube"})")));
    CHECK(d.parts[2].name == "Cube 2");
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(d.parts[2].name == "Cylinder");
}

TEST(mcp_undo_and_redo_part_append) {
    CommandRegistry reg;
    Document d = threeParts(reg);
    d.selectPart(1);
    const std::string names = partNames(d);
    const uint64_t start = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "part_append", R"({"type":"torus"})")));
    CHECK(d.partCount() == 4 && d.activePart == 3);
    const uint64_t added = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(partNames(d) == names && d.activePart == 1); // the Part that was active is active again
    CHECK(sceneHash(d, HashScope::Everything) == start);
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(d.partCount() == 4 && d.activePart == 3 && sceneHash(d, HashScope::Everything) == added);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(partNames(d) == names && d.partCount() == 3);
    // Editing the appended Part, then undoing both: the stroke first, then the Part.
    CHECK(!failed(call(reg, d, "part_append", R"({"type":"sphere","name":"Eye"})")));
    CHECK(!failed(call(reg, d, "mask_all")));
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(d.partCount() == 4);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(partNames(d) == names && d.activePart == 1);
}

TEST(mcp_undo_and_redo_part_append_of_a_file_with_several_objects) {
    CommandRegistry reg;
    Document d = sphere(reg);
    const std::string path = (std::filesystem::temp_directory_path() / "sf_266_two_objects.obj").generic_string(); // (forward slashes: a Windows path in JSON needs no escaping)
    {
        std::ofstream f(path);
        f << "o First\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\no Second\nv 0 0 1\nv 1 0 1\nv 0 1 1\nf 4 5 6\n";
    }
    const uint64_t start = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "part_append", R"({"path":")" + path + R"("})")));
    CHECK(d.partCount() == 3);
    const uint64_t added = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "undo"))); // both objects in one step
    CHECK(d.partCount() == 1 && sceneHash(d, HashScope::Everything) == start);
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(d.partCount() == 3 && sceneHash(d, HashScope::Everything) == added);
    std::filesystem::remove(path);
}

TEST(mcp_undo_and_redo_part_delete) {
    CommandRegistry reg;
    Document d = threeParts(reg);
    const std::string names = partNames(d);
    CHECK(!failed(call(reg, d, "stroke", kStroke))); // the Part has history of its own: it comes back with it
    CHECK(!failed(call(reg, d, "selection_set_store", R"({"name":"keep"})")));
    d.selectPart(1);
    const uint32_t id = d.parts[1].id;
    const uint32_t folder = d.parts[1].folder;
    CHECK(folder != 0);
    const uint64_t start = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "part_delete", R"({"index":1})")));
    CHECK(d.partCount() == 2 && d.findPart("Cube") < 0);
    const uint64_t deleted = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(partNames(d) == names && d.parts[1].id == id && d.parts[1].folder == folder);
    CHECK(sceneHash(d, HashScope::Everything) == start);
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(d.partCount() == 2 && sceneHash(d, HashScope::Everything) == deleted);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(partNames(d) == names && sceneHash(d, HashScope::Everything) == start);
    // The deleted Part's own history and its selection sets are back.
    d.selectPart(0);
    CHECK(!failed(call(reg, d, "part_delete", R"({"index":0})")));
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(d.parts[0].name == "Sphere" && d.partCount() == 3);
    d.selectPart(0);
    CHECK(text(call(reg, d, "selection_set_list")).find("keep") != std::string::npos);
    CHECK(!failed(call(reg, d, "undo"))); // its stroke is still a step
    // The last Part still can't be deleted.
    Document one = sphere(reg);
    CHECK(failed(call(reg, one, "part_delete")));
}

TEST(mcp_batch_with_part_commands_rolls_back_to_the_exact_scene) {
    CommandRegistry reg;
    Document d = threeParts(reg);
    d.selectPart(1);
    const std::string names = partNames(d);
    const uint64_t start = sceneHash(d, HashScope::Everything);
    const int active = d.activePart;
    const size_t depth = d.undo.undoCount();
    // A Boolean chain, as in the report: cutters appended, then a failing step.
    const Json r = call(reg, d, "batch",
                        batchOf({{"part_append", R"({"type":"cube","name":"Cutter"})"},
                                 {"part_append", R"({"type":"sphere"})"},
                                 {"part_rename", R"({"index":0,"to":"Body"})"},
                                 {"part_delete", R"({"name":"Cylinder"})"},
                                 {"stroke", kBadStroke}}));
    CHECK(failed(r));
    CHECK(structured(r)["rolled_back"].asBool() && structured(r)["verified"].asBool());
    CHECK(text(r).find("ROLLBACK INCOMPLETE") == std::string::npos);
    CHECK(partNames(d) == names && d.activePart == active);
    CHECK(sceneHash(d, HashScope::Everything) == start);
    CHECK(d.undo.undoCount() == depth);
    // The same batch without the failure is one undo step, and one redo.
    const Json ok = call(reg, d, "batch",
                         batchOf({{"part_append", R"({"type":"cube","name":"Cutter"})"},
                                  {"part_append", R"({"type":"sphere"})"},
                                  {"part_rename", R"({"index":0,"to":"Body"})"},
                                  {"part_delete", R"({"name":"Cylinder"})"}}));
    CHECK(!failed(ok));
    const std::string after = partNames(d);
    const uint64_t done = sceneHash(d, HashScope::Everything);
    CHECK(d.partCount() == 4 && d.parts[0].name == "Body" && d.findPart("Cylinder") < 0);
    CHECK(!failed(call(reg, d, "undo")));
    CHECK(partNames(d) == names && sceneHash(d, HashScope::Everything) == start);
    CHECK(!failed(call(reg, d, "redo")));
    CHECK(partNames(d) == after && sceneHash(d, HashScope::Everything) == done);
}

TEST(mcp_batch_rolls_back_a_deleted_active_part_and_an_edit_of_it) {
    CommandRegistry reg;
    Document d = threeParts(reg);
    const std::string names = partNames(d);
    const uint64_t start = sceneHash(d, HashScope::Everything);
    const Json r = call(reg, d, "batch",
                        batchOf({{"stroke", kStroke}, {"part_delete", "{}"}, {"stroke", kStroke}, {"part_rename", R"({"to":"X"})"},
                                 {"part_select", R"({"index":0})"}, {"stroke", kBadStroke}}));
    CHECK(failed(r) && structured(r)["verified"].asBool());
    CHECK(partNames(d) == names && d.activePart == 0);
    CHECK(sceneHash(d, HashScope::Everything) == start);
}

TEST(mcp_checkpoint_restore_across_a_part_delete_and_rename) {
    CommandRegistry reg;
    Document d = threeParts(reg);
    const std::string names = partNames(d);
    const uint64_t start = sceneHash(d, HashScope::Everything);
    save(reg, d, "before");
    CHECK(!failed(call(reg, d, "part_rename", R"({"to":"Head"})")));
    CHECK(!failed(call(reg, d, "part_delete", R"({"name":"Cube"})")));
    CHECK(!failed(call(reg, d, "part_append", R"({"type":"cone"})")));
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"before"})")));
    CHECK(partNames(d) == names && sceneHash(d, HashScope::Everything) == start);
}

TEST(mcp_a_deleted_part_counts_against_the_undo_budget) {
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "part_append", R"({"type":"sphere","segments":6})")));
    CHECK(!failed(call(reg, d, "subdivide")));
    const size_t before = d.undo.undoBytes();
    d.selectPart(1);
    CHECK(!failed(call(reg, d, "subdivide")));
    CHECK(!failed(call(reg, d, "subdivide")));
    CHECK(!failed(call(reg, d, "part_delete", R"({"index":1})")));
    CHECK(d.undo.undoBytes() > before + d.partMesh(0).triangleCount()); // (the Part's mesh is held by the step)
}

TEST(mcp_tool_text_does_not_promise_more_than_undo_does) {
    CommandRegistry reg;
    Document d;
    std::string all;
    Json list;
    std::string err;
    CHECK(Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})"), list, err));
    for (const Json& t : list["result"]["tools"].items()) all += t["name"].asString() + ": " + t["description"].asString() + "\n";
    CHECK(all.find("part_delete: Delete a Part (not undoable)") == std::string::npos);
    Json init;
    CHECK(Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":2,"method":"initialize","params":{}})"), init, err));
    const std::string& how = init["result"]["instructions"].asString();
    CHECK(how.find("nearly every tool call is one undo step") != std::string::npos);
    CHECK(how.find("; every tool call is one undo step") == std::string::npos);
}

namespace {

// A folder of its own for a test's files, gone with it. (generic_string: a Windows path in JSON needs no escaping)
struct TempFolder {
    std::filesystem::path path;
    explicit TempFolder(const char* name) : path(std::filesystem::temp_directory_path() / name) {
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
    }
    ~TempFolder() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
    std::string file(const std::string& name) const { return (path / name).generic_string(); }
};

std::string pathArg(const std::string& path, const char* extra = "") { return R"({"path":")" + path + "\"" + extra + "}"; }

} // namespace

// #266: a file is loaded through a scratch Document, whose own history being cleared must not count as this one's.
TEST(mcp_batch_rolls_back_a_part_appended_from_a_file_of_every_format) {
    CommandRegistry reg;
    const TempFolder folder("sf_266_formats");
    Document cutter = sphere(reg);
    CHECK(!failed(call(reg, cutter, "save_obj", pathArg(folder.file("cutter.obj")))));
    CHECK(!failed(call(reg, cutter, "save_project", pathArg(folder.file("cutter.sfproj")))));
    CHECK(!failed(call(reg, cutter, "export_glb", pathArg(folder.file("cutter.glb")))));
    CHECK(!failed(call(reg, cutter, "export_stl", pathArg(folder.file("cutter.stl")))));
    CHECK(!failed(call(reg, cutter, "export_ply", pathArg(folder.file("cutter.ply")))));
    CHECK(!failed(call(reg, cutter, "export_fbx", pathArg(folder.file("cutter.fbx")))));
    CHECK(!failed(call(reg, cutter, "export_usd", pathArg(folder.file("cutter.usda")))));
    CHECK(!failed(call(reg, cutter, "part_append", R"({"type":"cube"})")));
    CHECK(!failed(call(reg, cutter, "save_obj", pathArg(folder.file("two.obj"))))); // several objects: a Part each
    for (const char* name : {"cutter.obj", "cutter.sfproj", "cutter.glb", "cutter.stl", "cutter.ply", "cutter.fbx", "cutter.usda", "two.obj"}) {
        Document d = threeParts(reg);
        d.selectPart(1);
        save(reg, d, "start");
        const std::string names = partNames(d);
        const uint64_t start = sceneHash(d, HashScope::Everything);
        const std::string append = pathArg(folder.file(name), R"(,"keep_winding":true)");
        const Json r = call(reg, d, "batch",
                            batchOf({{"part_append", append.c_str()},
                                     {"part_delete", R"({"name":"Cylinder"})"}, // (what follows the append comes back too)
                                     {"stroke", kBadStroke}}));
        const bool good = failed(r) && structured(r)["steps"][0]["ok"].asBool() && structured(r)["steps"][1]["ok"].asBool() &&
                          structured(r)["rolled_back"].asBool() && partNames(d) == names && d.activePart == 1 &&
                          sceneHash(d, HashScope::Everything) == start;
        if (!good) std::printf("  %s: %s\n", name, text(r).c_str());
        CHECK(good);
        // The same append outside a batch leaves the checkpoints made before it reachable.
        CHECK(!failed(call(reg, d, "part_append", append)));
        CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"start"})")));
        CHECK(partNames(d) == names && sceneHash(d, HashScope::Everything) == start);
    }
}

TEST(mcp_batch_rolls_back_a_boolean_chain_with_cutters_from_files) {
    CommandRegistry reg;
    const TempFolder folder("sf_266_chain");
    Document cutter;
    CHECK(!failed(call(reg, cutter, "new_sphere", R"({"subdivisions":3})")));
    CHECK(!failed(call(reg, cutter, "transform", R"({"scale":"0.5","translate":"0.8,0,0"})")));
    const std::string obj = folder.file("cutter.obj"), stl = folder.file("cutter.stl");
    CHECK(!failed(call(reg, cutter, "save_obj", pathArg(obj))));
    CHECK(!failed(call(reg, cutter, "export_stl", pathArg(stl))));
    Document d = threeParts(reg);
    const std::string names = partNames(d);
    const uint64_t start = sceneHash(d, HashScope::Everything);
    const std::string fromObj = pathArg(obj, R"(,"name":"Cut A","unit":"m","keep_winding":true)");
    const std::string fromStl = pathArg(stl, R"(,"name":"Cut B")");
    const std::initializer_list<std::pair<const char*, const char*>> chain = {
        {"part_append", fromObj.c_str()},
        {"boolean_parts", R"({"op":"subtract","a":"Sphere","b":"Cut A"})"},
        {"part_rename", R"({"to":"Body"})"},
        {"part_append", fromStl.c_str()},
        {"boolean_parts", R"({"op":"subtract","a":"Body","b":"Cut B"})"},
        {"part_delete", R"({"name":"Cut A"})"},
        {"boolean_parts", R"({"op":"subtract","a":"Body","b":"Not there"})"}};
    const Json r = call(reg, d, "batch", batchOf(chain));
    CHECK(failed(r));
    if (int(structured(r)["failed_index"].asNumber()) != 7 || !structured(r)["rolled_back"].asBool()) std::printf("  %s\n", text(r).c_str());
    CHECK(int(structured(r)["failed_index"].asNumber()) == 7); // (everything before it did its work)
    CHECK(structured(r)["rolled_back"].asBool() && structured(r)["verified"].asBool());
    CHECK(partNames(d) == names && d.partCount() == 3);
    for (const Part& p : d.parts) CHECK(p.visible); // the Boolean's hidden inputs are shown again
    CHECK(sceneHash(d, HashScope::Everything) == start);
}

// A scratch Document (an import, a thumbnail, another scene) must not touch this one's marks; its own new scene must.
TEST(mcp_checkpoints_survive_another_documents_new_scene) {
    CommandRegistry reg;
    Document d = sphere(reg);
    save(reg, d, "here");
    CHECK(!failed(call(reg, d, "mask_all")));
    Document other = sphere(reg);
    CHECK(!failed(call(reg, other, "new_sphere", R"({"subdivisions":1})")));
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"here"})")));
    CHECK(!failed(call(reg, d, "new_sphere", R"({"subdivisions":4})")));
    expectRefused(reg, d, "here", "cleared");
}

TEST(mcp_batch_says_before_it_runs_that_a_command_cannot_be_undone) {
    CommandRegistry reg;
    ai::registerAiCommands(reg, [] { return ai::AiSettings::defaults(ai::AiSettings::Provider::Free); }); // (as sculptforge-cli --mcp)
    for (const char* name : {"new_sphere", "new_plane", "new_head", "new_starter_mesh", "new_bench_sphere",
                             "new_parametric_head", "parametric_head_from_landmarks", "open", "open_obj", "open_project",
                             "bridge_import", "image_to_3d", "text_to_3d", "part_merge_down", "part_merge_visible",
                             "part_split_groups", "part_split_parts", "mesh_to_splats", "splat_clear"}) {
        Document d = threeParts(reg);
        const uint64_t start = sceneHash(d, HashScope::Everything);
        const Json r = call(reg, d, "batch", batchOf({{"mask_all", "{}"}, {name, "{}"}}));
        CHECK(failed(r));
        CHECK(text(r).find(std::string("command 2 (") + name + ")") == 0 && text(r).find("Nothing ran") != std::string::npos);
        CHECK(text(r).find("stop_on_error=false") != std::string::npos);
        CHECK(sceneHash(d, HashScope::Everything) == start);
    }
    // Asked for without a rollback, it runs.
    Document d = threeParts(reg);
    CHECK(!failed(call(reg, d, "batch", batchOf({{"part_merge_down", "{}"}, {"mask_all", "{}"}}, R"(,"stop_on_error":false)"))));
    CHECK(d.partCount() == 2);
    // Every command whose own description says it can't be undone, or that it starts a new scene, is refused.
    for (const Command& c : reg.all()) {
        const auto says = [&](const char* words) { return c.description.find(words) != std::string::npos; };
        if (!says("(not undoable)") && c.description.rfind("New scene", 0) != 0 && c.description.rfind("Replace the scene", 0) != 0 &&
            !says("replacing the scene"))
            continue;
        const Json r = call(reg, d, "batch", batchOf({{c.name.c_str(), "{}"}}));
        if (text(r).find("Nothing ran") == std::string::npos) std::printf("  %s: %s\n", c.name.c_str(), text(r).c_str());
        CHECK(text(r).find("Nothing ran") != std::string::npos);
    }
}

TEST(mcp_batch_looks_into_a_macro_before_it_runs) {
    CommandRegistry reg;
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "sf_batch_macro";
    std::filesystem::create_directories(dir);
    const auto macro = [&](const char* file, const char* body) {
        std::ofstream(dir / file) << body;
        return R"({"path":")" + (dir / file).generic_string() + R"("})";
    };
    const std::string scene = macro("scene.sfmacro", "mask_all\nnew_sphere subdivisions=2\n");
    const std::string mask = macro("mask.sfmacro", "mask_all\nmask_invert\n");
    Document d = threeParts(reg);
    const uint64_t start = sceneHash(d, HashScope::Everything);
    const Json r = call(reg, d, "batch", batchOf({{"mask_all", "{}"}, {"macro_run", scene.c_str()}}));
    CHECK(failed(r) && text(r).find("Nothing ran") != std::string::npos && text(r).find("runs new_sphere") != std::string::npos);
    CHECK(sceneHash(d, HashScope::Everything) == start);
    // A macro of undoable steps runs, and rolls back with the rest.
    const Json back = call(reg, d, "batch", batchOf({{"macro_run", mask.c_str()}, {"stroke", kBadStroke}}));
    CHECK(failed(back) && structured(back)["rolled_back"].asBool());
    CHECK(sceneHash(d, HashScope::Everything) == start);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

TEST(mcp_batch_takes_back_parts_and_visibility_that_are_no_undo_steps) {
    CommandRegistry reg;
    const std::initializer_list<std::pair<const char*, const char*>> commands = {
        {"forgesphere_new", "{}"},
        {"vdm_new_plane", "{}"},
        {"mannequin_insert", "{}"},
        {"part_visibility", R"({"index":1,"visible":false})"},
        {"part_solo", "{}"},
        {"part_shading", R"({"mode":"flat"})"},
        {"part_folder_new", R"({"folder":"Kit"})"},
        {"part_folder_visibility", R"({"folder":"Props","visible":false})"}};
    for (const auto& [name, args] : commands) {
        Document d = threeParts(reg);
        const std::string names = partNames(d);
        const uint64_t start = sceneHash(d, HashScope::Everything);
        const Json r = call(reg, d, "batch", batchOf({{"mask_all", "{}"}, {name, args}, {"mask_invert", "{}"}, {"stroke", kBadStroke}}));
        const bool good = failed(r) && structured(r)["rolled_back"].asBool() && partNames(d) == names && d.activePart == 0 &&
                          sceneHash(d, HashScope::Everything) == start;
        if (!good) std::printf("  %s: %s\n", name, text(r).c_str());
        CHECK(good);
    }
}

// Flat shading and the Part folders are not undo steps: a checkpoint used to refuse to go back after one. (Glass, Hide and Solo are;
// they are in the list to go along with the others.)
TEST(mcp_checkpoint_restore_covers_what_is_no_undo_step) {
    const std::pair<const char*, const char*> changes[] = {{"part_shading", R"({"mode":"flat"})"},
                                                           {"part_glass", R"({"preset":"glass"})"},
                                                           {"part_visibility", R"({"index":1,"visible":false})"},
                                                           {"part_solo", "{}"},
                                                           {"part_folder_new", R"({"folder":"Mane"})"},
                                                           {"part_set_folder", R"({"index":0,"folder":"Props"})"}};
    for (const auto& [name, args] : changes) {
        CommandRegistry reg;
        Document d = threeParts(reg);
        CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"start"})")));
        const uint64_t start = sceneHash(d, HashScope::Everything);
        const std::string names = partNames(d);
        CHECK(!failed(call(reg, d, "stroke", kStroke)));
        CHECK(!failed(call(reg, d, name, args)));
        CHECK(sceneHash(d, HashScope::Everything) != start);
        CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"start"})")));
        CHECK(partNames(d) == names); // (a folder pulls its Parts together: the order comes back too)
        CHECK(sceneHash(d, HashScope::Everything) == start);
    }
    // A restore that fails leaves the look as it was too.
    CommandRegistry reg;
    Document d = sphere(reg);
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"start"})")));
    d.undo.byteBudget = 1;
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    CHECK(!failed(call(reg, d, "part_shading", R"({"mode":"flat"})")));
    const uint64_t before = sceneHash(d, HashScope::Everything);
    CHECK(failed(call(reg, d, "checkpoint_restore", R"({"name":"start"})")));
    CHECK(sceneHash(d, HashScope::Everything) == before);
}

// Redo after going back brings the strokes back, and what was hidden, not the shading, folders and order the restore took back: the reply says so.
TEST(mcp_checkpoint_restore_says_what_undo_does_not_bring_back) {
    const std::string limit = "neither undo nor redo brings those changes back";
    CommandRegistry reg;
    Document d = threeParts(reg);
    CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"start"})")));
    Json r = call(reg, d, "checkpoint_restore", R"({"name":"start"})");
    CHECK(!failed(r) && text(r).find("Already at checkpoint") == 0 && text(r).find(limit) == std::string::npos);
    CHECK(!r["result"]["structuredContent"]["parts_list_restored"].asBool());

    // Only the list changed: no steps, and still something was put back. The file on disk may hold it: unsaved again.
    CHECK(!failed(call(reg, d, "part_set_folder", R"({"index":0,"folder":"Props"})")));
    d.markClean();
    r = call(reg, d, "checkpoint_restore", R"({"name":"start"})");
    CHECK(!failed(r) && text(r).find("Already at") == std::string::npos && text(r).find(limit) != std::string::npos);
    CHECK(text(r).find("the steps back") == std::string::npos);
    CHECK(r["result"]["structuredContent"]["parts_list_restored"].asBool());
    CHECK(d.dirty());

    // A stroke and flat shading: redo brings the stroke back, the shading stays, as the reply said.
    const Shading was = d.parts[0].shading;
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    const uint64_t stroked = sceneHash(d, HashScope::Everything);
    CHECK(!failed(call(reg, d, "part_shading", R"({"mode":"flat"})")));
    CHECK(d.parts[0].shading != was);
    r = call(reg, d, "checkpoint_restore", R"({"name":"start"})");
    CHECK(!failed(r) && text(r).find("1 step undone") != std::string::npos && text(r).find("redo brings the steps back") != std::string::npos);
    CHECK(text(r).find(limit) != std::string::npos);
    CHECK(!failed(call(reg, d, "redo", "{}")));
    CHECK(sceneHash(d, HashScope::Everything) == stroked && d.parts[0].shading == was);

    // A stroke alone: nothing else to say.
    CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"start"})")));
    CHECK(!failed(call(reg, d, "stroke", kStroke)));
    r = call(reg, d, "checkpoint_restore", R"({"name":"start"})");
    CHECK(!failed(r) && text(r).find(limit) == std::string::npos);

    // Hide and Solo are steps of their own: the reply promises redo, and redo keeps the promise.
    for (const auto& [name, args] : {std::pair{"part_visibility", R"({"index":1,"visible":false})"}, std::pair{"part_solo", "{}"}}) {
        CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"shown"})")));
        const uint64_t shown = sceneHash(d, HashScope::Everything);
        CHECK(!failed(call(reg, d, name, args)));
        const uint64_t hidden = sceneHash(d, HashScope::Everything);
        CHECK(hidden != shown);
        r = call(reg, d, "checkpoint_restore", R"({"name":"shown"})");
        CHECK(!failed(r) && sceneHash(d, HashScope::Everything) == shown);
        CHECK(text(r).find("1 step undone") != std::string::npos && text(r).find("redo brings the steps back") != std::string::npos);
        CHECK(text(r).find(limit) == std::string::npos && !r["result"]["structuredContent"]["parts_list_restored"].asBool());
        CHECK(!failed(call(reg, d, "redo", "{}")));
        CHECK(sceneHash(d, HashScope::Everything) == hidden);
        // A restore that goes forward says undo, and undo takes it back.
        CHECK(!failed(call(reg, d, "checkpoint_save", R"({"name":"later"})")));
        CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"shown"})")));
        r = call(reg, d, "checkpoint_restore", R"({"name":"later"})");
        CHECK(!failed(r) && text(r).find("undo takes the steps back") != std::string::npos);
        CHECK(!failed(call(reg, d, "undo", "{}")));
        CHECK(sceneHash(d, HashScope::Everything) == shown);
        CHECK(!failed(call(reg, d, "checkpoint_restore", R"({"name":"shown"})")));
    }
}
