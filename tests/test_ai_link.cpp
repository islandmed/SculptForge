// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Live mode's security (link/AiLink.h, link/AiLinkSession.h): requests before approval are refused, a wrong code is
// refused (and three close the connection), the socket and its folder are this user's only, a disconnect is seen
// at once, the policy asks before files outside the project / overwrites / scripts / network and refuses packs,
// and the message parser survives garbage. Plus the agent tools (core/AgentTools.h).
#include "TestHarness.h"

#include "cli/McpAttach.h"
#include "cli/McpBatch.h"
#include "cli/McpServer.h"
#include "cli/McpTools.h"
#include "core/Commands.h"
#include "core/Json.h"
#include "link/AiLink.h"
#include "link/AiLinkSession.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <sstream>
#include <thread>
#include <vector>
#ifndef _WIN32
#include <unistd.h>
#endif

using namespace sf;
using namespace sf::link;

namespace {

using Kind = AiLinkSession::Step::Kind;

std::string call(int id, const std::string& name, const std::string& args = "{}") {
    return R"({"jsonrpc":"2.0","id":)" + std::to_string(id) + R"(,"method":"tools/call","params":{"name":")" + name +
           R"(","arguments":)" + args + "}}";
}

AiLinkSession paired() {
    AiLinkSession s("123456");
    s.handle(R"({"hello":"sculptforge-live","v":1,"client":"Test"})", 0.0);
    s.handle(R"({"pair":"123456"})", 0.0);
    return s;
}

std::string scratchDir(const char* name) {
    const std::string d = tempPath(name);
    std::error_code ec;
    std::filesystem::remove_all(d, ec);
    std::filesystem::create_directories(d, ec);
    return d;
}

} // namespace

TEST(ai_link_refuses_requests_before_approval) {
    AiLinkSession s("482913");
    // No hello: closed.
    AiLinkSession rude("482913");
    CHECK(rude.handle(call(1, "mesh_info"), 0.0).kind == Kind::Close);
    CHECK(rude.state() == AiLinkSession::State::Closed);

    const auto hello = s.handle(R"({"hello":"sculptforge-live","v":1,"client":"Claude Code\u0007\n"})", 0.0);
    CHECK(hello.kind == Kind::ShowApproval);
    CHECK(s.client() == "Claude Code"); // control characters dropped: the dialog shows data, not markup
    // Waiting for approval: tool calls are refused, never run.
    for (const char* tool : {"mesh_info", "save_project", "macro_run"}) {
        const auto st = s.handle(call(2, tool), 0.0);
        CHECK(st.kind == Kind::Reply);
        CHECK(st.reply.find("-32001") != std::string::npos);
    }
    CHECK(s.state() == AiLinkSession::State::Pairing);
}

