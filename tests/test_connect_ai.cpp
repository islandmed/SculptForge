// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Help > Connect an AI tool (app/ConnectAi.h): every client's snippet for this install, quoted right for paths with
// spaces and backslashes; and what the headless MCP server shares with live mode (cli/McpTools.h): the recipes
// (prompts), viewport_image and the CLI's save_image (the same picture as a file).
#include "TestHarness.h"

#include "ai/ImageTo3DService.h"
#include "app/ConnectAi.h"
#include "cli/McpServer.h"
#include "cli/McpTools.h"
#include "core/Commands.h"
#include "core/Document.h"
#include "core/Image.h"
#include "core/Json.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

using namespace sf;

namespace {

int checkClients(const connect::Launch& launch, connect::Os os) {
    int problems = 0;
    std::set<int> plans;
    for (const connect::Client& c : connect::clients(launch, os)) {
        plans.insert(int(c.plan));
        if (c.snippets.empty() || std::string(c.docs).rfind("https://", 0) != 0 || !*c.how) {
            std::printf("  %s: no snippet, how or docs link\n", c.id);
            ++problems;
        }
        for (const connect::Snippet& s : c.snippets) {
            // The path must appear exactly as typed in a terminal, or escaped in a file (or in JSON on a command line:
            // code --add-mcp '{...}').
            auto has = [&](const std::string& t) { return s.text.find(t) != std::string::npos; };
            const bool hasPath = s.kind == connect::Snippet::Kind::Terminal
                                     ? has(connect::shellWord(launch.command, os)) || has(connect::jsonString(launch.command))
                                 : s.kind == connect::Snippet::Kind::Fields ? has(launch.command)
                                                                            : has(connect::jsonString(launch.command));
            if (!hasPath || s.text.find("--mcp") == std::string::npos) {
                std::printf("  %s: the command or --mcp is missing:\n%s\n", c.id, s.text.c_str());
                ++problems;
            }
            if (s.kind == connect::Snippet::Kind::File && s.text.front() == '{') { // JSON files must parse
                Json j;
                std::string err;
                if (!Json::parseStrict(s.text, j, err)) {
                    std::printf("  %s: invalid JSON (%s):\n%s\n", c.id, err.c_str(), s.text.c_str());
                    ++problems;
                }
            }
        }
    }
    if (plans.size() != size_t(connect::kPlanCount)) ++problems; // every subscription has at least one client
    return problems;
}

} // namespace

TEST(connect_ai_quoting) {
    CHECK(connect::jsonString("C:\\Program Files\\SculptForge\\a\"b") == "\"C:\\\\Program Files\\\\SculptForge\\\\a\\\"b\"");
    CHECK(connect::shellWord("/usr/bin/sculptforge-cli", connect::Os::Linux) == "/usr/bin/sculptforge-cli");
    CHECK(connect::shellWord("/Applications/Sculpt Forge/it's", connect::Os::Mac) == "'/Applications/Sculpt Forge/it'\\''s'");
    CHECK(connect::shellWord("C:\\Program Files\\SculptForge\\sculptforge-cli.exe", connect::Os::Windows) ==
          "\"C:\\Program Files\\SculptForge\\sculptforge-cli.exe\"");
    CHECK(connect::shellWord("C:\\SF\\sculptforge-cli.exe", connect::Os::Windows) == "C:\\SF\\sculptforge-cli.exe");
}

