// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "cli/McpAttach.h"

#include "cli/McpBatch.h"
#include "cli/McpServer.h"
#include "cli/McpTools.h"
#include "core/Commands.h"
#include "core/ManagedPolicy.h"
#include "core/Json.h"
#include "link/AiLink.h"
#include "link/AiLinkSession.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <functional>
#include <iostream>
#include <mutex>
#include <set>
#include <thread>
#include <utility>
#include <vector>

#ifndef SCULPTFORGE_VERSION
#define SCULPTFORGE_VERSION "unknown"
#endif

namespace sf {

namespace {

using link::AiLinkSession;

constexpr int kApprovalWaitMs = 60 * 1000;      // live_connect waits this long for a click on Approve
constexpr int kAnswerWaitMs = 30 * 60 * 1000;   // a tool call (a big remesh, or the user deciding in a dialog)
constexpr auto kResumeFor = std::chrono::minutes(10); // a dropped link may come back without the dialog (the app's limit too)

// The client's lines, read on a thread of their own so that a call waiting for the window never leaves the client's
// next messages (a ping, a cancel) unread. Bounded: at most `maxLines` wait at once (the reader then waits for room, so
// a client that floods us is held back at the pipe) and a line longer than `maxBytes` is dropped, leaving a marker
// that gets the usual "Parse error" reply.
class Inbox {
public:
    Inbox(std::istream& in, size_t maxLines, size_t maxBytes)
        : maxLines_(std::max<size_t>(1, maxLines)), maxBytes_(std::max<size_t>(16, maxBytes)), thread_([this, &in] { read(in); }) {}
    ~Inbox() {
        if (thread_.joinable()) thread_.join(); // (the reader ends when the input does; runMcpAttach returns after that)
    }

    // The next line in order; false once the input closed and every line was taken.
    bool next(std::string& line) {
        std::unique_lock lock(m_);
        cv_.wait(lock, [&] { return !lines_.empty() || eof_; });
        if (lines_.empty()) return false;
        line = std::move(lines_.front());
        lines_.pop_front();
        cv_.notify_all(); // (room for the reader)
        return true;
    }
    // Takes the queued lines `pick` accepts, leaving the others in their order.
    std::vector<std::string> take(const std::function<bool(const std::string&)>& pick) {
        std::vector<std::string> taken;
        {
            std::lock_guard lock(m_);
            for (auto it = lines_.begin(); it != lines_.end();)
                if (pick(*it)) {
                    taken.push_back(std::move(*it));
                    it = lines_.erase(it);
                } else {
                    ++it;
                }
        }
        if (!taken.empty()) cv_.notify_all();
        return taken;
    }

private:
    void push(std::string line) {
        std::unique_lock lock(m_);
        cv_.wait(lock, [&] { return lines_.size() < maxLines_; });
        lines_.push_back(std::move(line));
        cv_.notify_all();
    }

    void read(std::istream& in) {
        std::string line;
        bool tooLong = false;
        const auto done = [&] {
            if (tooLong) push("#line too long");
            else if (line.find_first_not_of(" \t\r") != std::string::npos) push(std::move(line));
            line.clear();
            tooLong = false;
        };
        for (char c; in.get(c);) {
            if (c == '\n') {
                done();
            } else if (!tooLong) {
                line.push_back(c);
                if (line.size() > maxBytes_) tooLong = true, line.clear(); // (the rest of it is read and dropped)
            }
        }
        done(); // (a last line without its newline)
        {
            std::lock_guard lock(m_);
            eof_ = true;
        }
        cv_.notify_all();
    }

