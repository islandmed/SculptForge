// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sign in with ChatGPT: the AI Brush runs on the artist's own ChatGPT plan. This is OpenAI's flow for open-source,
// locally hosted apps and nothing else (developers.openai.com/siwc/token-sharing-open-source): OAuth 2.0 with PKCE as a
// public client that registers itself during the artist's first sign-in (no client secret, no API key, no id of ours or
// of another app), then the public Responses API. Free for everyone: no membership check anywhere near it.
//
// The sign-in opens the artist's browser and listens on 127.0.0.1, on a port the system picks, only until OpenAI
// sends the browser back (or Cancel, or ten minutes). Tokens live in the OS keychain (accounts "chatgpt/..."), never
// in ai.json, project files, logs or command output; with no keychain they last until the app quits. They are sent
// only to the fixed OpenAI addresses below, whatever an endpoint setting or a command argument says.
#pragma once

#include "ai/Http.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sf::ai::chatgpt {

// THE OFF SWITCH (OpenAI's terms change, or they say no): false removes the provider, its screens and its requests.
inline constexpr bool kOffered = true;
// kOffered, on a desktop (the iPad and Android apps don't offer it).
bool offered();

inline constexpr const char* kPresetId = "chatgpt"; // ai/Providers.h, the studio policy's ai.providers, Allow
inline constexpr const char* kIssuer = "https://auth.openai.com";
inline constexpr const char* kAuthorizeUrl = "https://auth.openai.com/api/accounts/authorize";
inline constexpr const char* kTokenUrl = "https://auth.openai.com/api/accounts/oauth/token";
inline constexpr const char* kDiscoveryUrl = "https://auth.openai.com/.well-known/openid-configuration";
inline constexpr const char* kResource = "https://api.openai.com/v1";
inline constexpr const char* kModelsUrl = "https://api.openai.com/v1/models";
inline constexpr const char* kResponsesUrl = "https://api.openai.com/v1/responses";
inline constexpr const char* kUsageUrl = "https://chatgpt.com/settings/usage";
inline constexpr const char* kScopes = "openid profile email offline_access resource.invoke chatgpt.tokens.use.direct";
inline constexpr const char* kPlanScope = "chatgpt.tokens.use.direct";

// --- the protocol (pure: tests/test_chatgpt.cpp) -----------------------------------------------------------------
std::string randomToken();                              // 32 bytes from the OS, base64url (43 characters)
std::string pkceChallenge(const std::string& verifier); // S256: base64url(SHA-256(verifier)), no padding
std::string newHostId();                                // "urn:uuid:<v4>": this install, nothing about the user

struct AuthRequest {
    std::string clientId; // "" = first sign-in: the client registers itself (dynamic_agent_client)
    std::string hostId, redirectUri, state, nonce, challenge, loginHint;
};
std::string authorizeUrl(const AuthRequest& r);

struct Callback {
    std::string code, state, clientId, error;
};
// The HTTP request the browser made to the loopback listener: a GET of /auth/callback for this port (the Host header
// must say 127.0.0.1:PORT) carrying STATE. False for anything else; the listener then keeps waiting.
bool parseCallback(const std::string& request, uint16_t port, const std::string& state, Callback& out);

struct Tokens {
    std::string access, refresh, id, scopes;
    int64_t accessExpiresAt = 0;
};
// The token endpoint's answer (code exchange or refresh). CODE gets OAuth's error code ("invalid_grant", ...).
bool parseTokenReply(long status, const std::string& json, int64_t now, Tokens& out, std::string& code, std::string& error);
bool hasPlanScope(const std::string& scopes);

// base^exponent mod modulus, all big-endian bytes (an RSA public-key operation: nothing secret goes through it here).
std::vector<uint8_t> modPow(const std::vector<uint8_t>& base, const std::vector<uint8_t>& exponent,
                            const std::vector<uint8_t>& modulus);
struct Claims {
    std::string subject, email;
};
// The ID token: RS256 signature against JWKS, then issuer, audience (CLIENT_ID), expiry, nonce ("" = not checked) and a
// subject.
bool verifyIdToken(const std::string& idToken, const std::string& jwks, const std::string& clientId, const std::string& nonce,
                   int64_t now, Claims& out, std::string& error);

struct Model {
    std::string slug, name;
};
std::vector<Model> parseModels(const std::string& json); // visibility "list" only, in the server's order

struct Turn {
    bool user = true;
    std::string text;
};
std::string requestBody(const std::string& model, const std::string& instructions, const std::vector<Turn>& history);

struct Reply {
    bool ok = false;
    std::string text, code, error; // code: OpenAI's error code ("subscription_sharing_usage_limit_exceeded", ...)
    bool limit = false;            // the plan's usage limit: offer "Manage usage"
};
// The Responses stream (server-sent events), or the JSON of a request refused before the stream. Success only after
// response.completed.
Reply parseStream(long status, const std::string& body);

// --- the signed-in account ---------------------------------------------------------------------------------------
struct Account {
    bool signedIn = false;
    bool remembered = false; // signed in once: the next sign-in reuses its registration
    bool kept = true;        // false: no keychain, so this sign-in ends when the app quits
    std::string email;
};
Account account();  // from memory (loadSaved or a sign-in put it there): safe to call every frame
void loadSaved();   // reads the keychain once (blocking: a worker thread)

struct Pages { // what the browser shows after the redirect (translated by the caller)
    std::string done = "Signed in. You can close this tab and go back to SculptForge.";
    std::string declined = "Sign-in was not completed. You can close this tab and go back to SculptForge.";
};
// The whole sign-in (blocking: a worker thread). OPEN_BROWSER gets the address to open; false stops. ANOTHER = register a
// different ChatGPT account instead of the remembered one. True once signed in with the plan permission.
bool signIn(bool another, const std::function<bool(const std::string& url)>& openBrowser, const std::function<bool()>& cancel,
            const Pages& pages, std::string& error);
// Revokes the session at OpenAI and forgets the tokens here (blocking). The tokens are gone either way; false with ERROR
// set when OpenAI did not confirm the revocation.
bool signOut(std::string& error);

std::vector<Model> listModels(std::string& error);                                                  // blocking
Reply complete(const std::string& model, const std::string& instructions, const std::vector<Turn>& history); // blocking

// --- tests -------------------------------------------------------------------------------------------------------
struct Transport {
    std::function<HttpResponse(const std::string& url, const std::vector<std::string>& headers)> get;
    std::function<HttpResponse(const std::string& url, const std::vector<std::string>& headers, const std::string& body)> post;
};
void setTransportForTests(Transport t);                  // {} = the real one; forgets what is in memory
void setClockForTests(std::function<int64_t()> now);
void setSleepForTests(std::function<void(int seconds)> sleep);
void setAccountForTests(const std::string& email);       // signed in as EMAIL with made-up tokens ("" = signed out)

} // namespace sf::ai::chatgpt