TEST(connect_ai_every_client_has_a_working_snippet) {
    CHECK(checkClients({"C:\\Program Files\\SculptForge\\sculptforge-cli.exe", {"--mcp"}}, connect::Os::Windows) == 0);
    CHECK(checkClients({"/Applications/SculptForge.app/Contents/MacOS/sculptforge-cli", {"--mcp"}}, connect::Os::Mac) == 0);
    CHECK(checkClients({"/home/me/Apps/Sculpt Forge.AppImage", {"--cli", "--mcp"}}, connect::Os::Linux) == 0);
    CHECK(checkClients({"flatpak", {"run", "--command=sculptforge-cli", "org.sculptforge.SculptForge", "--mcp"}},
                       connect::Os::Linux) == 0);
    // Visual Studio is Windows only; the subscriptions lead to the vendors' own local tools.
    bool vsOnMac = false, codex = false, antigravity = false, grok = false;
    for (const connect::Client& c : connect::clients({"/x/sculptforge-cli", {"--mcp"}}, connect::Os::Mac)) {
        vsOnMac = vsOnMac || std::string(c.id) == "visual_studio";
        codex = codex || (std::string(c.id) == "codex" && c.plan == connect::Plan::ChatGPT);
        antigravity = antigravity || (std::string(c.id) == "antigravity" && c.plan == connect::Plan::Gemini);
        grok = grok || (std::string(c.id) == "grok_build" && c.plan == connect::Plan::Grok);
    }
    CHECK(!vsOnMac && codex && antigravity && grok);
    CHECK(connect::bundleUrl(connect::Os::Mac).find(".mcpb") != std::string::npos);
}

// The window's live-mode server (--mcp --attach) is listed as sculptforge-live in every client, beside a headless
// "sculptforge" entry the user may already have.
TEST(connect_ai_live_server_is_named) {
    const connect::Launch live{"/usr/bin/sculptforge-cli", {"--mcp", "--attach"}, "sculptforge-live"};
    CHECK(checkClients(live, connect::Os::Linux) == 0);
    int unnamed = 0;
    for (const connect::Client& c : connect::clients(live, connect::Os::Linux))
        for (const connect::Snippet& s : c.snippets)
            if (s.text.find("sculptforge-live") == std::string::npos || s.text.find("--attach") == std::string::npos) {
                std::printf("  %s: no sculptforge-live or --attach:\n%s\n", c.id, s.text.c_str());
                ++unnamed;
            }
    CHECK(unnamed == 0);
}

TEST(mcp_recipes_are_prompts) {
    CommandRegistry reg;
    Document d;
    Json init, j;
    std::string err;
    Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})"), init, err);
    CHECK(init["result"]["capabilities"]["prompts"].isObject());
    CHECK(init["result"]["serverInfo"]["title"].asString() == "SculptForge");
    Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":2,"method":"prompts/list"})"), j, err);
    std::set<std::string> names;
    for (const Json& p : j["result"]["prompts"].items()) names.insert(p["name"].asString());
    CHECK(names.count("creature_head") && names.count("game_ready") && names.count("rock_variations") &&
          names.count("stylised_bust") && names.count("teach_me"));
    Json got;
    Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":3,"method":"prompts/get","params":{"name":"rock_variations","arguments":{"folder":"/tmp/rocks"}}})"),
                got, err);
    const std::string text = got["result"]["messages"][0]["content"]["text"].asString();
    CHECK(text.find("20 distinct rocks") != std::string::npos && text.find("/tmp/rocks") != std::string::npos &&
          text.find("viewport_image") != std::string::npos);
    Json missing;
    Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":4,"method":"prompts/get","params":{"name":"creature_head"}})"),
                missing, err);
    CHECK(missing.has("error")); // its description is required
}

// gh#254: the headless pictures follow the Part's shading (flat = faceted), as the viewport draws it.
TEST(mcp_pictures_follow_part_shading) {
    CommandRegistry reg;
    Document d;
    std::string err;
    handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":0,"method":"tools/call","params":{"name":"new_sphere","arguments":{"subdivisions":2}}})");
    const auto picture = [&](bool closeup) {
        Json content;
        Json args;
        Json::parse(closeup ? R"({"point":"0,0,1","span":1.0,"size":256})" : R"({"size":256,"preset":"front"})", args, err);
        CHECK(closeup ? renderCloseup(d, args, content, err) : renderViewportImage(d, args, content, err));
        return content[0]["data"].asString();
    };
    const std::string smooth = picture(false), smoothClose = picture(true);
    handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"part_shading","arguments":{"mode":"flat"}}})");
    CHECK(d.parts[0].shading == Shading::Flat);
    CHECK(picture(false) != smooth);      // faceted: not the smooth picture
    CHECK(picture(true) != smoothClose);  // view_closeup too
    handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"part_shading","arguments":{"mode":"default"}}})");
    CHECK(picture(false) == smooth);      // back to the scene's (smooth)
}