TEST(ai_link_wrong_code_refused) {
    AiLinkSession s("482913");
    s.handle(R"({"hello":"sculptforge-live","v":1})", 0.0);
    auto st = s.handle(R"({"pair":"000000"})", 0.0);
    CHECK(st.kind == Kind::Reply && st.reply.find("\"paired\":false") != std::string::npos);
    CHECK(s.attemptsLeft() == 2);
    CHECK(s.handle(call(1, "mesh_info"), 0.0).reply.find("-32001") != std::string::npos);
    st = s.handle(R"({"pair":"48291"})", 0.0); // a prefix isn't the code
    CHECK(s.attemptsLeft() == 1);
    st = s.handle(R"({"pair":"999999"})", 0.0);
    CHECK(st.kind == Kind::Close); // three wrong codes: the connection closes
    CHECK(s.state() == AiLinkSession::State::Closed);
    // The right code after that changes nothing.
    CHECK(s.handle(R"({"pair":"482913"})", 0.0).kind == Kind::None);

    AiLinkSession ok("482913");
    ok.handle(R"({"hello":"sculptforge-live","v":1})", 0.0);
    CHECK(ok.handle(R"({"pair":"482 913"})", 0.0).reply.find(R"({"paired":true,"resume":")") == 0);
    CHECK(ok.state() == AiLinkSession::State::Paired);

    AiLinkSession denied("482913");
    denied.handle(R"({"hello":"sculptforge-live","v":1})", 0.0);
    CHECK(denied.deny().find("declined") != std::string::npos);
    CHECK(denied.handle(call(1, "mesh_info"), 0.0).kind == Kind::None);

    CHECK(sameCode("123456", "123456"));
    CHECK(!sameCode("", "123456"));
    CHECK(!sameCode("1234567", "123456"));
    const std::string a = makePairingCode(), b = makePairingCode();
    CHECK(a.size() == 6 && a.find_first_not_of("0123456789") == std::string::npos);
    CHECK(a != b || makePairingCode() != a); // (one in a million twice in a row)
}

TEST(ai_link_paired_requests_and_rate_limit) {
    AiLinkSession s = paired();
    CHECK(s.state() == AiLinkSession::State::Paired);
    auto st = s.handle(R"({"jsonrpc":"2.0","id":7,"method":"tools/list"})", 0.0);
    CHECK(st.kind == Kind::ListTools);
    st = s.handle(call(8, "stroke", R"({"points":"0,0,0","radius":0.1,"invert":true,"nested":{"a":[1,2]}})"), 0.0);
    CHECK(st.kind == Kind::Execute);
    CHECK(st.call.name == "stroke");
    CHECK(std::get<double>(st.call.args.at("radius")) == 0.1);
    CHECK(std::get<bool>(st.call.args.at("invert")));
    CHECK(std::get<std::string>(st.call.args.at("nested")) == R"({"a":[1,2]})"); // data, as text
    CHECK(s.handle(R"({"jsonrpc":"2.0","id":9,"method":"resources/list"})", 0.0).reply.find("-32601") != std::string::npos);
    // A burst past the bucket: refused with "slow down"; time refills it.
    int limited = 0;
    for (int i = 0; i < 40; ++i)
        if (s.handle(call(100 + i, "mesh_info"), 1.0).reply.find("slow down") != std::string::npos) ++limited;
    CHECK(limited > 0);
    CHECK(s.handle(call(200, "mesh_info"), 10.0).kind == Kind::Execute);
}

TEST(ai_link_policy) {
    CommandRegistry reg;
    const std::string project = scratchDir("sf_ai_link_policy");
    const std::string elsewhere = scratchDir("sf_ai_link_elsewhere");
    { std::ofstream(project + "/old.glb") << "x"; }
    AiLinkPolicy p;
    p.projectDir = project;
    auto verdict = [&](const std::string& name, const Args& a) { return p.classify(reg.find(name), name, a).verdict; };

    CHECK(AiLinkPolicy::hidden("pack_install") && AiLinkPolicy::hidden("ai_features"));
    CHECK(verdict("pack_install", {{"path", project + "/p.sfpack"}}) == AiVerdict::Deny);
    CHECK(verdict("mesh_info", {}) == AiVerdict::Allow);
    CHECK(p.classify(nullptr, "viewport_image", {}).verdict == AiVerdict::Allow);
    // Files: inside the project folder fine, a new file there fine, an existing one asks (overwrite).
    CHECK(verdict("export_glb", {{"path", project + "/new.glb"}}) == AiVerdict::Allow);
    CHECK(verdict("export_glb", {{"path", std::string("relative.glb")}}) == AiVerdict::Allow);
    CHECK(verdict("export_glb", {{"path", project + "/old.glb"}}) == AiVerdict::Confirm);
    // Forge Notes writes a folder: a new one in the project is fine, outside it or over an earlier page asks.
    CHECK(verdict("export_forge_notes", {{"folder", project + "/notes"}}) == AiVerdict::Allow);
    CHECK(verdict("export_forge_notes", {{"folder", elsewhere + "/notes"}}) == AiVerdict::Confirm);
    std::filesystem::create_directories(project + "/round1");
    { std::ofstream(project + "/round1/notes.html") << "x"; }
    CHECK(verdict("export_forge_notes", {{"folder", project + "/round1"}}) == AiVerdict::Confirm);
    // ... and the earlier version it reads for before / after is a read: outside the project it asks.
    CHECK(verdict("export_forge_notes", {{"folder", project + "/notes"}, {"compare", elsewhere + "/v1.glb"}}) == AiVerdict::Confirm);
    CHECK(verdict("export_forge_notes", {{"folder", project + "/notes"}, {"compare", project + "/old.glb"}}) == AiVerdict::Allow);
    // Outside it (or escaping it with ..): asks, reading or writing.
    CHECK(verdict("export_glb", {{"path", elsewhere + "/x.glb"}}) == AiVerdict::Confirm);
    CHECK(verdict("open", {{"path", elsewhere + "/x.obj"}}) == AiVerdict::Confirm);
    CHECK(verdict("open", {{"path", project + "/../sf_ai_link_elsewhere/x.obj"}}) == AiVerdict::Confirm);
    // A picked file (or folder) is the user's choice.
    p.addPicked(elsewhere + "/x.obj");
    CHECK(verdict("open", {{"path", elsewhere + "/x.obj"}}) == AiVerdict::Allow);
    CHECK(verdict("open", {{"path", elsewhere + "/y.obj"}}) == AiVerdict::Confirm);
    // Programs and dot-files: always asked, even inside the project.
    CHECK(verdict("export_glb", {{"path", project + "/run.sh"}}) == AiVerdict::Confirm);
    CHECK(verdict("export_glb", {{"path", project + "/.bashrc"}}) == AiVerdict::Confirm);
    // Saving over the project, scripts, network, deleting library files.
    CHECK(verdict("save_project", {}) == AiVerdict::Confirm);
    CHECK(verdict("macro_run", {{"name", std::string("x")}}) == AiVerdict::Confirm);
    CHECK(AiLinkPolicy{}.classify(reg.find("mesh_info"), "image_to_3d", {}).verdict == AiVerdict::Confirm);
    CHECK(verdict("brush_delete", {{"name", std::string("x")}}) == AiVerdict::Confirm);
    CHECK(AiLinkPolicy{}.classify(reg.find("mesh_info"), "brush_set_delete", {}).verdict == AiVerdict::Confirm); // (an app command)
    CHECK(AiLinkPolicy{}.classify(reg.find("mesh_info"), "anything", {{"url", std::string("http://x")}}).verdict == AiVerdict::Confirm);
    // No project: a relative path can't be placed, so it asks.
    AiLinkPolicy none;
    CHECK(none.classify(reg.find("export_glb"), "export_glb", {{"path", std::string("a.glb")}}).verdict == AiVerdict::Confirm);
    // The reason the tool gets stays English; the app shows the template through tr() with the path filled in.
    const AiDecision out = none.classify(reg.find("export_glb"), "export_glb", {{"path", std::string("/elsewhere/a.glb")}});
    CHECK(out.format != nullptr && std::string(out.format).find("%s") != std::string::npos);
    CHECK(out.reason.find("a.glb") != std::string::npos);
    CHECK(out.reason.find("%s") == std::string::npos);
    CHECK(out.reason.find("outside the project folder") != std::string::npos);
    CHECK(out.subject.find("a.glb") != std::string::npos);
}

// Reconnect (owner-approved narrow form): a 128-bit secret issued at approval, one try, before its deadline, constant-
// time compare; anything else gets the Approve dialog as a new link would.
TEST(ai_link_resume_secret_rules) {
    const std::string a = makeResumeSecret(), b = makeResumeSecret();
    CHECK(a.size() == 32 && a.find_first_not_of("0123456789abcdef") == std::string::npos);
    CHECK(a != b);
    CHECK(sameSecret(a, a) && !sameSecret(b, a) && !sameSecret(a.substr(0, 31), a) && !sameSecret(a + "0", a));
    CHECK(!sameSecret("", "")); // no secret never matches

    AiLinkSession first = paired();
    const std::string secret = first.resumeSecret();
    CHECK(secret.size() == 32);
    const auto hello = [](const std::string& resume) {
        return R"({"hello":"sculptforge-live","v":1,"client":"Test","resume":")" + resume + R"("})";
    };
    // The dropped link's client, in time: paired at once, with a new secret.
    AiLinkSession back("111111");
    back.expectResume(secret, 600.0);
    auto st = back.handle(hello(secret), 10.0);
    CHECK(st.kind == Kind::Resumed);
    CHECK(back.state() == AiLinkSession::State::Paired && back.resumed());
    CHECK(back.resumeSecret().size() == 32 && back.resumeSecret() != secret);
    CHECK(st.reply.find(back.resumeSecret()) != std::string::npos && st.reply.find(secret) == std::string::npos);
    CHECK(back.handle(call(2, "mesh_info"), 10.0).kind == Kind::Execute);

    auto refused = [&](AiLinkSession& s, const std::string& given, double now) {
        const auto r = s.handle(hello(given), now);
        CHECK(r.kind == Kind::ShowApproval); // the dialog, as for any new link
        CHECK(r.reply.find("refused") != std::string::npos);
        CHECK(s.state() == AiLinkSession::State::Pairing && !s.resumed() && s.resumeTried());
        CHECK(s.handle(call(3, "mesh_info"), now).reply.find("-32001") != std::string::npos); // nothing runs
    };
    { // a wrong secret
        AiLinkSession s("111111");
        s.expectResume(secret, 600.0);
        refused(s, makeResumeSecret(), 10.0);
    }
    { // too late
        AiLinkSession s("111111");
        s.expectResume(secret, 600.0);
        refused(s, secret, 600.5);
    }
    { // a restarted app (or Disconnect, the switch, a new pairing): nothing expected
        AiLinkSession s("111111");
        refused(s, secret, 10.0);
    }
    { // one try: a hello without it (another program) uses the expectation up too
        AiLinkSession s("111111");
        s.expectResume(secret, 600.0);
        CHECK(s.handle(R"({"hello":"sculptforge-live","v":1})", 1.0).kind == Kind::ShowApproval);
        CHECK(!s.resumeTried());
        CHECK(s.handle(hello(secret), 1.0).kind != Kind::Resumed); // (pairing now: a second hello is no hello)
        CHECK(s.state() != AiLinkSession::State::Paired);
    }
    // A link the client ends on purpose closes (the app then voids its secret).
    AiLinkSession bye = paired();
    CHECK(bye.handle(R"({"bye":true})", 0.0).kind == Kind::Close);
    CHECK(bye.state() == AiLinkSession::State::Closed);
}

// "Allow for this session": only the sculpt/edit asks may be covered; exports, deleting, files outside the project,
// overwrites, saving over the project, scripts, outside programs and the network never are.
TEST(ai_link_session_allow_classes) {
    CommandRegistry reg;
    const std::string project = scratchDir("sf_ai_link_session");
    const std::string elsewhere = scratchDir("sf_ai_link_session_out");
    { std::ofstream(project + "/old.glb") << "x"; }
    AiLinkPolicy p;
    p.projectDir = project;
    const auto cls = [&](const std::string& name, const Args& a) {
        const AiDecision d = p.classify(reg.find(name), name, a);
        CHECK(d.verdict == AiVerdict::Confirm);
        return sessionClassOf(d);
    };
    CHECK(cls("export_glb", {{"path", project + "/old.glb"}}) == nullptr);    // overwrite
    CHECK(cls("export_glb", {{"path", elsewhere + "/x.glb"}}) == nullptr);    // write outside
    CHECK(cls("export_glb", {{"path", project + "/run.sh"}}) == nullptr);     // a program
    CHECK(cls("open", {{"path", elsewhere + "/x.obj"}}) == nullptr);          // read outside
    CHECK(cls("save_project", {}) == nullptr);                                // over the project
    CHECK(cls("macro_run", {{"name", std::string("x")}}) == nullptr);         // scripts
    CHECK(cls("brush_delete", {{"name", std::string("x")}}) == nullptr);      // delete
    CHECK(AiLinkPolicy{}.classify(reg.find("mesh_info"), "image_to_3d", {}).verdict == AiVerdict::Confirm);
    for (const char* n : {"image_to_3d", "text_to_3d", "brush_ai", "brush_gallery_install", "unreal_send", "splat_train",
                          "brush_set_delete", "vdm_delete", "python_run", "script_run"})
        CHECK(sessionClassOf(AiLinkPolicy{}.classify(reg.find("mesh_info"), n, {})) == nullptr);
    CHECK(sessionClassOf(AiLinkPolicy{}.classify(reg.find("mesh_info"), "x", {{"url", std::string("http://x")}})) == nullptr);
    CHECK(sessionClassOf(AiDecision{}) == nullptr); // (an Allow isn't an ask)
    // The sculpt/edit ask: a new scene over unsaved changes.
    const AiSessionClass* scene = sessionClassOf(confirmBecause(kAskReplacesScene));
    CHECK(scene != nullptr && std::string(scene->id) == "replace_scene");
    CHECK(sessionClassById("replace_scene") == scene);
    CHECK(sessionClassById("") == nullptr && sessionClassById("export") == nullptr);
    CHECK(sessionClassOf(confirmBecause("Overwrites %s", "x")) == nullptr);
}

TEST(ai_link_message_parser_fuzz) {
    std::mt19937 rng(1234);
    const std::string seeds[] = {call(1, "mesh_info"), R"({"pair":"123456"})", R"({"hello":"sculptforge-live"})",
                                 R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})"};
    const std::string alphabet = "{}[]\":,0123456789abcdefnulltruefalse\\u \t\n\x01\xff";
    for (int round = 0; round < 3000; ++round) {
        AiLinkSession s = round % 2 ? paired() : AiLinkSession("123456");
        std::string m = seeds[size_t(round) % 4];
        const int edits = 1 + int(rng() % 8);
        for (int e = 0; e < edits; ++e) {
            const size_t at = m.empty() ? 0 : rng() % m.size();
            switch (rng() % 3) {
            case 0: m.insert(at, 1, alphabet[rng() % alphabet.size()]); break;
            case 1: if (!m.empty()) m.erase(at, 1); break;
            default: if (!m.empty()) m[at] = alphabet[rng() % alphabet.size()]; break;
            }
        }
        const auto st = s.handle(m, 0.0); // must not crash or hang
        if (round % 2 == 0) CHECK(st.kind != Kind::Execute && st.kind != Kind::ListTools); // never before approval
    }
    // Deep nesting and huge numbers of arguments are refused, not followed.
    AiLinkSession s = paired();
    CHECK(s.handle(std::string(100000, '[') + std::string(100000, ']'), 0.0).kind == Kind::Reply);
    std::string many = "{";
    for (int i = 0; i < 100; ++i) many += (i ? "," : "") + std::string("\"k") + std::to_string(i) + "\":1";
    many += "}";
    CHECK(s.handle(call(1, "mesh_info", many), 0.0).reply.find("Bad tool call") != std::string::npos);
    // A flood of garbage closes the connection.
    AiLinkSession flood("123456");
    Kind last = Kind::None;
    for (int i = 0; i < AiLinkSession::kMaxRejected; ++i) last = flood.handle("garbage", 0.0).kind;
    CHECK(last == Kind::Close);
}

