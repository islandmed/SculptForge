// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The AI switch (Preferences > AI > Enable AI features). Off: the AI commands
// (brush designer, image / text to 3D, ComfyUI) are not registered, so no menu,
// shelf, command palette, script or MCP tool reaches them, and every AI network
// entry point refuses before it sends anything. The rest (community brushes,
// update check, bridges, the MCP server itself) is not AI and stays.
// Studios: SF_AI=off in the environment (or --no-ai) wins over the saved choice.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace sf::ai {

inline constexpr const char* kPrivacyLine =
    "Your art is never uploaded or used for training. AI features run only when you use them and can be turned off.";

// SF_AI: "off" / "0" / "false" / "no" = Off, "on" / "1" / "true" / "yes" = On, anything else = None.
enum class AiOverride { None, Off, On };
AiOverride aiEnvOverride();
void setAiForcedOff(bool off); // --no-ai: as SF_AI=off for this process
// Studio mode locks AI off unless its profile says "ai": true (core/StudioProfile.h).
void setStudioAiAllowed(bool on);
// False on a build with no HTTP transport (the iPad and Android apps: no libcurl there, ai/Http.h): every AI service
// would fail, so AI is off and locked, and nothing AI is shown (no entry point that can only fail; App Store review).
bool aiAvailable();
inline constexpr const char* kAiUnavailable = "AI features aren't available in this version of SculptForge yet";
// True when the environment, --no-ai, studio mode or a studio's policy decides, so the saved choice can't change it.
bool aiPolicyLocked();
// True when a studio's policy file (core/ManagedPolicy.h) decides: the UI says "Managed by your studio".
bool aiManaged();
// The effective switch: the environment (or --no-ai) wins over the saved preference.
bool aiFeaturesAllowed(bool saved);

// The process-wide gate every AI entry point checks (default on).
void setAiEnabled(bool on);
bool aiEnabled();
// The error AI entry points return while it is off.
std::string aiOffError();

// The commands that exist only while AI is on.
const std::vector<std::string>& aiCommandNames();
bool isAiCommand(std::string_view name);

} // namespace sf::ai