    std::mutex m_;
    std::condition_variable cv_;
    std::deque<std::string> lines_;
    bool eof_ = false;
    const size_t maxLines_, maxBytes_;
    std::thread thread_; // (last: started once the rest is ready)
};

Json textContent(const std::string& text) {
    Json t = Json::object();
    t.set("type", "text");
    t.set("text", text);
    Json content = Json::array();
    content.push(std::move(t));
    return content;
}

Json tool(const std::string& name, const std::string& description, Json properties) {
    Json schema = Json::object();
    schema.set("type", "object");
    schema.set("properties", std::move(properties));
    schema.set("required", Json::array());
    Json t = Json::object();
    t.set("name", name);
    t.set("description", description);
    t.set("inputSchema", std::move(schema));
    return t;
}

} // namespace

Json mcpAppToolList(const CommandRegistry& registry) {
    Json tools = Json::array();
    const Json commands = mcpToolList(registry), live = mcpLiveTools(); // (named: items() must not outlive its Json)
    for (const Json& t : commands.items()) { // (leaves out what a studio's policy doesn't allow; the window tools below
                                             // replace its viewport_image and view_closeup; batch and checkpoint_* are
                                             // headless-only: the window's dispatcher answers "Unknown tool" to them)
        const std::string name = t["name"].asString();
        if (!link::AiLinkPolicy::hidden(name) && !mcpIsLiveTool(name) && !isHistoryTool(name)) tools.push(t);
    }
    for (const Json& t : live.items()) {
        const std::string name = t["name"].asString();
        bool defined = false; // a window command the registry already has: its own definition stays
        if (mcpIsWindowCommand(name))
            for (const Json& have : tools.items()) defined = defined || have["name"].asString() == name;
        if (!defined && policy::mcpToolAllowed(name, {})) tools.push(t);
    }
    return tools;
}

namespace {

Json connectTool() {
    Json code = Json::object();
    code.set("type", "string");
    code.set("description", "The 6-digit code SculptForge shows, read to you by the user (leave out to wait for a click on Approve).");
    Json props = Json::object();
    props.set("code", std::move(code));
    return tool("live_connect",
                "Connect to the SculptForge window the user has open, to sculpt in it live. SculptForge shows an Approve "
                "dialog with a 6-digit code: the user clicks Approve, or reads you the code and you call this again with "
                "code=. Live mode must be on there (Preferences > AI > Let AI tools control this window).",
                std::move(props));
}

Json disconnectTool() {
    return tool("live_disconnect", "Disconnect from the SculptForge window (the user can also press Disconnect there).",
                Json::object());
}

class Attach {
public:
    Attach(std::ostream& out, std::string endpoint, const CommandRegistry* registry, Inbox& inbox, McpAttachOptions options)
        : out_(out), endpoint_(std::move(endpoint)), registry_(registry), inbox_(inbox), options_(options) {}

    void message(const std::string& line) {
        Json msg;
        std::string err;
        if (!Json::parse(line, msg, err) || !msg.isObject()) return send(AiLinkSession::errorReply(Json(), -32700, "Parse error: " + err));
        if (!msg.has("id")) { // notifications
            if (msg["method"].asString() == "notifications/cancelled" && msg["params"].has("requestId"))
                noteCancelled(msg["params"]["requestId"]);
            return;
        }
        const Json& id = msg["id"];
        const std::string method = msg["method"].asString();
        if (method == "initialize") return initialize(id, msg["params"]);
        if (method == "ping") return send(result(id, Json::object()));
        if (method == "prompts/list") return send(result(id, mcpPromptList()));
        if (method == "prompts/get") {
            Json r;
            if (!mcpPromptGet(msg["params"]["name"].asString(), msg["params"]["arguments"], r, err))
                return send(AiLinkSession::errorReply(id, -32602, err));
            return send(result(id, std::move(r)));
        }
        if (method == "tools/list") return toolsList(id, msg);
        if (method == "tools/call") return toolsCall(id, msg);
        send(AiLinkSession::errorReply(id, -32601, "Method not found: " + method));
    }

private:
    static std::string result(const Json& id, Json r) {
        Json m = Json::object();
        m.set("jsonrpc", "2.0");
        m.set("id", id);
        m.set("result", std::move(r));
        return m.dump();
    }

    void send(const std::string& line) { out_ << line << "\n" << std::flush; }

    void listChanged() { send(R"({"jsonrpc":"2.0","method":"notifications/tools/list_changed"})"); }

    // A pairing approved inside live_connect changes the tool list: tell the client once the call's own reply is out,
    // so it never refreshes tools while that call still looks pending.
    void flushListChanged() {
        if (!listChangedPending_) return;
        listChangedPending_ = false;
        listChanged();
    }

    void dropConnection() {
        const bool was = paired_;
        conn_.close();
        paired_ = false;
        if (was) {
            droppedAt_ = std::chrono::steady_clock::now(); // (the resume secret, if any, is good for kResumeFor from now)
            listChanged();
        }
    }