#if !defined(_WIN32)
TEST(ai_link_socket_permissions_and_disconnect) {
    // A runtime folder of our own for the test (the user's real one may have the app listening).
    const std::string run = scratchDir("sf_ai_link_run");
    const char* old = std::getenv("XDG_RUNTIME_DIR");
    const std::string saved = old ? old : "";
    setenv("XDG_RUNTIME_DIR", run.c_str(), 1);
    std::string err;
    const std::string endpoint = aiLinkEndpoint(err);
    CHECK(!endpoint.empty());
    const std::string folder = std::filesystem::path(endpoint).parent_path().string(); // run/sculptforge, or the
    CHECK(aiLinkFileMode(folder) == 0700);                                                // short /tmp one (macOS)

    AiLinkListener listener;
    CHECK(listener.open(endpoint, err));
    CHECK(aiLinkFileMode(endpoint) == 0600);
    // A second listener on the same endpoint (another window) is refused while the first one lives.
    AiLinkListener second;
    CHECK(!second.open(endpoint, err));
    { // (its probe connection, already closed, waits in the first one's queue)
        AiLinkConn probe;
        CHECK(listener.accept(probe, 2000));
        std::string none;
        CHECK(probe.readLine(none, 2000) == -1);
    }

    AiLinkConn client, server;
    CHECK(aiLinkConnect(client, endpoint, err));
    bool refused = true;
    CHECK(listener.accept(server, 2000, &refused));
    CHECK(!refused); // same user
    CHECK(client.writeLine(R"({"hello":"sculptforge-live"})"));
    std::string line;
    CHECK(server.readLine(line, 2000) == 1 && line == R"({"hello":"sculptforge-live"})");
    // A line longer than the limit closes the connection.
    std::thread big([&] { client.writeLine(std::string(kAiLinkMaxLine + 10, 'x')); }); // (fails once the app closes)
    CHECK(server.readLine(line, 2000) == -1);
    big.join();
    CHECK(!server.valid());
    // Disconnect: the other side sees it at once.
    AiLinkConn c2, s2;
    CHECK(aiLinkConnect(c2, endpoint, err));
    CHECK(listener.accept(s2, 2000));
    s2.shutdown();
    s2.close();
    CHECK(c2.readLine(line, 2000) == -1);

    // A folder opened to others is closed again; one that isn't a folder is refused.
    std::filesystem::permissions(folder, std::filesystem::perms::all);
    listener.close();
    CHECK(!aiLinkEndpoint(err).empty());
    CHECK(aiLinkFileMode(folder) == 0700);
    std::filesystem::remove_all(folder);
    { std::ofstream(folder) << "x"; }
    CHECK(aiLinkEndpoint(err).empty());
    std::filesystem::remove(folder);
    // The socket file is gone after close; nobody's listening: the CLI says so.
    CHECK(aiLinkFileMode(endpoint) == -1);
    AiLinkConn c3;
    CHECK(!aiLinkConnect(c3, endpoint, err));
    if (old) setenv("XDG_RUNTIME_DIR", saved.c_str(), 1);
    else unsetenv("XDG_RUNTIME_DIR");
}

