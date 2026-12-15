// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sign in with ChatGPT (ai/ChatGpt.h) against a fake OpenAI: no network, no real account. The browser is the test
// itself, connecting to the loopback listener.
#include "TestHarness.h"

#include "ai/BrushAssistant.h"
#include "ai/ChatGpt.h"
#include "ai/Consent.h"
#include "ai/Providers.h"
#include "core/Json.h"
#include "core/Keychain.h"
#include "core/Sha256.h"
#include "link/Socket.h"

#include <string>
#include <vector>

using namespace sf;
using namespace sf::ai;
namespace cg = sf::ai::chatgpt;

namespace {

using Bytes = std::vector<uint8_t>;

std::string b64url(const Bytes& data) {
    static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    uint32_t acc = 0;
    int bits = 0;
    for (uint8_t b : data) {
        acc = (acc << 8) | b;
        bits += 8;
        while (bits >= 6) out += table[(acc >> (bits -= 6)) & 63];
    }
    if (bits) out += table[(acc << (6 - bits)) & 63];
    return out;
}
std::string b64url(const std::string& s) { return b64url(Bytes(s.begin(), s.end())); }

Bytes unhex(const std::string& hex) {
    Bytes out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) out.push_back(uint8_t(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return out;
}

#include "chatgpt_test_key.inc" // a throwaway RSA key made for this file (kModulus, kPrivateExponent, kOpensslToken)

std::string jwks() {
    return std::string("{\"keys\":[{\"kty\":\"RSA\",\"kid\":\"test\",\"alg\":\"RS256\",\"n\":\"") + b64url(unhex(kModulus)) +
           "\",\"e\":\"AQAB\"}]}";
}

// An RS256 token over PAYLOAD, signed with the test key.
std::string sign(const std::string& payload, const std::string& header = R"({"alg":"RS256","kid":"test"})") {
    const std::string body = b64url(header) + "." + b64url(payload);
    const std::string hex = sha256Hex(body);
    const Bytes n = unhex(kModulus);
    Bytes em = {0x00, 0x01};
    const Bytes tail = unhex("003031300d060960864801650304020105000420" + hex);
    em.resize(n.size() - tail.size(), 0xff);
    em.insert(em.end(), tail.begin(), tail.end());
    return body + "." + b64url(cg::modPow(em, unhex(kPrivateExponent), n));
}

struct Server {
    std::string nonce, scope = cg::kScopes, subject = "user-1", clientId = "oaiapp_test";
    std::vector<std::pair<std::string, std::string>> posts; // url, body
    std::vector<std::string> bearer;                        // the Authorization headers seen
    int revokeStatus = 200, responseStatus = 200, expiresIn = 3600, refreshes = 0;
    std::string responseBody = "data: {\"type\":\"response.output_text.delta\",\"delta\":\"{\\\"reply\\\":\\\"ok\\\",\"}\r\n"
                               "data: {\"type\":\"response.output_text.delta\",\"delta\":\"\\\"brush\\\":{\\\"name\\\":\\\"T\\\"}}\"}\r\n"
                               "data: {\"type\":\"response.completed\"}\r\n";

    cg::Transport transport() {
        cg::Transport t;
        t.get = [this](const std::string& url, const std::vector<std::string>& headers) {
            HttpResponse r;
            r.status = 200;
            for (const auto& h : headers) bearer.push_back(h);
            if (url == cg::kDiscoveryUrl)
                r.body = R"({"issuer":"https://auth.openai.com","jwks_uri":"https://auth.openai.com/.well-known/jwks.json",)"
                         R"("revocation_endpoint":"https://auth.openai.com/api/accounts/oauth/revoke"})";
            else if (url == "https://auth.openai.com/.well-known/jwks.json") r.body = jwks();
            else if (url == cg::kModelsUrl)
                r.body = R"({"models":[{"slug":"hidden","visibility":"hide"},{"slug":"m-1","display_name":"Model One","visibility":"list"}]})";
            else r.status = 404;
            return r;
        };
        t.post = [this](const std::string& url, const std::vector<std::string>& headers, const std::string& body) {
            HttpResponse r;
            r.status = 200;
            posts.push_back({url, body});
            for (const auto& h : headers)
                if (h.rfind("Authorization:", 0) == 0) bearer.push_back(h);
            if (url == cg::kTokenUrl) {
                const bool refresh = body.find("grant_type=refresh_token") != std::string::npos;
                if (refresh) ++refreshes;
                const std::string id = sign("{\"iss\":\"https://auth.openai.com\",\"aud\":\"" + clientId + "\",\"sub\":\"" + subject +
                                            "\",\"email\":\"artist@example.com\",\"exp\":2000000000,\"nonce\":\"" + nonce + "\"}");
                r.body = "{\"access_token\":\"SECRET-ACCESS-" + std::to_string(refreshes) + "\",\"refresh_token\":\"SECRET-REFRESH-" +
                         std::to_string(refreshes) + "\",\"token_type\":\"Bearer\",\"expires_in\":" + std::to_string(expiresIn) +
                         ",\"scope\":\"" + scope + "\",\"id_token\":\"" + id + "\"}";
            } else if (url == "https://auth.openai.com/api/accounts/oauth/revoke") {
                r.status = revokeStatus;
            } else if (url == cg::kResponsesUrl) {
                r.status = responseStatus;
                r.body = responseBody;
            } else {
                r.status = 404;
            }
            return r;
        };
        return t;
    }
};

std::string param(const std::string& url, const std::string& name) {
    size_t at = url.find("?" + name + "=");
    if (at == std::string::npos) at = url.find("&" + name + "=");
    if (at == std::string::npos) return {};
    at += name.size() + 2;
    std::string v = url.substr(at, url.find('&', at) - at), out;
    for (size_t i = 0; i < v.size(); ++i) {
        if (v[i] == '%' && i + 2 < v.size()) {
            out += char(std::stoi(v.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else out += v[i] == '+' ? ' ' : v[i];
    }
    return out;
}

// The browser's redirect to the loopback listener (the request is queued; the listener reads it when it waits).
struct Browser {
    link::Socket socket;
    std::string url;
    uint16_t port = 0;
    bool go(const std::string& authorize, const std::string& query, const std::string& host = {}) {
        url = authorize;
        const std::string redirect = param(authorize, "redirect_uri");
        port = uint16_t(std::stoi(redirect.substr(std::string("http://127.0.0.1:").size())));
        std::string error;
        return socket.connect("127.0.0.1", port, error) &&
               socket.sendAll("GET /auth/callback?" + query + " HTTP/1.1\r\nHost: " +
                                  (host.empty() ? "127.0.0.1:" + std::to_string(port) : host) + "\r\n\r\n",
                              error);
    }
};

struct Fixture {
    Server server;
    int64_t clock = 1900000000;
    Fixture() {
        keychain::useMemoryForTests(true, 2560);
        cg::setTransportForTests(server.transport());
        cg::setClockForTests([this] { return clock; });
        cg::setSleepForTests([](int) {});
    }
    ~Fixture() {
        cg::setTransportForTests({});
        cg::setClockForTests({});
        cg::setSleepForTests({});
        keychain::useMemoryForTests(false);
    }
    bool signIn(std::string& error, std::string* opened = nullptr, const std::string& extra = "&client_id=oaiapp_test",
                bool another = false) {
        Browser browser;
        return cg::signIn(
            another,
            [&](const std::string& url) {
                server.nonce = param(url, "nonce");
                if (opened) *opened = url;
                return browser.go(url, "code=the-code&state=" + param(url, "state") + extra);
            },
            [] { return false; }, {}, error);
    }
};

std::string stored(const std::string& account) {
    std::string s;
    keychain::load(account, s);
    return s;
}

} // namespace

TEST(chatgpt_pkce_and_ids) {
    // RFC 7636 appendix B
    CHECK(cg::pkceChallenge("dBjftJeZ4CVP-mB92K27uhbUJU1wWZ7dHKm1ifMPP6o") == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM");
    CHECK(cg::randomToken().size() == 43);
    CHECK(cg::randomToken() != cg::randomToken());
    const std::string id = cg::newHostId();
    CHECK(id.rfind("urn:uuid:", 0) == 0 && id.size() == 45 && id[23] == '4');
}

TEST(chatgpt_id_token_signature_and_claims) {
    cg::Claims c;
    std::string error;
    // signed by OpenSSL, not by this code
    CHECK(cg::verifyIdToken(kOpensslToken, jwks(), "oaiapp_test", "n-openssl", 1900000000, c, error));
    CHECK(c.subject == "user-openssl");
    const std::string good = R"({"iss":"https://auth.openai.com","aud":["x","app"],"sub":"s","exp":2000,"nonce":"n"})";
    CHECK(cg::verifyIdToken(sign(good), jwks(), "app", "n", 1000, c, error));
    CHECK(!cg::verifyIdToken(sign(good), jwks(), "other", "n", 1000, c, error)); // audience
    CHECK(!cg::verifyIdToken(sign(good), jwks(), "app", "m", 1000, c, error));   // nonce
    CHECK(!cg::verifyIdToken(sign(good), jwks(), "app", "n", 3000, c, error));   // expired
    CHECK(!cg::verifyIdToken(sign(R"({"iss":"https://evil.example","aud":"app","sub":"s","exp":2000,"nonce":"n"})"), jwks(), "app",
                             "n", 1000, c, error));
    CHECK(!cg::verifyIdToken(sign(good, R"({"alg":"none","kid":"test"})"), jwks(), "app", "n", 1000, c, error));
    std::string tampered = sign(good);
    const size_t dot = tampered.find('.') + 1;
    tampered = tampered.substr(0, dot) + b64url(std::string(R"({"iss":"https://auth.openai.com","aud":"app","sub":"other","exp":2000,"nonce":"n"})")) +
               tampered.substr(tampered.rfind('.'));
    CHECK(!cg::verifyIdToken(tampered, jwks(), "app", "n", 1000, c, error));
    CHECK(!cg::verifyIdToken("a.b.c", jwks(), "app", "n", 1000, c, error));
}

TEST(chatgpt_callback_only_ours) {
    cg::Callback c;
    const auto req = [](const std::string& target, const std::string& host) {
        return "GET " + target + " HTTP/1.1\r\nHost: " + host + "\r\nUser-Agent: x\r\n\r\n";
    };
    CHECK(cg::parseCallback(req("/auth/callback?code=a%2Bb&state=S&client_id=oaiapp_1", "127.0.0.1:50000"), 50000, "S", c));
    CHECK(c.code == "a+b" && c.clientId == "oaiapp_1");
    CHECK(!cg::parseCallback(req("/auth/callback?code=a&state=T", "127.0.0.1:50000"), 50000, "S", c));    // state
    CHECK(!cg::parseCallback(req("/auth/callback?code=a&state=S", "evil.example:50000"), 50000, "S", c)); // DNS rebinding
    CHECK(!cg::parseCallback(req("/callback?code=a&state=S", "127.0.0.1:50000"), 50000, "S", c));         // path
    CHECK(!cg::parseCallback("POST /auth/callback?code=a&state=S HTTP/1.1\r\nHost: 127.0.0.1:50000\r\n\r\n", 50000, "S", c));
    CHECK(!cg::parseCallback(req("/auth/callback?state=S", "127.0.0.1:50000"), 50000, "S", c)); // neither code nor error
}

TEST(chatgpt_sign_in_refresh_and_sign_out) {
    Fixture f;
    std::string error, url;
    CHECK(f.signIn(error, &url));
    CHECK(error.empty());
    // the authorization request OpenAI documents
    CHECK(url.rfind("https://auth.openai.com/api/accounts/authorize?client_id=dynamic_agent_client&", 0) == 0);
    CHECK(param(url, "agent_name_hint") == "SculptForge");
    CHECK(param(url, "ext_agent_host_id").rfind("urn:uuid:", 0) == 0);
    CHECK(param(url, "response_type") == "code");
    CHECK(param(url, "scope") == "openid profile email offline_access resource.invoke chatgpt.tokens.use.direct");
    CHECK(param(url, "resource") == "https://api.openai.com/v1");
    CHECK(param(url, "code_challenge_method") == "S256");
    CHECK(param(url, "redirect_uri").rfind("http://127.0.0.1:", 0) == 0);
    CHECK(url.find("client_secret") == std::string::npos);
    // the exchange uses the issued id and the verifier behind the challenge
    const std::string& exchange = f.server.posts.at(0).second;
    CHECK(exchange.find("client_id=oaiapp_test") != std::string::npos);
    const size_t v = exchange.find("code_verifier=") + 14;
    CHECK(cg::pkceChallenge(exchange.substr(v, exchange.find('&', v) - v)) == param(url, "code_challenge"));
    CHECK(cg::account().signedIn);
    CHECK(cg::account().email == "artist@example.com");
    CHECK(stored("chatgpt/tokens").find("SECRET-REFRESH-0") != std::string::npos);
    CHECK(stored("chatgpt/tokens").find("id_token") == std::string::npos);

    // a fresh access token is used as is; an old one is refreshed and the rotated one stored
    std::string why;
    CHECK(cg::listModels(why).size() == 1);
    CHECK(f.server.bearer.back() == "Authorization: Bearer SECRET-ACCESS-0");
    f.clock += 4000;
    CHECK(cg::listModels(why).at(0).name == "Model One");
    CHECK(f.server.bearer.back() == "Authorization: Bearer SECRET-ACCESS-1");
    CHECK(stored("chatgpt/tokens").find("SECRET-REFRESH-1") != std::string::npos);

    CHECK(cg::signOut(why));
    CHECK(!cg::account().signedIn && cg::account().remembered);
    CHECK(stored("chatgpt/tokens").empty());
    CHECK(f.server.posts.back().second.find("token=SECRET-REFRESH-1&token_type_hint=refresh_token&client_id=oaiapp_test") == 0);

    // signing in again reuses the registration and the host id; the callback may leave the client id out
    std::string again;
    CHECK(f.signIn(error, &again, ""));
    CHECK(param(again, "client_id") == "oaiapp_test");
    CHECK(param(again, "agent_name_hint").empty());
    CHECK(param(again, "ext_agent_host_id") == param(url, "ext_agent_host_id"));
    CHECK(again.find("id_token_hint") == std::string::npos);
}

TEST(chatgpt_sign_in_refused) {
    Fixture f;
    std::string error;
    // plan use declined: not signed in, the token handed out is revoked
    f.server.scope = "openid profile email";
    CHECK(!f.signIn(error));
    CHECK(!cg::account().signedIn && stored("chatgpt/tokens").empty());
    CHECK(f.server.posts.back().first == "https://auth.openai.com/api/accounts/oauth/revoke");
    // a first sign-in with no issued client id is not finished
    f.server.scope = cg::kScopes;
    CHECK(!f.signIn(error, nullptr, ""));
    CHECK(!cg::account().signedIn);
    // declined in the browser
    f.server.posts.clear();
    CHECK(!f.signIn(error, nullptr, "&error=access_denied"));
    CHECK(error == "Sign-in was declined" && f.server.posts.empty());
    // another account's answer to a returning sign-in
    CHECK(f.signIn(error));
    f.server.subject = "user-2";
    CHECK(!f.signIn(error, nullptr, ""));
    CHECK(cg::account().signedIn); // the first stays
    // cancel: the wait ends
    CHECK(!cg::signIn(false, [](const std::string&) { return true; }, [] { return true; }, {}, error));
    CHECK(error == "Sign-in cancelled");
}

TEST(chatgpt_sign_out_unconfirmed_still_forgets) {
    Fixture f;
    std::string error;
    CHECK(f.signIn(error));
    f.server.revokeStatus = 503;
    CHECK(!cg::signOut(error));
    CHECK(!error.empty() && !cg::account().signedIn && stored("chatgpt/tokens").empty());
}

TEST(chatgpt_brush_request) {
    Fixture f;
    std::string error;
    CHECK(f.signIn(error));
    AiSettings s = withPreset(AiSettings(), "chatgpt");
    CHECK(s.provider == AiSettings::Provider::ChatGpt && providerId(s) == "chatgpt");
    CHECK(s.resolvedKey().empty());
    // the sign-in's token never follows an endpoint setting or argument
    s.endpoint = "https://evil.example/v1/responses";
    CHECK(requestUrl(s) == cg::kResponsesUrl);
    for (const std::string& h : requestHeaders(s)) CHECK(h.find("Authorization") == std::string::npos);
    AiSettings back = AiSettings::fromJson(s.toJson());
    CHECK(back.provider == AiSettings::Provider::ChatGpt && back.endpoint == cg::kResponsesUrl);
    CHECK(s.toJson().dump().find("SECRET") == std::string::npos);

    const std::vector<ChatMessage> history = {{ChatMessage::Role::User, "a crisp crease", "a crisp crease"}};
    BrushSuggestion blocked = requestBrush(s, history, nullptr);
    CHECK(!blocked.ok && blocked.error.rfind(kSendNotAllowed, 0) == 0); // nothing sent before Allow
    CHECK(brushTarget(s).id == "chatgpt" && brushTarget(s).host == "api.openai.com");
    allowSend(s, "chatgpt");
    f.server.posts.clear();
    std::string raw;
    const BrushSuggestion out = requestBrush(s, history, &raw);
    CHECK(out.ok && out.reply == "ok" && out.recipe.name == "T");
    Json body;
    std::string parse;
    CHECK(Json::parse(f.server.posts.back().second, body, parse));
    CHECK(body["model"].asString() == "m-1"); // none picked: the account's first
    CHECK(body["store"].isBool() && !body["store"].asBool() && body["stream"].asBool());
    CHECK(body["input"].items().size() == 1 && !body["instructions"].asString().empty());
    CHECK(!body.has("temperature") && !body.has("messages") && !body.has("max_output_tokens"));

    f.server.responseStatus = 429;
    f.server.responseBody = R"({"error":{"code":"subscription_sharing_usage_limit_exceeded","message":"limit"}})";
    const BrushSuggestion limit = requestBrush(s, history, nullptr);
    CHECK(!limit.ok && limit.usageLimit && limit.error.find("SECRET") == std::string::npos);
}

TEST(chatgpt_stream_must_complete) {
    CHECK(!cg::parseStream(200, "data: {\"type\":\"response.output_text.delta\",\"delta\":\"x\"}\n").ok);
    const cg::Reply failed = cg::parseStream(
        200, "data: {\"type\":\"response.failed\",\"response\":{\"error\":{\"code\":\"subscription_sharing_usage_limit_exceeded\"}}}\n");
    CHECK(!failed.ok && failed.limit);
    CHECK(!cg::parseStream(200, "data: {\"type\":\"response.incomplete\"}\ndata: {\"type\":\"response.completed\"}\n").ok);
    CHECK(cg::parseStream(403, R"({"detail":"nope"})").error == "ChatGPT: nope");
}

TEST(chatgpt_revoked_elsewhere_signs_out) {
    Fixture f;
    std::string error;
    CHECK(f.signIn(error));
    f.clock += 4000;
    cg::Transport t = f.server.transport();
    t.post = [](const std::string&, const std::vector<std::string>&, const std::string&) {
        HttpResponse r;
        r.status = 400;
        r.body = R"({"error":"invalid_grant"})";
        return r;
    };
    cg::setTransportForTests(t);
    CHECK(cg::listModels(error).empty()); // (the saved sign-in is read back from the keychain, then refused)
    CHECK(!cg::account().signedIn && stored("chatgpt/tokens").empty());
}