TEST(mcp_viewport_image_headless) {
    CommandRegistry reg;
    Document d;
    Json j, empty;
    std::string err;
    CHECK(!renderViewportImage(d, Json::object(), empty, err) && !err.empty()); // nothing to show yet
    handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":0,"method":"tools/call","params":{"name":"new_sphere","arguments":{"subdivisions":3}}})");
    Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"viewport_image","arguments":{"size":256,"preset":"front"}}})"),
                j, err);
    const Json& image = j["result"]["content"][0];
    CHECK(!j["result"]["isError"].asBool(true) && image["type"].asString() == "image" &&
          image["mimeType"].asString() == "image/png" && image["data"].asString().size() > 1000);
    Json content; // the defaults: 768 px, three-quarter view
    CHECK(renderViewportImage(d, Json::object(), content, err));
    CHECK(content[1]["text"].asString().find("768 px") != std::string::npos);
    Json bad;
    Json::parse(handleMcpMessage(reg, d, R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"viewport_image","arguments":{"frame":"Nope"}}})"),
                bad, err);
    CHECK(bad["result"]["isError"].asBool(false));
}

TEST(cli_save_image) {
    namespace fs = std::filesystem;
    CommandRegistry reg;
    registerPictureCommand(reg);
    Document d;
    const fs::path dir = fs::temp_directory_path() / "sf_save_image_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const std::string out = (dir / "pic.png").generic_string(), model = (dir / "model.obj").generic_string();
    auto save = [&](Args a) { return reg.execute(d, "save_image", a); };
    auto bytes = [](const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    };
    CHECK(!save({{"path", out}}).ok && !fs::exists(out)); // nothing to show yet

    CHECK(reg.execute(d, "new_sphere", {{"subdivisions", 3.0}}).ok);
    CHECK(reg.execute(d, "save_obj", {{"path", model}}).ok);
    d = Document();
    CHECK(reg.execute(d, "open", {{"path", model}}).ok); // a model file from disk
    CHECK(save({{"path", out}, {"size", 256.0}, {"preset", std::string("front")}}).ok);
    Image img;
    std::string error;
    CHECK(Image::load(out, img, error) && img.width == 256 && img.height == 256);
    // The very picture the MCP tool returns for those arguments.
    Json args = Json::object(), content;
    args.set("size", 256);
    args.set("preset", "front");
    CHECK(renderViewportImage(d, args, content, error));
    const std::string file = bytes(out);
    CHECK(content[0]["data"].asString() ==
          ai::base64Encode(reinterpret_cast<const uint8_t*>(file.data()), file.size()));

    // Replaced like an export; the view arguments change the picture; no temporary file is left.
    CHECK(save({{"path", out}, {"size", 256.0}, {"yaw", 90.0}, {"elevation", 45.0}, {"zoom", 2.0}}).ok);
    CHECK(bytes(out) != file);
    CHECK(!fs::exists(out + ".part"));

    // Bad input: a clear failure, and nothing written or overwritten.
    const std::string before = bytes(model);
    CHECK(!save({{"path", model}}).ok && bytes(model) == before); // not a .png
    const std::string other = (dir / "other.png").generic_string();
    CHECK(!save({}).ok);
    CHECK(!save({{"path", other}, {"preset", std::string("sideways")}}).ok);
    CHECK(!save({{"path", other}, {"frame", std::string("Nope")}}).ok);
    CHECK(!save({{"path", other}, {"yaw", std::string("left")}}).ok);
    CHECK(!save({{"path", other}, {"size", true}}).ok);
    CHECK(!save({{"path", (dir / "no_such_folder" / "x.png").generic_string()}}).ok);
    CHECK(!fs::exists(other));

    // Agents have viewport_image; the file-writing command isn't one of their tools.
    CHECK(mcpSchemaJson(reg).find("save_image") == std::string::npos);
    fs::remove_all(dir);
}