TEST(ai_link_long_runtime_folder_still_listens) {
    // macOS: $TMPDIR (and so test folders) is long, and a socket path must fit sun_path (104 bytes there).
    const std::string run = scratchDir("sf_ai_link_long_runtime_folder_padding_padding_padding_padding_padding_padding");
    const char* old = std::getenv("XDG_RUNTIME_DIR");
    const std::string saved = old ? old : "";
    setenv("XDG_RUNTIME_DIR", run.c_str(), 1);
    std::string err;
    const std::string endpoint = aiLinkEndpoint(err);
    CHECK(!endpoint.empty() && endpoint.size() < 100);
    CHECK(aiLinkFileMode(std::filesystem::path(endpoint).parent_path().string()) == 0700);
    AiLinkListener listener;
    CHECK(listener.open(endpoint, err));
    AiLinkConn client, server;
    CHECK(aiLinkConnect(client, endpoint, err));
    CHECK(listener.accept(server, 2000));
    listener.close();
    std::filesystem::remove(std::filesystem::path(endpoint).parent_path());
    if (old) setenv("XDG_RUNTIME_DIR", saved.c_str(), 1);
    else unsetenv("XDG_RUNTIME_DIR");
}

TEST(ai_link_attach_end_to_end) {
    // sculptforge-cli --mcp --attach against a stand-in app: live_connect waits, the code pairs, tools are forwarded.
    // (The endpoint as the app makes it: a long test folder, e.g. a worktree's shard TMPDIR, would overflow sun_path.)
    const std::string run = scratchDir("sf_ai_link_attach");
    const char* old = std::getenv("XDG_RUNTIME_DIR");
    const std::string saved = old ? old : "";
    setenv("XDG_RUNTIME_DIR", run.c_str(), 1);
    std::string err;
    const std::string endpoint = aiLinkEndpoint(err);
    if (old) setenv("XDG_RUNTIME_DIR", saved.c_str(), 1);
    else unsetenv("XDG_RUNTIME_DIR");
    AiLinkListener listener;
    CHECK(listener.open(endpoint, err));
    CommandRegistry registry;
    std::thread app([&] {
        AiLinkConn conn;
        if (!listener.accept(conn, 5000)) return;
        AiLinkSession s("314159");
        std::string line;
        while (conn.readLine(line, 5000) == 1) {
            const auto st = s.handle(line, 0.0);
            if (st.kind == Kind::ListTools) conn.writeLine(AiLinkSession::listReply(st.call.id, mcpAppToolList(registry))); // (as the window answers)
            else if (st.kind == Kind::Execute) conn.writeLine(AiLinkSession::resultReply(st.call.id, true, "ran " + st.call.name));
            else if (!st.reply.empty()) conn.writeLine(st.reply);
            if (st.kind == Kind::Close) break;
        }
    });
    std::stringstream in, out;
    in << R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"clientInfo":{"name":"Tester"}}})" << "\n"
       << R"({"jsonrpc":"2.0","id":9,"method":"tools/list"})" << "\n"      // before pairing: the whole set
       << call(2, "mesh_info") << "\n"                                   // not connected yet
       << call(3, "live_connect", R"({"code":"000000"})") << "\n"         // wrong code
       << call(4, "live_connect", R"({"code":"314159"})") << "\n"         // right code
       << call(5, "mesh_info") << "\n"
       << R"({"jsonrpc":"2.0","id":10,"method":"tools/list"})" << "\n" // paired: the window's list
       << call(8, "live_connect") << "\n"                                // already connected
       << call(6, "live_disconnect") << "\n"
       << call(7, "mesh_info") << "\n";
    runMcpAttach(in, out, endpoint, &registry);
    app.join();
    const std::string o = out.str();
    { // Each live_connect reply's isError matches what it says, and list_changed comes after the reply that caused it.
        std::map<int, Json> replies;
        int listChangedAt = -1, n = 0;
        std::istringstream lines(o);
        for (std::string l; std::getline(lines, l); ++n) {
            Json j;
            std::string perr;
            CHECK(Json::parse(l, j, perr));
            if (j["method"].asString() == "notifications/tools/list_changed" && listChangedAt < 0) listChangedAt = n;
            else if (j.has("id")) replies[int(j["id"].asNumber())] = j;
        }
        { // Clients that never refresh their tool list: the first tools/list, before any pairing, already has everything.
            std::set<std::string> names;
            for (const Json& t : replies[9]["result"]["tools"].items()) names.insert(t["name"].asString());
            for (const char* want : {"live_connect", "live_disconnect", "mesh_info", "blockout", "viewport_image", "view_set",
                                     "view_turntable", "view_closeup", "stroke_screen"})
                CHECK(names.count(want) == 1);
            CHECK(names.count("pack_install") == 0); // what the app never offers an AI tool stays out
            CHECK(names.size() > 20);
        }
        { // Live lists, before and after pairing: what a live session can call (part_list), not the headless-only history tools.
            for (int id : {9, 10}) {
                std::set<std::string> names;
                for (const Json& t : replies[id]["result"]["tools"].items()) names.insert(t["name"].asString());
                CHECK(names.count("part_list") == 1);
                CHECK(names.count("viewport_shading") == 1); // (the Lit Sphere / PBR switch: listed before pairing too)
                for (const char* gone : {"batch", "checkpoint_save", "checkpoint_list", "checkpoint_restore"})
                    CHECK(names.count(gone) == 0);
                for (const std::string& n : names) // (PanelAiLink.cpp's dispatcher: a registry command or a window tool)
                    CHECK(n == "live_connect" || n == "live_disconnect" || registry.find(n) || mcpIsLiveTool(n) || mcpIsWindowCommand(n));
            }
        }
        CHECK(replies[2]["result"]["isError"].asBool(false)); // a tool before pairing: the plain line, not a silent pairing
        CHECK(replies[2]["result"]["content"][0]["text"].asString() ==
              "Not connected to SculptForge yet: call live_connect (SculptForge must be open)");
        CHECK(replies[3]["result"]["isError"].asBool(false)); // wrong code: refused
        CHECK(!replies[4]["result"]["isError"].asBool(true)); // right code: connected
        CHECK(replies[4]["result"]["content"][0]["text"].asString().find("Connected to SculptForge") == 0);
        CHECK(!replies[8]["result"]["isError"].asBool(true)); // already connected: not an error
        CHECK(listChangedAt >= 0);
        int connectReplyAt = -1;
        std::istringstream again(o);
        n = 0;
        for (std::string l; std::getline(again, l); ++n)
            if (l.find("\"id\":4") != std::string::npos) connectReplyAt = n;
        CHECK(connectReplyAt >= 0 && listChangedAt > connectReplyAt);
    }
    CHECK(o.find("Not connected to SculptForge yet: call live_connect") != std::string::npos);
    CHECK(o.find("wrong code") != std::string::npos);
    CHECK(o.find("Connected to SculptForge") != std::string::npos);
    CHECK(o.find("ran mesh_info") != std::string::npos);
    CHECK(o.find("notifications/tools/list_changed") != std::string::npos);
    CHECK(o.rfind("Not connected to SculptForge yet") > o.find("ran mesh_info")); // after Disconnect, refused again
    CHECK(o.find("Already connected to SculptForge") != std::string::npos);
    listener.close();
    std::filesystem::remove(std::filesystem::path(endpoint).parent_path());
}

