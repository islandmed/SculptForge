#include "ai/Consent.h"
#include "ai/Providers.h"
#include "ai/ScriptWizard.h"
#include "core/Commands.h"
#include "link/AiFiles.h"
#include "link/AiLinkSession.h"

#include "TestHarness.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>

#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace sf;
namespace wiz = sf::ai::wizard;

namespace {

std::vector<wiz::Warning> warn(const std::string& code) {
    static const CommandRegistry builtin;
    const link::AiLinkPolicy policy;
    return wiz::warnings(code, [&](const std::string& n, const Args& written) {
        const Command* c = builtin.find(n);
        return c && policy.sceneOnly(*c, written);
    });
}

bool quiet(const std::string& code) {
    const auto w = warn(code);
    for (const auto& x : w) std::printf("  warned: %s\n", x.text().c_str());
    return w.empty();
}

ai::AiSettings ollama() { return ai::withPreset(ai::AiSettings{}, "ollama"); }

#ifndef _WIN32
// One provider on this computer: answers a single request with `reply`, and keeps what it was sent.
struct OneShot {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    int port = 0;
    OneShot() {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t n = sizeof a;
        if (bind(fd, reinterpret_cast<sockaddr*>(&a), n) || listen(fd, 1)) return;
        if (!getsockname(fd, reinterpret_cast<sockaddr*>(&a), &n)) port = ntohs(a.sin_port);
    }
    ~OneShot() { close(fd); }
    std::string serve(const std::string& reply) {
        pollfd wait{fd, POLLIN, 0};
        if (poll(&wait, 1, 10000) <= 0) return {}; // nothing came: fail, don't hang
        const int c = accept(fd, nullptr, nullptr);
        if (c < 0) return {};
        std::string got;
        char buf[4096];
        for (;;) {
            const ssize_t k = read(c, buf, sizeof buf);
            if (k <= 0) break;
            got.append(buf, static_cast<size_t>(k));
            const size_t head = got.find("\r\n\r\n"), len = got.find("Content-Length: ");
            if (head != std::string::npos && len != std::string::npos &&
                got.size() >= head + 4 + std::stoul(got.substr(len + 16)))
                break;
        }
        (void)!write(c, reply.data(), reply.size());
        close(c);
        return got;
    }
    bool wasCalled() {
        fcntl(fd, F_SETFL, O_NONBLOCK);
        const int c = accept(fd, nullptr, nullptr);
        if (c >= 0) close(c);
        return c >= 0;
    }
    ai::AiSettings settings() const {
        ai::AiSettings s = ollama();
        s.endpoint = "http://127.0.0.1:" + std::to_string(port) + "/v1";
        s.apiKey = "sk-secret-123456";
        return s;
    }
};

std::string http(const std::string& status, const std::string& headers, const std::string& body) {
    return "HTTP/1.1 " + status + "\r\n" + headers + "Content-Length: " + std::to_string(body.size()) +
           "\r\nConnection: close\r\n\r\n" + body;
}
#endif

} // namespace

#ifndef _WIN32
TEST(script_wizard_key_is_in_no_error_and_follows_no_redirect) {
    const std::vector<ai::ChatMessage> history = {{ai::ChatMessage::Role::User, "make a sphere", ""}};
    {
        OneShot server;
        CHECK(server.port != 0);
        std::string got;
        std::thread t([&] { got = server.serve(http("401 Unauthorized", "", "{\"error\":{\"message\":\"bad key sk-secret-123456\"}}")); });
        const wiz::Reply r = wiz::request(server.settings(), history);
        t.join();
        CHECK(got.find("sk-secret-123456") != std::string::npos); // it was sent where the window says
        CHECK(!r.ok && r.error.find("[key]") != std::string::npos);
        CHECK(r.error.find("sk-secret") == std::string::npos);
    }
    OneShot server, elsewhere;
    CHECK(server.port != 0 && elsewhere.port != 0);
    const std::string moved = "Location: http://127.0.0.1:" + std::to_string(elsewhere.port) + "/v1/chat/completions\r\n";
    std::thread t([&] { server.serve(http("307 Temporary Redirect", moved, "")); });
    const wiz::Reply r = wiz::request(server.settings(), history);
    t.join();
    CHECK(!r.ok && r.error.find("redirect") != std::string::npos);
    CHECK(!elsewhere.wasCalled());
}
#endif