    // The resume secret for one try at reconnecting, "" when there is none or it is too old. Taken: never sent twice.
    std::string takeResume() {
        std::string secret = std::exchange(resume_, std::string());
        if (std::chrono::steady_clock::now() - droppedAt_ > kResumeFor) secret.clear();
        return secret;
    }
    bool canResume() const { return !resume_.empty() && std::chrono::steady_clock::now() - droppedAt_ <= kResumeFor; }

    void initialize(const Json& id, const Json& params) {
        client_ = params["clientInfo"]["name"].asString();
        Json r = Json::object();
        const std::string requested = params["protocolVersion"].asString();
        r.set("protocolVersion", requested.empty() ? "2025-06-18" : requested);
        Json caps = Json::object(), tools = Json::object(), prompts = Json::object();
        tools.set("listChanged", true);
        prompts.set("listChanged", false);
        caps.set("tools", tools);
        caps.set("prompts", prompts);
        r.set("capabilities", caps);
        Json info = Json::object();
        info.set("name", "sculptforge-live");
        info.set("version", SCULPTFORGE_VERSION);
        r.set("serverInfo", info);
        r.set("instructions",
              "Live mode: you sculpt in the SculptForge window the user has open, and they watch. Call live_connect "
              "first; the user approves in SculptForge. Then work in small steps and look after each one: "
              "viewport_image shows what the user sees, view_turntable shows the model from all sides, view_closeup "
              "shows one spot up close, view_set turns the camera. Every step lands in the undo history (labelled "
              "AI), so the user can step back. Some actions ask the user first (files outside the project folder, "
              "overwrites, scripts, network); if they decline, don't retry, ask them. " +
                  std::string(kMcpSculptWorkflow) +
                  " stroke_screen's radius is a fraction of the view's height: zoom in (view_set zoom=3 or more) "
                  "before small detail strokes, or use stroke with scene-unit radii.");
        send(result(id, std::move(r)));
    }

    // Reads the app's next line; false when the connection closed.
    bool readApp(Json& msg, int timeoutMs) {
        std::string line;
        const int got = conn_.readLine(line, timeoutMs, link::kAiLinkMaxReplyLine);
        if (got < 0) {
            dropConnection();
            return false;
        }
        if (got == 0) return false;
        std::string err;
        if (!Json::parse(line, msg, err)) msg = Json::object();
        if (msg.has("closed")) resume_.clear(); // the user cut the link (or turned live mode off): no reconnect
        return true;
    }

    // The app's answer to a pairing message: approved now, refused (closed), or still waiting.
    std::string pairingOutcome(const Json& msg) {
        if (msg["paired"].asBool()) {
            paired_ = true;
            listChangedPending_ = true;
            resume_ = msg["resume"].asString(); // (memory only; sent back to the app alone, once, after a drop)
            return {};
        }
        if (msg.has("paired")) {
            const std::string e = msg["error"].asString();
            if (!conn_.valid() || msg["attempts_left"].asNumber(1) <= 0 || e.find("declined") != std::string::npos) dropConnection();
            return e.empty() ? "not approved" : e;
        }
        return "waiting";
    }

    void toolsList(const Json& id, const Json& msg) {
        if (!paired_) { // the whole set already: clients that never ask again must not be left with live_connect alone
            Json tools = Json::array();
            tools.push(connectTool());
            const Json offered = registry_ ? mcpAppToolList(*registry_) : mcpLiveTools();
            for (const Json& t : offered.items()) tools.push(t);
            tools.push(disconnectTool());
            Json r = Json::object();
            r.set("tools", tools);
            return send(result(id, std::move(r)));
        }
        Json reply;
        if (!forward(id, msg, reply)) return;
        Json tools = Json::array();
        for (const Json& t : reply["result"]["tools"].items()) tools.push(t);
        tools.push(disconnectTool());
        Json r = Json::object();
        r.set("tools", tools);
        send(result(id, std::move(r)));
    }