// Member bug (#21): a call that ran for minutes (export_ply of 1.6M triangles) dropped the link. The client's pings and
// cancels went unread while the call waited for the window, and nothing told a client that times a request out that
// the server was alive. Now: a ping is answered at once, progress notifications go out for a call that came with a
// progressToken, a cancel drops the answer, and the call's reply still arrives.
TEST(ai_link_attach_long_call_keeps_the_client_served) {
    const std::string run = scratchDir("sf_ai_link_long");
    const char* old = std::getenv("XDG_RUNTIME_DIR");
    const std::string saved = old ? old : "";
    setenv("XDG_RUNTIME_DIR", run.c_str(), 1);
    std::string err;
    const std::string endpoint = aiLinkEndpoint(err);
    if (old) setenv("XDG_RUNTIME_DIR", saved.c_str(), 1);
    else unsetenv("XDG_RUNTIME_DIR");
    AiLinkListener listener;
    CHECK(listener.open(endpoint, err));
    CommandRegistry registry;
    std::thread app([&] {
        AiLinkConn conn;
        if (!listener.accept(conn, 5000)) return;
        AiLinkSession s("314159");
        std::string line;
        while (conn.readLine(line, 5000) == 1) {
            const auto st = s.handle(line, 0.0);
            if (st.kind == Kind::Execute) {
                if (st.call.name == "export_ply") std::this_thread::sleep_for(std::chrono::milliseconds(900)); // the window busy
                conn.writeLine(AiLinkSession::resultReply(st.call.id, true, "ran " + st.call.name));
            } else if (!st.reply.empty()) {
                conn.writeLine(st.reply);
            }
            if (st.kind == Kind::Close) break;
        }
    });
    std::stringstream in, out;
    in << R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"clientInfo":{"name":"Tester"}}})" << "\n"
       << call(2, "live_connect", R"({"code":"314159"})") << "\n"
       << R"({"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"_meta":{"progressToken":"slow"},"name":"export_ply","arguments":{}}})" << "\n"
       << R"({"jsonrpc":"2.0","id":4,"method":"ping"})" << "\n"                                   // while id 3 runs
       << R"({"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"_meta":{"progressToken":7},"name":"export_ply","arguments":{}}})" << "\n"
       << R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":5}})" << "\n" // the client gave up on id 5
       << call(6, "mesh_info") << "\n";
    McpAttachOptions options;
    options.progressEveryMs = 100;
    runMcpAttach(in, out, endpoint, &registry, options);
    app.join();
    std::vector<Json> lines;
    {
        std::istringstream all(out.str());
        for (std::string l; std::getline(all, l);) {
            Json j;
            std::string perr;
            CHECK(Json::parse(l, j, perr));
            lines.push_back(j);
        }
    }
    auto indexOfReply = [&](int id) {
        for (size_t i = 0; i < lines.size(); ++i)
            if (lines[i].has("id") && int(lines[i]["id"].asNumber(-1)) == id) return int(i);
        return -1;
    };
    const int reply3 = indexOfReply(3), ping = indexOfReply(4);
    CHECK(reply3 >= 0 && ping >= 0);
    CHECK(ping < reply3); // the ping was answered while the call ran
    CHECK(lines[size_t(reply3)]["result"]["content"][0]["text"].asString() == "ran export_ply");
    double lastProgress = 0;
    int progress = 0;
    for (int i = 0; i < reply3; ++i)
        if (lines[size_t(i)]["method"].asString() == "notifications/progress") {
            CHECK(lines[size_t(i)]["params"]["progressToken"].asString() == "slow");
            const double p = lines[size_t(i)]["params"]["progress"].asNumber();
            CHECK(p > lastProgress); // (only ever increases)
            lastProgress = p;
            ++progress;
        }
    CHECK(progress >= 2); // a call of 0.9 s with a note every 0.1 s
    CHECK(indexOfReply(5) < 0); // cancelled: no answer
    const int reply6 = indexOfReply(6);
    CHECK(reply6 >= 0 && lines[size_t(reply6)]["result"]["content"][0]["text"].asString() == "ran mesh_info");
    listener.close();
    std::filesystem::remove(std::filesystem::path(endpoint).parent_path());
}