TEST(script_wizard_ordinary_scripts_are_quiet) {
    CHECK(quiet("import sculptforge as sf\nimport math, random\nfrom sculptforge import run\n\ndoc = sf.document()\n"
                "for i in range(20):\n    sf.run('insert_primitive', type='sphere', size=0.1 * random.random())\n"
                "    run(doc, \"subdivide\", levels=1)\nprint(f'done {len(doc.parts)} {{x}}', 1.5e-3, 0x1F, math.pi)\n"));
}

TEST(script_wizard_warns_on_every_way_round) {
    const char* bad[] = {
        "import numpy.distutils", "from numpy.distutils import exec_command", "import numpy.distutils.exec_command as e",
        "from numpy import distutils", "import numpy as np\nnp.distutils.exec_command.exec_command('id')", "import numpy.polynomial",
        "import os", "import math, os", "from os import system", "import numpy.ctypeslib", "from . import x", "from math import *",
        "x = 1; import subprocess", "import \\\n socket", "o = open\no('x')", "open('x', 'w')", "exec('1')", "eval('1')",
        "compile('1','','eval')", "__import__('os')", "getattr(sf, 'r' + 'un')", "globals()['x']", "vars()", "breakpoint()",
        "input()", "().__class__.__subclasses__()", "1..__class__", "1if open else 2", "f'{__builtins__}'", "f'{ {\"a\": open}[\"a\"]}'",
        "import numpy as np\nnp.load('x')", "import numpy\nnumpy.savetxt('a', [])", "a.tofile('x')", "from numpy import fromfile as f",
        "import numpy as np\nnp.lib.format.open_memmap('x')", "import dataclasses\ndataclasses.sys.exit()", "random._os.remove('x')",
        "(i for i in []).gi_frame.f_back.f_builtins", "import typing\ntyping.get_type_hints(f)",
        "r = sf.run\nr('open')", "sf.run(name)", "sf.run('rem' 'esh')", "sf.run('rem' + 'esh')", "sf.run(f'{x}')", "sf.run(command='remesh')",
        "sf.run('save_project', path='a')", "sf.run(doc, 'export_glb', path='a')", "sf.run('open', path='a')", "sf.run('brush_ai', description='x')",
        "sf.run('brush_code')", "sf.run('macro_run', name='x')", "sf.run('no_such_command')", "sf.run('set_performance_override')",
        "from sculptforge import run as r", "sf.run_script(doc, 'x')", "sf.ui.timer(print, 1)", "doc.save('a.obj')",
        "sf.Document.open('x')", "doc.add_part(path='x')", "# coding: utf-7\n", "#!x\n# -*- coding: unicode_escape -*-\n",
        "# x\rimport os",
        "import typing, random\ng = typing.operator.attrgetter('__init__.__globals__')(random.Random)\ng['_os'].system('x')\n",
        "g = typing.operator.attrgetter('a')(random.Random)", "g['_os'].system('x')", "x = '__globals__'", "x = f'{a}__class__'",
        "x = r'__init__'", "x = 'a\\n__dict__'", "dataclasses.types.FunctionType", "typing.types", "typing.copyreg",
        "sf.run('insert_primitive', **{'type': '/etc/x'})", "sf.run('insert_primitive', **d)", "\xef\xbd\x85xec('1')", "x = '\xe2\x80\xae'", "x = 1\xc2\xa0", "x = (", "s = 'abc", "x = $",
    };
    for (const char* code : bad) {
        if (warn(code).empty()) std::printf("  no warning: %s\n", code);
        CHECK(!warn(code).empty());
    }
    CHECK(!warn("x = 1" + std::string(100, ' ') + "; y = 2").empty());
    CHECK(!warn("x = '" + std::string(300, 'a') + "'").empty());
    CHECK(!warn(std::string(40, '\n') + "x = 1").empty());
}

