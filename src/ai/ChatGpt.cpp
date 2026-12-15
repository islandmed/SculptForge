// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/ChatGpt.h"

#include "ai/Oidc.h"
#include "core/Json.h"
#include "core/Keychain.h"
#include "core/Sha256.h"
#include "link/Socket.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <random>
#include <thread>

namespace sf::ai::chatgpt {

namespace {

using oidc::base64UrlDecode;
using oidc::formEncode;
using Bytes = std::vector<uint8_t>;

constexpr const char* kDynamicClient = "dynamic_agent_client"; // the registration entrypoint, never saved
constexpr const char* kAgentName = "SculptForge";
constexpr const char* kCallbackPath = "/auth/callback";
constexpr const char* kRegistrationAccount = "chatgpt/registration"; // kept across sign-outs: client id, subject, email
constexpr const char* kTokensAccount = "chatgpt/tokens";
constexpr const char* kHostAccount = "chatgpt/host";
constexpr int kSignInSeconds = 600;

std::string base64Url(const uint8_t* data, size_t n) {
    static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    uint32_t acc = 0;
    int bits = 0;
    for (size_t i = 0; i < n; ++i) {
        acc = (acc << 8) | data[i];
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            out += table[(acc >> bits) & 63];
        }
    }
    if (bits) out += table[(acc << (6 - bits)) & 63];
    return out;
}

Bytes sha256(const std::string& text) {
    const std::string hex = sha256Hex(text);
    Bytes out(32);
    auto nibble = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (size_t i = 0; i < out.size(); ++i) out[i] = uint8_t(nibble(hex[2 * i]) * 16 + nibble(hex[2 * i + 1]));
    return out;
}

Bytes randomBytes(size_t n) {
    // The OS's random source in all three standard libraries we build with (MSVC's, libstdc++ on Linux, libc++ on macOS).
    std::random_device rd;
    Bytes out(n);
    for (uint8_t& b : out) b = uint8_t(rd() & 0xff);
    return out;
}

// --- a small unsigned big integer for modPow (32-bit limbs, least significant first) ------------------------------
using Big = std::vector<uint32_t>;

Big toBig(const Bytes& bytes) {
    Big out((bytes.size() + 3) / 4, 0);
    for (size_t i = 0; i < bytes.size(); ++i) out[i / 4] |= uint32_t(bytes[bytes.size() - 1 - i]) << (8 * (i % 4));
    return out;
}

bool notLess(const Big& a, const Big& b) { // a >= b (same length)
    for (size_t i = a.size(); i-- > 0;)
        if (a[i] != b[i]) return a[i] > b[i];
    return true;
}

void subtract(Big& a, const Big& b) {
    uint64_t borrow = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const uint64_t d = uint64_t(a[i]) - b[i] - borrow;
        a[i] = uint32_t(d);
        borrow = (d >> 32) & 1;
    }
}

// Montgomery's product a * b / 2^(32 n) mod m (m odd, a and b below m; inverse = -1/m[0] mod 2^32).
Big montgomery(const Big& a, const Big& b, const Big& m, uint32_t inverse) {
    const size_t n = m.size();
    Big t(n + 2, 0);
    for (size_t i = 0; i < n; ++i) {
        uint64_t v = 0, carry = 0;
        for (size_t j = 0; j < n; ++j) {
            v = uint64_t(a[j]) * b[i] + t[j] + carry;
            t[j] = uint32_t(v);
            carry = v >> 32;
        }
        v = uint64_t(t[n]) + carry;
        t[n] = uint32_t(v);
        t[n + 1] = uint32_t(v >> 32);
        const uint32_t q = t[0] * inverse;
        carry = (uint64_t(q) * m[0] + t[0]) >> 32;
        for (size_t j = 1; j < n; ++j) {
            v = uint64_t(q) * m[j] + t[j] + carry;
            t[j - 1] = uint32_t(v);
            carry = v >> 32;
        }
        v = uint64_t(t[n]) + carry;
        t[n - 1] = uint32_t(v);
        t[n] = t[n + 1] + uint32_t(v >> 32);
    }
    t.resize(n + 1);
    Big wide(m);
    wide.push_back(0);
    if (notLess(t, wide)) subtract(t, wide);
    t.resize(n);
    return t;
}