// A client that floods the attach side while a call runs (pings, cancels, a huge line) is held back, not buffered without
// limit: 300 pings through a queue of 8 lines are all answered, the huge line gets a parse error, the calls still run;
// and an input that closes ends the server.
TEST(ai_link_attach_bounds_what_a_client_queues) {
    {
        std::stringstream in, out; // closed input: returns at once
        CHECK(runMcpAttach(in, out, {}, nullptr) == 0);
        CHECK(out.str().empty());
    }
    const std::string run = scratchDir("sf_ai_link_flood");
    const char* old = std::getenv("XDG_RUNTIME_DIR");
    const std::string saved = old ? old : "";
    setenv("XDG_RUNTIME_DIR", run.c_str(), 1);
    std::string err;
    const std::string endpoint = aiLinkEndpoint(err);
    if (old) setenv("XDG_RUNTIME_DIR", saved.c_str(), 1);
    else unsetenv("XDG_RUNTIME_DIR");
    AiLinkListener listener;
    CHECK(listener.open(endpoint, err));
    CommandRegistry registry;
    std::thread app([&] {
        AiLinkConn conn;
        if (!listener.accept(conn, 5000)) return;
        AiLinkSession s("314159");
        std::string line;
        while (conn.readLine(line, 5000) == 1) {
            const auto st = s.handle(line, 0.0);
            if (st.kind == Kind::Execute) {
                if (st.call.name == "export_ply") std::this_thread::sleep_for(std::chrono::milliseconds(500));
                conn.writeLine(AiLinkSession::resultReply(st.call.id, true, "ran " + st.call.name));
            } else if (!st.reply.empty()) {
                conn.writeLine(st.reply);
            }
            if (st.kind == Kind::Close) break;
        }
    });
    std::stringstream in, out;
    in << R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"clientInfo":{"name":"Tester"}}})" << "\n"
       << call(2, "live_connect", R"({"code":"314159"})") << "\n"
       << call(3, "export_ply") << "\n";
    for (int i = 0; i < 300; ++i) in << R"({"jsonrpc":"2.0","id":)" << 100 + i << R"(,"method":"ping"})" << "\n";
    for (int i = 0; i < 300; ++i) in << R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":)" << 9000 + i << "}}\n";
    in << std::string(5000, 'x') << "\n" << call(4, "mesh_info") << "\n";
    McpAttachOptions options;
    options.maxQueuedLines = 8;
    options.maxLineBytes = 2000;
    runMcpAttach(in, out, endpoint, &registry, options);
    app.join();
    int pings = 0, parseErrors = 0;
    bool call3 = false, call4 = false;
    std::istringstream all(out.str());
    for (std::string l; std::getline(all, l);) {
        Json j;
        std::string perr;
        CHECK(Json::parse(l, j, perr));
        const int id = j.has("id") && j["id"].isNumber() ? int(j["id"].asNumber()) : -1;
        if (id >= 100 && id < 400) ++pings;
        else if (id == 3) call3 = true;
        else if (id == 4) call4 = j["result"]["content"][0]["text"].asString() == "ran mesh_info";
        else if (j["error"]["code"].asNumber(0) == -32700) ++parseErrors;
    }
    CHECK(pings == 300);
    CHECK(call3 && call4);
    CHECK(parseErrors == 1);
    listener.close();
    std::filesystem::remove(std::filesystem::path(endpoint).parent_path());
}