    void toolsCall(const Json& id, const Json& msg) {
        const std::string name = msg["params"]["name"].asString();
        if (name == "live_connect") {
            // connect() first: isError reads the state it leaves (argument evaluation order is unspecified).
            const std::string text = connect(msg["params"]["arguments"]["code"].asString());
            send(AiLinkSession::contentReply(id, textContent(text), !paired_));
            return flushListChanged();
        }
        if (name == "live_disconnect") {
            if (paired_) conn_.writeLine(R"({"bye":true})"); // on purpose: the app voids the link's resume secret
            resume_.clear();
            dropConnection();
            return send(AiLinkSession::resultReply(id, true, "Disconnected from SculptForge"));
        }
        for (Json m; paired_ && readApp(m, 0);) {} // (sees a link that dropped since the last call: no reply is due now)
        if (!paired_ && !conn_.valid() && canResume()) { // the link dropped: back without the dialog, one try
            const std::string err = openLink();
            if (!paired_)
                return send(AiLinkSession::resultReply(
                    id, false,
                    conn_.valid() ? "The link to SculptForge dropped and couldn't resume: SculptForge asks the user to approve "
                                    "again. Call live_connect (the user clicks Approve, or reads you the 6-digit code)."
                                  : "Not connected to SculptForge: " + err));
        }
        if (!paired_)
            return send(AiLinkSession::resultReply(id, false, "Not connected to SculptForge yet: call live_connect (SculptForge must be open)"));
        if (cancelled_.erase(id.dump())) return; // the client cancelled it before it went to the window
        Json reply;
        if (forward(id, msg, reply)) send(reply.dump());
        flushListChanged(); // (after a reconnect)
    }

    // Sends a request to the app and waits for its answer (the same id). False (answered here) if the app left, or
    // the client cancelled the request (it wants no answer then). While it waits: the client's pings are answered,
    // and a request that came with a progressToken gets a progress notification every options_.progressEveryMs.
    bool forward(const Json& id, const Json& msg, Json& reply) {
        Json request = Json::object();
        request.set("jsonrpc", "2.0");
        request.set("id", id);
        request.set("method", msg["method"]);
        request.set("params", msg["params"]);
        const Json token = msg["params"]["_meta"]["progressToken"];
        const bool progress = token.isString() || token.isNumber();
        if (conn_.writeLine(request.dump())) {
            using Clock = std::chrono::steady_clock;
            const auto start = Clock::now();
            auto lastProgress = start;
            for (;;) {
                Json m;
                if (readApp(m, 200)) {
                    if (m["id"].dump() == id.dump()) {
                        reply = std::move(m);
                        return cancelled_.erase(id.dump()) == 0; // (a cancelled request wants no answer)
                    }
                    continue;
                }
                if (!conn_.valid()) break; // (readApp closed it: the app left)
                const auto now = Clock::now();
                if (now - start > std::chrono::milliseconds(kAnswerWaitMs)) break;
                serveClientWhileWaiting();
                if (progress && now - lastProgress >= std::chrono::milliseconds(options_.progressEveryMs)) {
                    lastProgress = now;
                    sendProgress(token, std::chrono::duration<double>(now - start).count(), msg["params"]["name"].asString());
                }
            }
        } else {
            for (Json m; conn_.valid() && readApp(m, 0);) {} // (what the app said before it closed: {"closed":true})
        }
        dropConnection();
        send(AiLinkSession::resultReply(id, false, canResume()
                                                       ? "The link to SculptForge dropped during this call (it may or may not "
                                                         "have run: check with scene_overview). Your next call reconnects "
                                                         "within 10 minutes; a restarted SculptForge asks the user to approve again."
                                                       : "SculptForge closed the connection (the user disconnected, turned live "
                                                         "mode off or closed the window). Call live_connect to ask again."));
        return false;
    }

    // The client's messages that can't wait for the call in flight: a ping gets its answer, a cancel is noted (of that
    // call, or of one still queued: it is then never sent). Everything else stays queued for after it.
    void serveClientWhileWaiting() {
        const auto lines = inbox_.take([](const std::string& line) {
            Json m;
            std::string err;
            if (!Json::parse(line, m, err) || !m.isObject()) return false;
            const std::string method = m["method"].asString();
            return method == "notifications/cancelled" || (method == "ping" && m.has("id"));
        });
        for (const std::string& line : lines) {
            Json m;
            std::string err;
            Json::parse(line, m, err);
            if (m["method"].asString() == "ping") send(result(m["id"], Json::object()));
            else if (m["params"].has("requestId")) noteCancelled(m["params"]["requestId"]);
        }
    }

    // A cancel for a request that already ran or never existed does nothing but sit here: the list is kept small.
    void noteCancelled(const Json& requestId) {
        if (cancelled_.size() >= 1024) cancelled_.clear();
        cancelled_.insert(requestId.dump());
    }