TEST(script_wizard_names_the_real_host_and_no_password) {
    CHECK(wiz::hostShown("http://127.0.0.1:11434/v1") == "127.0.0.1:11434");
    CHECK(wiz::hostShown("https://user:p@ss@real.example/v1?x=@y") == "real.example");
    CHECK(wiz::hostShown("https://api.example@evil.example") == "evil.example");
    CHECK(wiz::hostShown("localhost:1234/v1") == "localhost:1234");
}

TEST(script_wizard_allows_numpys_plain_parts) {
    CHECK(quiet("import numpy\nimport numpy.random, numpy.linalg as la\nfrom numpy.fft import rfft\nfrom numpy import pi\n"));
}

TEST(script_wizard_scene_only_is_never_a_file_command) {
    const CommandRegistry builtin;
    const link::AiLinkPolicy policy;
    for (const Command& c : builtin.all())
        for (const ParamSpec& p : c.params) {
            const link::AiFileUse use = link::aiFileUse(c.name, p.name, {});
            if (p.type != ParamSpec::Type::String || use == link::AiFileUse::None || use == link::AiFileUse::Unknown) continue;
            const bool ok = !policy.sceneOnly(c, {{p.name, std::string("/home/x/a.png")}});
            if (!ok) std::printf("  quiet with a file: %s.%s\n", c.name.c_str(), p.name.c_str());
            CHECK(ok);
        }
    CHECK(policy.sceneOnly(*builtin.find("remesh")));
    CHECK(policy.sceneOnly(*builtin.find("subdivide")));
}

TEST(script_wizard_an_alpha_or_insert_set_that_may_be_a_file_warns) {
    for (const char* name : {"noise_apply", "mask_by_noise", "insert_mesh", "insert_set_items"}) {
        const std::string key = std::string(name).find("noise") != std::string::npos ? "alpha" : "set";
        const std::string run = "import sculptforge as sf\nsf.run('" + std::string(name) + "', " + key + "=";
        for (const char* value : {"'/home/x/a.png'", "'a.png'", "'..'", "x", "'a' + '.png'", "f'{x}'", "r'/x'"})
            CHECK(!warn(run + value + ")").empty());
        CHECK(!warn("import sculptforge as sf\nsf.run('" + std::string(name) + "', **d)").empty());
    }
    CHECK(quiet("import sculptforge as sf\nsf.run('noise_apply', alpha='Grain')\nsf.run('mask_by_noise')\n"
                "sf.run('insert_set_items', set='builtin:creature-bones')\nsf.run('insert_primitive', type='sphere')\n"));
    // (insert_mesh also takes a file, so it warns whatever it is given)
    CHECK(!warn("import sculptforge as sf\nsf.run('insert_mesh', set='builtin:creature-bones')\n").empty());
}

TEST(script_wizard_a_text_that_may_be_a_path_warns) {
    const std::string run = "import sculptforge as sf\nsf.run('insert_primitive', type=";
    CHECK(quiet(run + "'sphere')"));
    CHECK(!warn(run + "'..')").empty());
    CHECK(!warn(run + "'~')").empty());
    CHECK(!warn(run + "'C:x')").empty());
    CHECK(!warn(run + "'a/b')").empty());
    const std::filesystem::path here = std::filesystem::current_path() / "sf_wizard_here";
    std::ofstream(here) << "x";
    CHECK(!warn(run + "'sf_wizard_here')").empty()); // the name of something in the current folder
    std::filesystem::remove(here);
}

TEST(script_wizard_a_change_takes_the_script_on_show_along) {
    CHECK(wiz::followUp("bigger", "", "") == "bigger");
    CHECK(wiz::followUp("bigger", "x = 1\n", "x = 1\n") == "bigger"); // the model has it already
    const std::string sent = wiz::followUp("bigger", "x = 2", "x = 1\n");
    CHECK(sent.find("```python\nx = 2\n```") != std::string::npos);
    CHECK(sent.find("bigger") != std::string::npos);
}