// 2^(64 n) mod m, by doubling: what turns a number into Montgomery's form.
Big montgomeryOne(const Big& m) {
    Big r(m.size() + 1, 0), wide(m);
    wide.push_back(0);
    r[0] = 1;
    if (notLess(r, wide)) subtract(r, wide);
    for (size_t bit = 0; bit < 64 * m.size(); ++bit) {
        uint32_t in = 0;
        for (uint32_t& limb : r) {
            const uint32_t out = limb >> 31;
            limb = (limb << 1) | in;
            in = out;
        }
        if (notLess(r, wide)) subtract(r, wide);
    }
    r.pop_back();
    return r;
}

// --- account state ----------------------------------------------------------------------------------------------
struct Registration {
    std::string clientId, subject, email;
};
struct Stored {
    Registration reg;
    Tokens tokens;
    std::string hostId;
    bool kept = true;
};

std::mutex gMutex;     // the state below
std::mutex gUseMutex;  // one refresh, sign-out or token change at a time (refresh tokens rotate)
Stored gState;
bool gLoaded = false;
uint64_t gGeneration = 0; // bumps on sign-out: an answer that comes back afterwards is dropped
Transport gTransport;
std::function<int64_t()> gClock;
std::function<void(int)> gSleep;

int64_t now() {
    if (gClock) return gClock();
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

void pause(int seconds) {
    if (gSleep) return gSleep(seconds);
    for (int i = 0; i < seconds * 10 && !httpAborted(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

HttpResponse get(const std::string& url, const std::vector<std::string>& headers) {
    if (gTransport.get) return gTransport.get(url, headers);
    // This one address, no redirect followed (a token must not travel anywhere else), at most 2 MB.
    std::string body;
    HttpResponse r = httpGetRestricted(
        url, [&url](const std::string& u) { return u == url; }, [&headers](const std::string&) { return headers; }, 30,
        [&body](const char* d, size_t n) {
            body.append(d, n);
            return body.size() < (2u << 20);
        });
    r.body = body;
    return r;
}

HttpResponse post(const std::string& url, const std::vector<std::string>& headers, const std::string& body, int stallSeconds) {
    if (gTransport.post) return gTransport.post(url, headers, body);
    return httpPostNoRedirect(url, headers, body, stallSeconds, 16u << 20);
}

HttpResponse postForm(const std::string& url, const std::string& body) {
    return post(url, {"Content-Type: application/x-www-form-urlencoded", "Accept: application/json"}, body, 30);
}

std::string form(std::initializer_list<std::pair<const char*, std::string>> fields) {
    std::string out;
    for (const auto& [name, value] : fields) out += (out.empty() ? "" : "&") + std::string(name) + "=" + formEncode(value);
    return out;
}

std::string clean(const std::string& s, size_t most) { // for showing: no control characters, not endless
    std::string out;
    for (const unsigned char c : s)
        if (c >= 0x20 && c != 0x7f && out.size() < most) out += char(c);
    return out;
}

// One of the provider's endpoints from its discovery document: it must be on the issuer's own host.
std::string discovered(const char* key, std::string& error) {
    const HttpResponse r = get(kDiscoveryUrl, {});
    Json j;
    std::string parse;
    if (r.status != 200 || !Json::parse(r.body, j, parse)) return (error = "Can't reach OpenAI's sign-in service", std::string());
    const std::string url = j[key].asString();
    if (j["issuer"].asString() != kIssuer || url.rfind(std::string(kIssuer) + "/", 0) != 0)
        return (error = "OpenAI's sign-in configuration is not what SculptForge expects", std::string());
    return url;
}

// --- keychain (call with gUseMutex held, or before any other thread can be here) ----------------------------------
void saveRegistration(const Registration& r) {
    Json j = Json::object();
    j.set("client_id", r.clientId);
    j.set("subject", r.subject);
    j.set("email", r.email);
    keychain::store(kRegistrationAccount, j.dump());
}

bool saveTokens(const Tokens& t) {
    Json j = Json::object();
    j.set("access", t.access);
    j.set("refresh", t.refresh);
    j.set("scopes", t.scopes);
    j.set("expires", double(t.accessExpiresAt));
    return keychain::store(kTokensAccount, j.dump());
}

Stored readKeychain() {
    Stored s;
    std::string secret, parse;
    Json j;
    if (keychain::load(kRegistrationAccount, secret) && Json::parse(secret, j, parse)) {
        s.reg = {j["client_id"].asString(), j["subject"].asString(), j["email"].asString()};
    }
    if (keychain::load(kTokensAccount, secret) && Json::parse(secret, j, parse)) {
        s.tokens.access = j["access"].asString();
        s.tokens.refresh = j["refresh"].asString();
        s.tokens.scopes = j["scopes"].asString();
        s.tokens.accessExpiresAt = int64_t(j["expires"].asNumber(0));
    }
    std::fill(secret.begin(), secret.end(), '\0');
    if (keychain::load(kHostAccount, secret) && secret.rfind("urn:uuid:", 0) == 0) s.hostId = secret;
    return s;
}

void forgetTokensLocked() { // gUseMutex held
    keychain::erase(kTokensAccount);
    std::lock_guard lock(gMutex);
    gState.tokens = {};
}

// Best effort, with backoff on the network or a 5xx. True when OpenAI confirmed it (200).
bool revoke(const std::string& clientId, const std::string& refreshToken) {
    std::string error;
    const std::string url = discovered("revocation_endpoint", error);
    if (url.empty()) return false;
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (attempt) pause(attempt * 2);
        const HttpResponse r = postForm(url, form({{"token", refreshToken}, {"token_type_hint", "refresh_token"}, {"client_id", clientId}}));
        if (r.status == 200) return true;
        if (r.status != 0 && r.status < 500) return false;
    }
    return false;
}

// A usable access token ("" with ERROR set). FORCE: refresh even if the saved one looks current (OpenAI said 401).
std::string accessToken(bool force, std::string& error) {
    loadSaved();
    std::lock_guard use(gUseMutex);
    Stored s;
    {
        std::lock_guard lock(gMutex);
        s = gState;
    }
    if (s.tokens.refresh.empty() && s.tokens.access.empty())
        return (error = "Sign in with ChatGPT first (Connect your AI)", std::string());
    if (keychain::available()) { // another SculptForge (a command line, a second window) may have rotated them
        const Stored saved = readKeychain();
        if (!saved.tokens.refresh.empty() && saved.tokens.refresh != s.tokens.refresh) {
            if (force) force = saved.tokens.access == s.tokens.access;
            s.tokens = saved.tokens;
            std::lock_guard lock(gMutex);
            gState.tokens = saved.tokens;
        }
    }
    if (!force && !s.tokens.access.empty() && now() < s.tokens.accessExpiresAt - 60) return s.tokens.access;
    const HttpResponse r = postForm(kTokenUrl, form({{"grant_type", "refresh_token"},
                                                     {"client_id", s.reg.clientId},
                                                     {"refresh_token", s.tokens.refresh},
                                                     {"resource", kResource}}));
    Tokens t = s.tokens;
    std::string code;
    if (parseTokenReply(r.status, r.body, now(), t, code, error)) {
        saveTokens(t);
        std::lock_guard lock(gMutex);
        gState.tokens = t;
        return t.access;
    }
    static constexpr const char* kDead[] = {"invalid_grant", "invalid_refresh_token", "token_expired", "refresh_token_expired",
                                            "refresh_token_invalidated", "refresh_token_reused", "invalid_client"};
    if (std::find(std::begin(kDead), std::end(kDead), code) != std::end(kDead)) {
        forgetTokensLocked();
        error = "Your ChatGPT sign-in ended: sign in again (Connect your AI)";
    }
    return {};
}

std::string page(const std::string& text) {
    std::string escaped;
    for (const char c : text)
        escaped += c == '<' ? std::string("&lt;") : c == '>' ? std::string("&gt;") : c == '&' ? std::string("&amp;") : std::string(1, c);
    const std::string body = "<!doctype html><meta charset=\"utf-8\"><title>SculptForge</title>"
                             "<body style=\"font:18px sans-serif;max-width:32em;margin:20vh auto;padding:0 1em\"><h1>SculptForge</h1><p>" +
                             escaped + "</p>";
    return "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\n"
           "Referrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'\r\n"
           "Connection: close\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

// Waits for the browser's redirect. Anything else that knocks on the port (a wrong state, another path or Host) is
// turned away and the wait goes on.
bool awaitCallback(link::Socket& listener, uint16_t port, const std::string& state, const std::function<bool()>& cancel,
                   const Pages& pages, Callback& out, std::string& error) {
    const int64_t deadline = now() + kSignInSeconds;
    for (;;) {
        if ((cancel && cancel()) || httpAborted()) return (error = "Sign-in cancelled", false);
        if (now() >= deadline) return (error = "The sign-in took too long: try again", false);
        link::Socket client;
        if (!listener.accept(client, 200)) continue;
        std::string request, chunk;
        // A browser may open a spare connection and send nothing: don't let it hold up the real one for long.
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
        while (request.size() < 16384 && request.find("\r\n\r\n") == std::string::npos && std::chrono::steady_clock::now() < until) {
            if (!client.receiveSome(chunk, 4096, 100)) continue;
            request += chunk;
        }
        std::string sent;
        if (!parseCallback(request, port, state, out)) {
            client.sendAll("HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 0\r\n\r\n", sent);
            continue;
        }
        client.sendAll(page(out.error.empty() ? pages.done : pages.declined), sent);
        return true;
    }
}

} // namespace

// Set by the test hooks (setTransportForTests): tests keep covering the sign-in while it is switched off.
std::atomic<bool> gInTests{false};

bool offered() {
#if defined(SF_IOS) || defined(__ANDROID__)
    return false;
#else
    return kOffered || gInTests;
#endif
}

std::string randomToken() {
    const Bytes b = randomBytes(32);
    return base64Url(b.data(), b.size());
}

std::string pkceChallenge(const std::string& verifier) {
    const Bytes d = sha256(verifier);
    return base64Url(d.data(), d.size());
}

std::string newHostId() {
    Bytes b = randomBytes(16);
    b[6] = uint8_t((b[6] & 0x0f) | 0x40); // version 4
    b[8] = uint8_t((b[8] & 0x3f) | 0x80);
    static const char* hex = "0123456789abcdef";
    std::string out = "urn:uuid:";
    for (size_t i = 0; i < b.size(); ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) out += '-';
        out += hex[b[i] >> 4];
        out += hex[b[i] & 15];
    }
    return out;
}

std::string authorizeUrl(const AuthRequest& r) {
    const bool first = r.clientId.empty();
    std::string url = std::string(kAuthorizeUrl) + "?" + form({{"client_id", first ? std::string(kDynamicClient) : r.clientId}});
    if (first) url += "&" + form({{"agent_name_hint", kAgentName}});
    url += "&" + form({{"ext_agent_host_id", r.hostId},
                       {"response_type", "code"},
                       {"redirect_uri", r.redirectUri},
                       {"scope", kScopes},
                       {"resource", kResource},
                       {"state", r.state},
                       {"nonce", r.nonce},
                       {"code_challenge_method", "S256"},
                       {"code_challenge", r.challenge}});
    if (!first && !r.loginHint.empty()) url += "&" + form({{"login_hint", r.loginHint}});
    return url;
}

bool parseCallback(const std::string& request, uint16_t port, const std::string& state, Callback& out) {
    const size_t lineEnd = request.find("\r\n");
    if (lineEnd == std::string::npos || request.rfind("GET ", 0) != 0) return false;
    const size_t targetEnd = request.find(' ', 4);
    if (targetEnd == std::string::npos || targetEnd > lineEnd) return false;
    const std::string target = request.substr(4, targetEnd - 4);
    const std::string prefix = std::string(kCallbackPath) + "?";
    if (target.rfind(prefix, 0) != 0) return false;
    // A page on another site can't reach this with a name of its own (DNS rebinding): the Host must be ours.
    std::string headers = request.substr(lineEnd);
    std::transform(headers.begin(), headers.end(), headers.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (headers.find("\r\nhost: 127.0.0.1:" + std::to_string(port) + "\r\n") == std::string::npos) return false;
    auto decode = [](const std::string& s) {
        auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
        std::string o;
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '+') o += ' ';
            else if (s[i] == '%' && i + 2 < s.size() && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0) {
                o += char(hex(s[i + 1]) * 16 + hex(s[i + 2]));
                i += 2;
            } else o += s[i];
        }
        return o;
    };
    Callback c;
    for (size_t at = prefix.size(); at < target.size();) {
        size_t end = target.find('&', at);
        if (end == std::string::npos) end = target.size();
        const std::string pair = target.substr(at, end - at);
        const size_t eq = pair.find('=');
        const std::string name = pair.substr(0, eq), value = eq == std::string::npos ? std::string() : decode(pair.substr(eq + 1));
        if (name == "code") c.code = value;
        else if (name == "state") c.state = value;
        else if (name == "client_id") c.clientId = value;
        else if (name == "error") c.error = value;
        at = end + 1;
    }
    if (state.empty() || c.state != state || (c.code.empty() && c.error.empty())) return false;
    out = c;
    return true;
}

bool parseTokenReply(long status, const std::string& json, int64_t t, Tokens& out, std::string& code, std::string& error) {
    Json j;
    std::string parse;
    code.clear();
    if (!Json::parse(json, j, parse) || !j.isObject()) {
        error = status ? "Unexpected answer from OpenAI (HTTP " + std::to_string(status) + ")" : "Can't reach OpenAI";
        return false;
    }
    if (status != 200) {
        code = clean(j["error"].isString() ? j["error"].asString() : j["error"]["code"].asString(), 60);
        error = "OpenAI refused the sign-in (" + (code.empty() ? "HTTP " + std::to_string(status) : code) + ")";
        return false;
    }
    const std::string access = j["access_token"].asString(), type = j["token_type"].asString();
    if (access.empty() || (!type.empty() && type != "Bearer" && type != "bearer"))
        return (error = "Unexpected answer from OpenAI", false);
    out.access = access;
    if (!j["refresh_token"].asString().empty()) out.refresh = j["refresh_token"].asString();
    out.id = j["id_token"].asString();
    if (!j["scope"].asString().empty()) out.scopes = j["scope"].asString(); // (omitted on a refresh: unchanged)
    out.accessExpiresAt = t + int64_t(j["expires_in"].asNumber(3600));
    return true;
}

bool hasPlanScope(const std::string& scopes) {
    return (" " + scopes + " ").find(std::string(" ") + kPlanScope + " ") != std::string::npos;
}

std::vector<uint8_t> modPow(const std::vector<uint8_t>& base, const std::vector<uint8_t>& exponent,
                            const std::vector<uint8_t>& modulus) {
    size_t skip = 0;
    while (skip < modulus.size() && !modulus[skip]) ++skip;
    const Bytes trimmed(modulus.begin() + long(skip), modulus.end());
    if (trimmed.empty() || base.size() > trimmed.size()) return {};
    const Big m = toBig(trimmed);
    Big x = toBig(base);
    x.resize(m.size(), 0);
    if (notLess(x, m) || !(m[0] & 1)) return {}; // (an RSA modulus is odd)
    uint32_t inverse = 1;
    for (int i = 0; i < 5; ++i) inverse *= 2 - m[0] * inverse; // Newton: 1/m[0] mod 2^32
    inverse = 0u - inverse;
    const Big r2 = montgomeryOne(m);
    Big one(m.size(), 0);
    one[0] = 1;
    const Big xm = montgomery(x, r2, m, inverse);
    Big result = montgomery(one, r2, m, inverse);
    for (const uint8_t byte : exponent)
        for (int bit = 7; bit >= 0; --bit) {
            result = montgomery(result, result, m, inverse);
            if ((byte >> bit) & 1) result = montgomery(result, xm, m, inverse);
        }
    result = montgomery(result, one, m, inverse);
    Bytes out(trimmed.size());
    for (size_t i = 0; i < out.size(); ++i) out[out.size() - 1 - i] = uint8_t(result[i / 4] >> (8 * (i % 4)));
    return out;
}

bool verifyIdToken(const std::string& idToken, const std::string& jwks, const std::string& clientId, const std::string& nonce,
                   int64_t t, Claims& out, std::string& error) {
    const auto fail = [&error](const char* why) { return (error = std::string("OpenAI's sign-in answer didn't check out: ") + why, false); };
    const size_t a = idToken.find('.'), b = a == std::string::npos ? a : idToken.find('.', a + 1);
    if (b == std::string::npos || idToken.find('.', b + 1) != std::string::npos) return fail("not a token");
    Json header, claims, keys;
    std::string parse;
    if (!Json::parse(base64UrlDecode(idToken.substr(0, a)), header, parse) ||
        !Json::parse(base64UrlDecode(idToken.substr(a + 1, b - a - 1)), claims, parse) || !Json::parse(jwks, keys, parse))
        return fail("unreadable");
    if (header["alg"].asString() != "RS256") return fail("unexpected signature type");
    const Json* key = nullptr;
    for (const Json& k : keys["keys"].items())
        if (k["kty"].asString() == "RSA" && k["kid"].asString() == header["kid"].asString()) key = &k;
    if (!key) return fail("unknown signing key");
    const std::string nText = base64UrlDecode((*key)["n"].asString()), eText = base64UrlDecode((*key)["e"].asString());
    const std::string sigText = base64UrlDecode(idToken.substr(b + 1));
    Bytes n(nText.begin(), nText.end());
    while (!n.empty() && !n.front()) n.erase(n.begin());
    const Bytes e(eText.begin(), eText.end()), sig(sigText.begin(), sigText.end());
    if (n.size() < 256 || n.size() > 512 || e.empty() || e.size() > 4 || sig.size() != n.size()) return fail("bad signature");
    // PKCS#1 v1.5: the whole block is rebuilt and compared, so nothing in it is left to interpretation.
    static const uint8_t kSha256Info[] = {0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01,
                                          0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20};
    const Bytes digest = sha256(idToken.substr(0, b));
    Bytes expected = {0x00, 0x01};
    expected.resize(n.size() - sizeof kSha256Info - digest.size() - 1, 0xff);
    expected.push_back(0x00);
    expected.insert(expected.end(), std::begin(kSha256Info), std::end(kSha256Info));
    expected.insert(expected.end(), digest.begin(), digest.end());
    if (modPow(sig, e, n) != expected) return fail("bad signature");
    if (claims["iss"].asString() != kIssuer) return fail("wrong issuer");
    bool audience = claims["aud"].asString() == clientId;
    for (const Json& v : claims["aud"].items()) audience = audience || v.asString() == clientId;
    if (!audience) return fail("meant for another app");
    if (claims["exp"].asNumber(0) < double(t - 60)) return fail("expired");
    if (!nonce.empty() && claims["nonce"].asString() != nonce) return fail("not this sign-in");
    out.subject = claims["sub"].asString();
    out.email = clean(claims["email"].asString(), 80);
    if (out.subject.empty()) return fail("no account");
    return true;
}

std::vector<Model> parseModels(const std::string& json) {
    std::vector<Model> out;
    Json j;
    std::string parse;
    if (!Json::parse(json, j, parse)) return out;
    for (const Json& m : j["models"].items()) {
        const std::string slug = clean(m["slug"].asString(), 80);
        if (slug.empty() || m["visibility"].asString() != "list") continue;
        const std::string name = clean(m["display_name"].asString(), 80);
        out.push_back({slug, name.empty() ? slug : name});
    }
    return out;
}

std::string requestBody(const std::string& model, const std::string& instructions, const std::vector<Turn>& history) {
    Json input = Json::array();
    for (const Turn& t : history) {
        Json m = Json::object();
        m.set("role", t.user ? "user" : "assistant");
        m.set("content", t.text);
        input.push(m);
    }
    Json body = Json::object(); // (only fields the preview takes: no temperature, no max_output_tokens, no system item)
    body.set("model", model);
    body.set("instructions", instructions);
    body.set("input", input);
    body.set("store", false);
    body.set("stream", true);
    return body.dump();
}

Reply parseStream(long status, const std::string& body) {
    Reply r;
    std::string message, parse;
    const auto take = [&](const Json& e) {
        if (!e["code"].asString().empty()) r.code = clean(e["code"].asString(), 80);
        if (!e["message"].asString().empty()) message = clean(e["message"].asString(), 200);
    };
    if (status != 200) {
        Json j;
        if (Json::parse(body, j, parse)) {
            take(j["error"]);
            if (message.empty()) message = clean(j["detail"].asString(), 200);
        }
    } else {
        bool failed = false, completed = false;
        for (size_t at = 0; at < body.size();) {
            size_t end = body.find('\n', at);
            if (end == std::string::npos) end = body.size();
            const std::string line = body.substr(at, end - at);
            at = end + 1;
            if (line.rfind("data:", 0) != 0) continue;
            Json e;
            if (!Json::parse(line.substr(line.size() > 5 && line[5] == ' ' ? 6 : 5), e, parse)) continue;
            const std::string type = e["type"].asString();
            if (type == "response.output_text.delta") r.text += e["delta"].asString();
            else if (type == "response.completed") completed = true;
            else if (type == "response.failed") failed = true, take(e["response"]["error"]);
            else if (type == "response.incomplete") failed = true, message = "The answer was cut off";
            else if (type == "error") failed = true, take(e["error"].isObject() ? e["error"] : e);
        }
        r.ok = completed && !failed;
        if (r.ok) return r;
        if (!failed) message = "The answer was interrupted: try again";
    }
    r.limit = r.code == "subscription_sharing_usage_limit_exceeded";
    if (r.limit) r.error = "Your ChatGPT plan's usage limit is reached. Manage usage shows what is left.";
    else if (r.code == "subscription_sharing_user_not_eligible")
        r.error = "This ChatGPT account can't use its plan in other apps (OpenAI offers it to eligible Plus and Pro plans).";
    else if (r.code == "subscription_sharing_usage_unavailable" || r.code == "subscription_sharing_user_unavailable")
        r.error = "ChatGPT is busy right now: try again in a moment.";
    else
        r.error = "ChatGPT: " + (!message.empty() ? message : !r.code.empty() ? r.code : "HTTP " + std::to_string(status));
    return r;
}

Account account() {
    std::lock_guard lock(gMutex);
    Account a;
    a.signedIn = !gState.tokens.refresh.empty() || !gState.tokens.access.empty();
    a.remembered = !gState.reg.clientId.empty();
    a.kept = gState.kept;
    a.email = gState.reg.email;
    return a;
}

void loadSaved() {
    std::lock_guard use(gUseMutex);
    {
        std::lock_guard lock(gMutex);
        if (gLoaded) return;
    }
    const Stored s = readKeychain();
    std::lock_guard lock(gMutex);
    gState = s;
    gLoaded = true;
}

bool signIn(bool another, const std::function<bool(const std::string&)>& openBrowser, const std::function<bool()>& cancel,
            const Pages& pages, std::string& error) {
    if (!offered()) return (error = "Sign in with ChatGPT is not available in this version", false);
    loadSaved();
    Registration saved;
    std::string hostId;
    {
        std::lock_guard lock(gMutex);
        saved = another ? Registration{} : gState.reg;
        hostId = gState.hostId;
    }
    if (hostId.empty()) { // before the first sign-in, then kept for this install
        hostId = newHostId();
        keychain::store(kHostAccount, hostId);
        std::lock_guard lock(gMutex);
        gState.hostId = hostId;
    }
    link::Socket listener;
    uint16_t port = 0;
    if (!listener.listen("127.0.0.1", 0, port, error, 4)) return false; // this computer only, for this sign-in only
    AuthRequest request;
    request.clientId = saved.clientId;
    request.loginHint = saved.email;
    request.hostId = hostId;
    request.redirectUri = "http://127.0.0.1:" + std::to_string(port) + kCallbackPath;
    request.state = randomToken();
    request.nonce = randomToken();
    const std::string verifier = randomToken();
    request.challenge = pkceChallenge(verifier);
    if (!openBrowser(authorizeUrl(request))) return (error = "Sign-in cancelled", false);
    Callback callback;
    if (!awaitCallback(listener, port, request.state, cancel, pages, callback, error)) return false;
    listener.close(); // the port is shut before anything else happens
    if (!callback.error.empty())
        return (error = callback.error == "access_denied" ? "Sign-in was declined" : "OpenAI: " + clean(callback.error, 80), false);
    std::string clientId = saved.clientId;
    if (clientId.empty()) {
        clientId = callback.clientId;
        if (clientId.empty() || clientId == kDynamicClient) return (error = "OpenAI didn't finish registering SculptForge: try again", false);
    } else if (!callback.clientId.empty() && callback.clientId != clientId) {
        return (error = "OpenAI answered for a different registration: use a different account to start over", false);
    }
    const HttpResponse r = postForm(kTokenUrl, form({{"grant_type", "authorization_code"},
                                                     {"client_id", clientId},
                                                     {"code", callback.code},
                                                     {"code_verifier", verifier},
                                                     {"redirect_uri", request.redirectUri},
                                                     {"resource", kResource}}));
    Tokens tokens;
    std::string code;
    if (!parseTokenReply(r.status, r.body, now(), tokens, code, error)) return false;
    const std::string jwksUrl = discovered("jwks_uri", error);
    if (jwksUrl.empty()) return false;
    Claims claims;
    if (!verifyIdToken(tokens.id, get(jwksUrl, {}).body, clientId, request.nonce, now(), claims, error)) return false;
    if (!saved.subject.empty() && claims.subject != saved.subject)
        return (error = "That is a different ChatGPT account: choose \"Use a different account\"", false);
    if (!hasPlanScope(tokens.scopes)) {
        revoke(clientId, tokens.refresh);
        return (error = "Signed in, but using your ChatGPT plan was not allowed, so nothing changed. Sign in again and allow it.", false);
    }
    if (cancel && cancel()) return (revoke(clientId, tokens.refresh), error = "Sign-in cancelled", false);
    std::lock_guard use(gUseMutex);
    Registration oldReg;
    std::string oldRefresh;
    {
        std::lock_guard lock(gMutex);
        oldReg = gState.reg;
        oldRefresh = gState.tokens.refresh;
    }
    if (!oldRefresh.empty()) revoke(oldReg.clientId, oldRefresh); // the account being replaced
    tokens.id.clear(); // checked; not kept
    const Registration reg{clientId, claims.subject, claims.email};
    saveRegistration(reg);
    const bool kept = saveTokens(tokens);
    std::lock_guard lock(gMutex);
    gState.reg = reg;
    gState.tokens = tokens;
    gState.kept = kept;
    error.clear();
    return true;
}

bool signOut(std::string& error) {
    error.clear();
    loadSaved();
    std::lock_guard use(gUseMutex);
    std::string clientId, refresh;
    {
        std::lock_guard lock(gMutex);
        ++gGeneration;
        clientId = gState.reg.clientId;
        refresh = gState.tokens.refresh;
    }
    const bool confirmed = refresh.empty() || revoke(clientId, refresh);
    forgetTokensLocked();
    if (!confirmed)
        error = "Signed out here, but OpenAI did not confirm it. To be sure, disconnect SculptForge in ChatGPT's settings.";
    return confirmed;
}

std::vector<Model> listModels(std::string& error) {
    for (int attempt = 0; attempt < 2; ++attempt) {
        const std::string token = accessToken(attempt > 0, error);
        if (token.empty()) return {};
        const HttpResponse r = get(kModelsUrl, {"Authorization: Bearer " + token});
        if (r.status == 401 && !attempt) continue;
        if (r.status != 200) {
            error = r.status ? "ChatGPT: the model list failed (HTTP " + std::to_string(r.status) + ")" : "Can't reach OpenAI";
            return {};
        }
        std::vector<Model> out = parseModels(r.body);
        if (out.empty()) error = "Your ChatGPT account lists no models for other apps";
        else error.clear();
        return out;
    }
    return {};
}

Reply complete(const std::string& model, const std::string& instructions, const std::vector<Turn>& history) {
    Reply reply;
    uint64_t generation = 0;
    {
        std::lock_guard lock(gMutex);
        generation = gGeneration;
    }
    std::string use = model;
    if (use.empty()) { // none picked yet: the account's first
        const std::vector<Model> models = listModels(reply.error);
        if (models.empty()) return reply;
        use = models.front().slug;
    }
    const std::string body = requestBody(use, instructions, history);
    bool force = false, refreshed = false;
    for (int attempt = 0; attempt < 4; ++attempt) {
        const std::string token = accessToken(force, reply.error);
        force = false;
        if (token.empty()) return reply;
        const HttpResponse r = post(kResponsesUrl,
                                    {"Content-Type: application/json", "Accept: text/event-stream", "Authorization: Bearer " + token},
                                    body, 180);
        if (r.status == 0) {
            reply.error = "Can't reach OpenAI" + (r.error.empty() ? std::string() : ": " + r.error);
            return reply;
        }
        if (r.status == 401 && !refreshed) {
            force = refreshed = true;
            continue;
        }
        reply = parseStream(r.status, r.body);
        const bool busy = reply.code == "subscription_sharing_usage_unavailable" || reply.code == "subscription_sharing_user_unavailable";
        if (!busy || attempt >= 2) break;
        pause(attempt ? 5 : 2);
    }
    std::lock_guard lock(gMutex);
    if (generation != gGeneration) return {false, {}, {}, "Signed out of ChatGPT", false};
    return reply;
}

void setTransportForTests(Transport t) {
    gInTests = true;
    std::lock_guard use(gUseMutex);
    std::lock_guard lock(gMutex);
    gTransport = std::move(t);
    gState = {};
    gLoaded = false;
}
void setClockForTests(std::function<int64_t()> clock) { gClock = std::move(clock); }
void setSleepForTests(std::function<void(int)> sleep) { gSleep = std::move(sleep); }
void setAccountForTests(const std::string& email) {
    std::lock_guard use(gUseMutex);
    std::lock_guard lock(gMutex);
    gState = {};
    gLoaded = true;
    if (email.empty()) return;
    gState.reg = {"oaiapp_test", "test-subject", email};
    gState.tokens = {"test-access", "test-refresh", {}, kScopes, now() + 3600};
}

} // namespace sf::ai::chatgpt