// Reconnect end to end: the attach process and a stand-in app that keeps the ticket as PanelAiLink.cpp does. A link
// that drops comes back on the next call without the dialog, once; after live_disconnect, or when the app cut the link
// ({"closed":true}), or with a restarted app, it doesn't. The secret never reaches the AI client's side of the pipe or
// a file.
TEST(ai_link_attach_reconnects_a_dropped_link) {
    const std::string run = scratchDir("sf_ai_link_resume");
    const char* old = std::getenv("XDG_RUNTIME_DIR");
    const std::string saved = old ? old : "";
    setenv("XDG_RUNTIME_DIR", run.c_str(), 1);
    std::string err;
    const std::string endpoint = aiLinkEndpoint(err);
    if (old) setenv("XDG_RUNTIME_DIR", saved.c_str(), 1);
    else unsetenv("XDG_RUNTIME_DIR");
    CommandRegistry registry;

    // The stand-in app. Each connection: a session (with the ticket of the last dropped link, if any); "drop_now"
    // drops the link (no answer: as a socket that breaks mid-call), "cut_now" is the user's Disconnect, "restart_now" a
    // restarted app (no ticket).
    struct Ticket {
        std::string secret;
        bool valid = false;
    };
    std::mutex m;
    std::vector<std::string> secrets; // every secret the app issued
    std::vector<std::string> events;  // "paired", "resumed", "refused", "approval"
    auto runApp = [&](AiLinkListener& listener, int connections) {
        Ticket ticket;
        for (int c = 0; c < connections; ++c) {
            AiLinkConn conn;
            if (!listener.accept(conn, 5000)) return;
            AiLinkSession s("314159");
            if (ticket.valid) s.expectResume(ticket.secret, 1e9);
            bool restart = false, cut = false;
            std::string line;
            while (conn.readLine(line, 5000) == 1) {
                const bool hello = s.state() == AiLinkSession::State::Hello;
                const auto st = s.handle(line, 0.0);
                if (hello) {
                    std::lock_guard lock(m);
                    events.push_back(st.kind == Kind::Resumed ? "resumed" : s.resumeTried() ? "refused" : "approval");
                    if (st.kind == Kind::Resumed || s.resumeTried()) ticket.valid = false; // (one try)
                }
                if (st.kind == Kind::Execute) {
                    if (st.call.name == "drop_now" || st.call.name == "cut_now" || st.call.name == "restart_now") {
                        restart = st.call.name == "restart_now";
                        cut = st.call.name == "cut_now";
                        if (cut) conn.writeLine(R"({"closed":true})");
                        break;
                    }
                    conn.writeLine(AiLinkSession::resultReply(st.call.id, true, "ran " + st.call.name));
                } else if (!st.reply.empty()) {
                    conn.writeLine(st.reply);
                }
                if (!s.resumeSecret().empty()) {
                    std::lock_guard lock(m);
                    if (secrets.empty() || secrets.back() != s.resumeSecret()) secrets.push_back(s.resumeSecret());
                }
                if (st.kind == Kind::Close) {
                    s = AiLinkSession("x"); // (bye: on purpose, no ticket)
                    break;
                }
            }
            ticket = {};
            if (!cut && !restart && s.state() == AiLinkSession::State::Paired) ticket = {s.resumeSecret(), true};
            conn.close();
        }
    };

    AiLinkListener listener;
    CHECK(listener.open(endpoint, err));
    std::thread app([&] { runApp(listener, 5); });
    std::stringstream in, out;
    in << R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"clientInfo":{"name":"Tester"}}})" << "\n"
       << call(2, "live_connect", R"({"code":"314159"})") << "\n"
       << call(3, "drop_now") << "\n"      // ran, then the link drops
       << call(4, "mesh_info") << "\n"     // reconnects without the dialog, then runs
       << call(5, "drop_now") << "\n"      // drops again: the new secret works once more
       << call(6, "mesh_info") << "\n"
       << call(7, "restart_now") << "\n"   // the app restarts: its ticket is gone
       << call(8, "mesh_info") << "\n"     // tries once, is refused, the app shows the Approve dialog
       << call(9, "live_connect", R"({"code":"314159"})") << "\n" // approved as a new link
       << call(10, "cut_now") << "\n"      // the user clicks Disconnect
       << call(11, "mesh_info") << "\n"    // no reconnect: live_connect first
       << call(12, "live_connect", R"({"code":"314159"})") << "\n"
       << call(13, "live_disconnect") << "\n" // on purpose from the client: no reconnect either
       << call(14, "mesh_info") << "\n";
    runMcpAttach(in, out, endpoint, &registry);
    app.join();
    listener.close();

    std::map<int, std::string> text;
    std::istringstream all(out.str());
    for (std::string l; std::getline(all, l);) {
        Json j;
        std::string perr;
        CHECK(Json::parse(l, j, perr));
        if (j.has("id")) text[int(j["id"].asNumber())] = j["result"]["content"][0]["text"].asString();
    }
    CHECK(text[3].find("dropped during this call") != std::string::npos);
    CHECK(text[4] == "ran mesh_info");
    CHECK(text[5].find("dropped during this call") != std::string::npos);
    CHECK(text[6] == "ran mesh_info");
    CHECK(text[7].find("dropped during this call") != std::string::npos);
    CHECK(text[8].find("approve again") != std::string::npos);
    CHECK(text[9].find("Connected to SculptForge") == 0);
    CHECK(text[10].find("SculptForge closed the connection") == 0); // (the user's cut: no "next call reconnects")
    CHECK(text[11].find("Not connected to SculptForge yet") == 0);
    CHECK(text[12].find("Connected to SculptForge") == 0);
    CHECK(text[14].find("Not connected to SculptForge yet") == 0);
    {
        std::lock_guard lock(m);
        const std::vector<std::string> want = {"approval", "resumed", "resumed", "refused", "approval"};
        CHECK(events == want);
        CHECK(secrets.size() >= 4);
        for (const std::string& secret : secrets) { // never on the AI client's side, never in a file
            CHECK(out.str().find(secret) == std::string::npos);
            for (const auto& f : std::filesystem::recursive_directory_iterator(run)) {
                if (!f.is_regular_file()) continue;
                std::ifstream file(f.path(), std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                CHECK(bytes.find(secret) == std::string::npos);
            }
        }
    }
    std::filesystem::remove(std::filesystem::path(endpoint).parent_path());
}
#endif

