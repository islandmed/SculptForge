// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quitting while a request waits on the network (ai/HttpWorkers.h): the worker is cancelled and joined within the
// 2 s cap, never left running into the exit's cleanup. Against a local server that never answers; no real site.
// And test runs use no network (ai::setTestOffline): only this machine is reached.
#include "TestHarness.h"

#include "ai/Http.h"
#include "ai/HttpWorkers.h"
#include "link/HttpServer.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

using namespace sf;

namespace {

// A server whose every answer waits until release() (or the test's end): a stalled request.
struct StalledServer {
    link::HttpServer server;
    std::mutex mutex;
    std::condition_variable cv;
    int arrived = 0;
    bool released = false;
    std::string url;

    bool start() {
        link::HttpServer::Options o;
        o.bindAddress = "127.0.0.1";
        std::string err;
        const bool ok = server.start(o, [this](const link::HttpRequest&) {
            std::unique_lock<std::mutex> lock(mutex);
            ++arrived;
            cv.notify_all();
            cv.wait(lock, [this] { return released; });
            return link::HttpResponse::json(200, "{}");
        }, err);
        url = "http://127.0.0.1:" + std::to_string(server.port()) + "/latest.json";
        return ok;
    }
    bool waitArrived(int n) {
        std::unique_lock<std::mutex> lock(mutex);
        return cv.wait_for(lock, std::chrono::seconds(10), [&] { return arrived >= n; });
    }
    void release() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            released = true;
        }
        cv.notify_all();
    }
    ~StalledServer() {
        release();
        server.stop();
    }
};

double msSince(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}

} // namespace

TEST(http_quit_cancels_a_stalled_request) {
    if (!ai::httpSupported()) return; // a build without libcurl
    StalledServer server;
    CHECK(server.start());
    for (int round = 1; round <= 3; ++round) {
        ai::resumeHttp();
        ai::HttpWorkers workers;
        auto result = std::make_shared<ai::HttpResponse>();
        CHECK(workers.start([url = server.url, result] { *result = ai::httpRequest("GET", url, {}, {}, 120); }));
        CHECK(server.waitArrived(round)); // the request is in flight, and the server will never answer it
        const auto t = std::chrono::steady_clock::now();
        CHECK(workers.stop() == 0); // cancelled and joined...
        const double ms = msSince(t);
        if (ms >= ai::HttpWorkers::kStopWaitMs) std::fprintf(stderr, "  stop took %.0f ms\n", ms);
        CHECK(ms < timeLimit(ai::HttpWorkers::kStopWaitMs)); // ...within the cap (no limit in the iPad simulator)
        CHECK(result->error == "cancelled");
        CHECK(workers.running() == 0);
        CHECK(!workers.start([] {})); // nothing starts once stopped
    }
    ai::resumeHttp();
}

TEST(http_quit_refuses_new_requests_and_resumes) {
    ai::resumeHttp();
    const uint64_t before = ai::httpRequestCount();
    ai::abortHttp();
    CHECK(ai::httpAborted());
    ai::HttpResponse r = ai::httpRequest("GET", "http://127.0.0.1:9/latest.json", {}, {}, 5);
    CHECK(r.error == "cancelled" && r.status == 0);
    std::string error;
    CHECK(!ai::requestAllowed("http://127.0.0.1:9/", error) && error == "cancelled");
    CHECK(ai::httpRequestCount() == before); // nothing was sent
    ai::resumeHttp();
    CHECK(!ai::httpAborted());
    CHECK(ai::requestAllowed("http://127.0.0.1:9/", error));
}

TEST(http_workers_stop_waits_at_most_the_cap) {
    // A worker blocked on something that isn't a request (a keychain call): stop() gives up after the cap and says so.
    ai::resumeHttp();
    auto release = std::make_shared<std::atomic<bool>>(false);
    {
        ai::HttpWorkers workers;
        CHECK(workers.start([release] {
            while (!*release) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }));
        auto ran = std::make_shared<std::atomic<bool>>(false);
        CHECK(workers.start([ran] { *ran = true; })); // a quick one beside it is joined
        // (it must have run before the timed stop: a loaded CI runner may not schedule a new thread within the 200 ms cap)
        for (int i = 0; i < 1000 && !*ran; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        CHECK(*ran);
        const auto t = std::chrono::steady_clock::now();
        CHECK(workers.stop(200) == 1);
        const double ms = msSince(t);
        CHECK(ms >= 150 && ms < timeLimit(1500.0));
        CHECK(workers.running() == 1);
    } // (the owner is gone; the thread it left still finishes safely)
    *release = true;
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    ai::resumeHttp();
}

TEST(http_test_offline_reaches_only_this_machine) {
    CHECK(ai::isLocalUrl("http://127.0.0.1:9/x") && ai::isLocalUrl("http://localhost/x") && ai::isLocalUrl("http://[::1]:80/"));
    CHECK(ai::isLocalUrl("https://127.0.0.1"));
    CHECK(!ai::isLocalUrl("https://sculptforge.app/latest.json") && !ai::isLocalUrl("https://api.github.com/user"));
    CHECK(!ai::isLocalUrl("http://127.0.0.1@example.com/") && !ai::isLocalUrl("http://localhost.example.com/"));
    CHECK(!ai::isLocalUrl("http://127.example.com/") && ai::isLocalUrl("http://127.0.0.2:8080/"));
    CHECK(!ai::isLocalUrl("127.0.0.1") && !ai::isLocalUrl(""));

    ai::resumeHttp();
    ai::setTestOffline(true);
    const uint64_t before = ai::httpRequestCount();
    ai::HttpResponse r = ai::httpRequest("GET", "https://sculptforge.app/latest.json", {}, {}, 5);
    CHECK(r.status == 0 && r.error.find("offline") != std::string::npos);
    r = ai::httpGetRestricted("https://api.github.com/repos/x/y/releases", [](const std::string&) { return true; }, 5,
                              [](const char*, size_t) { return true; });
    CHECK(r.status == 0 && r.error.find("offline") != std::string::npos);
    r = ai::httpPostNoRedirect("https://github.com/login/device/code", {}, "client_id=x", 5);
    CHECK(r.status == 0 && r.error.find("offline") != std::string::npos);
    CHECK(ai::httpRequestCount() == before); // nothing left this machine
    std::string error;
    CHECK(ai::requestAllowed("http://127.0.0.1:9/", error)); // the UI tests' local stand-ins still answer
    ai::setTestOffline(false);
}

TEST(http_network_guard_ends_the_run) {
    // Only as its own process (http_network_guard, SF_NETWORK_GUARD=1: the setting CI's UI tests run with); in the
    // suite's shards the guard is off and this does nothing. A request off this machine must end the process.
    const char* guard = std::getenv("SF_NETWORK_GUARD");
    if (!guard || std::string(guard) != "1") return;
    std::string error;
    CHECK(ai::requestAllowed("http://127.0.0.1:9/", error)); // (this machine's stand-ins still answer)
    ai::httpRequest("GET", "https://sculptforge.app/latest.json", {}, {}, 5);
    std::fprintf(stderr, "  the guard let a request off this machine through\n");
    CHECK(false);
}