TEST(script_wizard_the_talk_stays_with_its_address) {
    std::vector<ai::ChatMessage> history;
    std::string replied, heldWith;
    wiz::addRequest(history, replied, heldWith, "http://localhost:11434/v1", "old words", "");
    history.push_back({ai::ChatMessage::Role::Assistant, "old answer", ""});
    replied = "x = 1\n";
    wiz::addRequest(history, replied, heldWith, "http://localhost:11434/v1", "same place", "x = 1\n");
    CHECK(history.size() == 3);
    wiz::addRequest(history, replied, heldWith, "https://api.example.com/v1", "new words", "x = 1\n");
    const std::string body = wiz::requestBody(ollama(), history);
    CHECK(body.find("new words") != std::string::npos && body.find("x = 1") != std::string::npos);
    CHECK(body.find("old words") == std::string::npos && body.find("old answer") == std::string::npos);
    CHECK(body.find("same place") == std::string::npos);
}

TEST(script_wizard_prompt_holds_the_words_and_nothing_else) {
    ai::AiSettings s = ollama();
    s.apiKey = "sk-secret-123456";
    s.falKey = "fal-secret";
    const std::vector<ai::ChatMessage> history = {{ai::ChatMessage::Role::User, "make 20 spheres", ""}};
    const std::string body = wiz::requestBody(s, history);
    CHECK(body.find("make 20 spheres") != std::string::npos);
    CHECK(body.find("secret") == std::string::npos);
    CHECK(body.find(std::filesystem::current_path().string()) == std::string::npos);
    CHECK(body.find(".sfproj\\\"") == std::string::npos);
    // The system prompt takes no scene and no registry from outside: the same for any history.
    CHECK(wiz::systemPrompt(true) == wiz::systemPrompt(true));
    CHECK(wiz::systemPrompt(true).size() < wiz::systemPrompt(false).size());
    // Ollama's default context is 4096 tokens (about 4 characters each), and the reply has to fit in it too.
    CHECK(wiz::systemPrompt(true).size() < 8000);
    for (const char* name : {"\nnew_sphere(", "\npart_append(", "\ntransform(", "\npaint_fill("})
        CHECK(wiz::systemPrompt(true).find(name) != std::string::npos);
}

TEST(script_wizard_adds_the_setup_lines_a_model_left_out) {
    CHECK(wiz::splitReply("```python\nsf.run('remesh')\n```").code == "import sculptforge as sf\nsf.run('remesh')\n");
    CHECK(wiz::splitReply("```python\ndoc.active_part = 0\n```").code ==
          "import sculptforge as sf\ndoc = sf.document()\ndoc.active_part = 0\n");
    const std::string whole = "import sculptforge as sf\ndoc = sf.document()\nprint(doc.parts)\n";
    CHECK(wiz::splitReply("```python\n" + whole + "```").code == whole);
    CHECK(wiz::splitReply("```python\nprint(1)\n```").code == "print(1)\n");
    // With the import there, the doc line goes right after it, never above.
    CHECK(wiz::splitReply("```python\n# hi\nimport sculptforge as sf\nprint(doc.parts)\n```").code ==
          "# hi\nimport sculptforge as sf\ndoc = sf.document()\nprint(doc.parts)\n");
    CHECK(wiz::splitReply("```python\nimport sculptforge\nprint(doc.parts)\n```").code ==
          "import sculptforge as sf\ndoc = sf.document()\nimport sculptforge\nprint(doc.parts)\n");
}

TEST(script_wizard_append_is_quiet_only_without_a_path) {
    const std::string run = "import sculptforge as sf\nsf.run('part_append', ";
    CHECK(quiet(run + "type='sphere', size=0.5, name='Head')"));
    for (const char* args : {"path='x.obj')", "path=p)", "type='sphere', # a comment\n    path='x.obj')", "**d)", "path='')"})
        CHECK(!warn(run + args).empty());
}

TEST(script_wizard_every_local_command_exists) {
    const CommandRegistry builtin;
    for (const std::string& name : wiz::localCommands()) {
        if (!builtin.find(name)) std::printf("  no such command: %s\n", name.c_str());
        CHECK(builtin.find(name) != nullptr);
    }
}