TEST(mcp_schema_cli_matches_tools_list) {
    // `sculptforge-cli --schema` is built from the tools/list table (gh: viewport_image and view_closeup were missing).
    CommandRegistry registry;
    const Json list = mcpToolList(registry);
    Json schema;
    std::string error;
    CHECK(Json::parse(mcpSchemaJson(registry), schema, error));
    CHECK(schema.items().size() == list.items().size());
    std::set<std::string> names;
    for (size_t i = 0; i < list.items().size() && i < schema.items().size(); ++i) {
        const Json &a = list.items()[i], &b = schema.items()[i];
        names.insert(b["name"].asString());
        CHECK(a["name"].asString() == b["name"].asString());
        CHECK(a["description"].asString() == b["description"].asString());
        CHECK(a["inputSchema"].dump() == b["input_schema"].dump()); // same parameters, same required list
        CHECK(!b.has("outputSchema"));
    }
    for (const char* want : {"viewport_image", "view_closeup", "batch", "mesh_info"}) CHECK(names.count(want) == 1);
    for (const std::string& n : names) CHECK(n.rfind("plugin_", 0) != 0); // hidden from agents everywhere
    for (const char* hidden : {"pack_install", "pack_remove", "pack_enable", "pack_disable"}) CHECK(names.count(hidden) == 0);
}

TEST(mcp_headless_list_keeps_history_tools) {
    // Only the live list drops them (mcp_attach above): the headless server still offers batch and checkpoints.
    CommandRegistry registry;
    std::set<std::string> names;
    const Json list = mcpToolList(registry);
    for (const Json& t : list.items()) names.insert(t["name"].asString());
    for (const char* want : {"batch", "checkpoint_save", "checkpoint_list", "checkpoint_restore", "part_list"}) CHECK(names.count(want) == 1);
    for (const std::string& n : names) CHECK(isHistoryTool(n) == (n == "batch" || n.rfind("checkpoint_", 0) == 0));
}

TEST(agent_tools_blockout_measure_overview) {
    CommandRegistry reg;
    Document doc;
    CommandResult r = reg.execute(doc, "blockout",
                                  {{"spheres", std::string("0,0,0,0.6,-1 | 0,0.9,0.1,0.4,0 | 0.5,0.2,0,0.25,0")},
                                   {"name", std::string("Body")},
                                   {"resolution", 64.0}});
    CHECK(r.ok);
    CHECK(doc.findPart("Body") >= 0);
    CHECK(doc.mesh.triangleCount() > 0); // the skinned Part is active
    r = reg.execute(doc, "measure", {});
    CHECK(r.ok && r.message.find("proportions") != std::string::npos);
    r = reg.execute(doc, "measure", {{"compare", std::string("Body")}});
    CHECK(r.ok && r.message.find("ratio") != std::string::npos);
    r = reg.execute(doc, "measure", {{"from", std::string("0,0,0")}, {"to", std::string("3,4,0")}});
    CHECK(r.ok && r.message.find("Distance 5") == 0);
    r = reg.execute(doc, "scene_overview", {});
    CHECK(r.ok && r.message.find("Body") != std::string::npos && r.message.find("active") != std::string::npos);
    CHECK(!reg.execute(doc, "blockout", {{"spheres", std::string("0,0,0,-1")}}).ok);
    CHECK(!reg.execute(doc, "blockout", {{"spheres", std::string("0,0,0,1 | 1,0,0,1,5")}}).ok);
    CHECK(!reg.execute(doc, "measure", {{"part", std::string("Nope")}}).ok);
}