    void sendProgress(const Json& token, double seconds, const std::string& tool) {
        Json params = Json::object();
        params.set("progressToken", token);
        params.set("progress", double(++progressSent_)); // (it only ever increases, as the spec asks)
        params.set("message", "SculptForge is still working" + (tool.empty() ? std::string() : " on " + tool) + " (" +
                                  std::to_string(int(seconds)) + " s)");
        Json note = Json::object();
        note.set("jsonrpc", "2.0");
        note.set("method", "notifications/progress");
        note.set("params", std::move(params));
        send(note.dump());
    }

    // Connects and says hello, with the resume secret of a dropped link when there is one (one try). "" when the app
    // answered: paired again at once (paired_), or waiting for approval; else what went wrong.
    std::string openLink() {
        std::string err, endpoint = endpoint_.empty() ? link::aiLinkEndpoint(err) : endpoint_;
        if (endpoint.empty() || !link::aiLinkConnect(conn_, endpoint, err))
            return "Can't reach SculptForge: " + err +
                   ". Ask the user to open it and turn on Preferences > AI > Let AI tools control this window.";
        Json hello = Json::object();
        hello.set("hello", "sculptforge-live");
        hello.set("v", 1);
        hello.set("client", client_.empty() ? "AI tool" : client_);
        if (const std::string secret = takeResume(); !secret.empty()) hello.set("resume", secret);
        Json m;
        if (conn_.writeLine(hello.dump()) && readApp(m, 10000)) {
            if (m["paired"].asBool()) return pairingOutcome(m);
            if (m["pairing"].asString() == "waiting") return {};
        }
        dropConnection();
        return "SculptForge didn't accept the connection (is another AI tool connected?).";
    }

    std::string connect(const std::string& code) {
        if (paired_) return "Already connected to SculptForge.";
        if (!conn_.valid()) {
            if (const std::string err = openLink(); !err.empty()) return err;
            if (paired_) return "Reconnected to SculptForge (the link had dropped). " + connectedText();
        }
        // An Approve click that came in since the last call.
        for (Json m; conn_.valid() && readApp(m, 0);)
            if (const std::string o = pairingOutcome(m); o != "waiting") return o.empty() ? connectedText() : "Not connected: " + o;
        if (!conn_.valid()) return "Not connected: SculptForge closed the connection.";
        if (!code.empty()) {
            Json pair = Json::object();
            pair.set("pair", code);
            Json m;
            if (!conn_.writeLine(pair.dump()) || !readApp(m, 10000)) {
                dropConnection();
                return "Not connected: SculptForge closed the connection.";
            }
            const std::string o = pairingOutcome(m);
            if (o.empty()) return connectedText();
            if (o == "waiting") return "Still waiting for approval.";
            return "Not connected: " + o +
                   (conn_.valid() ? " (" + std::to_string(int(m["attempts_left"].asNumber())) + " tries left)" : "");
        }
        for (Json m; readApp(m, kApprovalWaitMs);)
            if (const std::string o = pairingOutcome(m); o != "waiting") return o.empty() ? connectedText() : "Not connected: " + o;
        if (!conn_.valid()) return "Not connected: SculptForge closed the connection.";
        return "Waiting for approval: ask the user to click Approve in SculptForge, or to read you the 6-digit code it "
               "shows, then call live_connect again with code=.";
    }

    static std::string connectedText() {
        return "Connected to SculptForge. Its tools work now: start with scene_overview and viewport_image.";
    }

    std::ostream& out_;
    std::string endpoint_, client_;
    const CommandRegistry* registry_;
    link::AiLinkConn conn_;
    Inbox& inbox_;
    McpAttachOptions options_;
    bool paired_ = false;
    bool listChangedPending_ = false;
    std::string resume_; // the app's resume secret for this link: memory only, never shown to the client
    std::chrono::steady_clock::time_point droppedAt_;
    std::set<std::string> cancelled_; // ids (as JSON) of requests the client cancelled and that wait for no answer
    int progressSent_ = 0;
};

} // namespace

int runMcpAttach(std::istream& in, std::ostream& out, const std::string& endpoint, const CommandRegistry* registry,
                 const McpAttachOptions& options) {
    Inbox inbox(in, options.maxQueuedLines, options.maxLineBytes);
    Attach attach(out, endpoint, registry, inbox, options);
    std::string line;
    while (inbox.next(line)) attach.message(line);
    return 0;
}

} // namespace sf