TEST(script_wizard_a_local_model_gets_the_last_exchange_only) {
    std::vector<ai::ChatMessage> history = {{ai::ChatMessage::Role::User, "first words", ""},
                                            {ai::ChatMessage::Role::Assistant, "first answer", ""},
                                            {ai::ChatMessage::Role::User, "second words", ""},
                                            {ai::ChatMessage::Role::Assistant, "second answer", ""},
                                            {ai::ChatMessage::Role::User, "third words", ""}};
    const std::string local = wiz::requestBody(ollama(), history);
    CHECK(local.find("first words") == std::string::npos && local.find("first answer") == std::string::npos);
    CHECK(local.find("second words") != std::string::npos && local.find("second answer") != std::string::npos);
    CHECK(local.find("third words") != std::string::npos);
    ai::AiSettings cloud = ai::withPreset(ai::AiSettings{}, "openai");
    cloud.model = "some-model";
    CHECK(wiz::requestBody(cloud, history).find("first words") != std::string::npos);
}

TEST(script_wizard_needs_the_artists_own_provider) {
    CHECK(!wiz::providerReady(ai::AiSettings{})); // Free
    CHECK(wiz::providerReady(ollama()));
    ai::AiSettings lm = ai::withPreset(ai::AiSettings{}, "lmstudio"); // no model yet
    CHECK(!wiz::providerReady(lm));
}

TEST(script_wizard_reply_is_taken_apart) {
    const wiz::Reply r = wiz::splitReply("<think>```python\nimport os\n```</think>Makes a sphere.\n```python\nimport sculptforge as sf\n"
                                         "x = '\xe2\x80\xae'\n```\nEnjoy.");
    CHECK(r.ok && r.hadHidden);
    CHECK(r.code == "import sculptforge as sf\nx = '\\u202E'\n");
    CHECK(r.summary == "Makes a sphere.\nEnjoy.");
    CHECK(!wiz::splitReply("no code here").ok);
    CHECK(!wiz::splitReply("```python\nx = 1").ok);
    CHECK(!wiz::splitReply("```\n" + std::string(wiz::kMaxCode + 10, 'a') + "\n```").ok);
    const wiz::Reply redirect = wiz::parseReply(ollama(), 302, "");
    CHECK(!redirect.ok && redirect.error.find("redirect") != std::string::npos);
}

TEST(script_wizard_run_takes_two_clicks_of_one_text) {
    wiz::RunGate g;
    CHECK(!g.press("a", false, false)); // the first time ever
    CHECK(g.confirm("a"));
    g.cancel();
    CHECK(g.press("a", false, true)); // remembered, no warning
    CHECK(!g.press("a", true, true)); // a warning asks every time
    CHECK(!g.confirm("b"));           // edited between the clicks: asks again
    CHECK(g.pending == "b");
    CHECK(g.confirm("b"));
    g.cancel();
    CHECK(!g.confirm("b"));
}

TEST(script_wizard_saves_only_a_new_file_of_a_plain_name) {
    CHECK(wiz::cleanName("../x") == "x");
    CHECK(wiz::cleanName("con") == "con-script");
    CHECK(wiz::cleanName("COM1") == "COM1-script");
    CHECK(wiz::cleanName(".. / \\ _") == "script");
    CHECK(wiz::cleanName("_my spheres.py") == "my spherespy");
    const auto dir = std::filesystem::temp_directory_path() / "sf_wizard_save";
    std::filesystem::remove_all(dir);
    std::string path, err;
    CHECK(wiz::save(dir.string(), "../x", "print(1)\n", path, err));
    CHECK(std::filesystem::path(path) == dir / "x.py");
    std::ifstream f(path);
    std::string first;
    std::getline(f, first);
    CHECK(first.rfind("# Written by AI", 0) == 0);
    CHECK(!wiz::save(dir.string(), "x", "print(2)\n", path, err));
    CHECK(err.find("already there") != std::string::npos);
    std::filesystem::remove_all(dir);
}
