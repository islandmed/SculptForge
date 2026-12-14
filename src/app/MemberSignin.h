// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Member sign-in (docs/design/member-signin.md), as seen by the app: the Android builds for members (the members' APK and
// the Play build) ask our sign-in service for a signed token with the member code from the welcome mail. Only a build
// with CMake SCULPTFORGE_MEMBER_SIGNIN ON has it (enabled()); desktop builds compile this file without it.
// The platform side (android/app/src/member/.../MemberSignin.java) keeps the code and the install id encrypted with an
// Android Keystore key, makes the one HTTPS request and reports what came back as text (core/MemberToken.h parseReport);
// the app reads the token itself (core/MemberToken.h): the Java side never decides who is a member. Calls go one way, no
// callbacks into native code. A desktop build with the option ON (tests, screenshots) has a stand-in service that answers
// with fixed tokens (SF_SIGNIN_FAKE=grant|refuse|offline|full|own|own_other|grant_owned|grant_unchecked) and never connects.
#pragma once

#include "core/MemberToken.h"

#include <cstdint>
#include <string>

namespace sf::membersignin {

bool enabled();
// A sign-in-only build (the members' APK: no store): the members-only gate rests on sign-in alone.
bool signinOnly();
// The keys answers are checked with: the compiled-in ones (the desktop stand-in: its fixed test keys).
membertoken::Keys keys();
// Seconds added to the clock for sign-in (0; the desktop stand-in: its fixed tokens' issue time).
int64_t clockShift();
void start();                     // reads the stored code and install id; asks the service when a code is stored
// A new code (already normalized): held as pending and asked with at once; false when not possible. The stored code stays
// until commit(true) (the service granted the new one); commit(false) drops the pending code (a typo never signs anyone out).
bool submit(const std::string& code);
void commit(bool keep);
void check();                     // asks the service now (start, back in front, every 12 hours); does nothing without a code
void forget();                    // removes the stored code
// The membership has its 3 devices (Net::Devices): signs out the one with this id (12 hex), then asks again with the pending
// code. Nobody else is signed out.
void removeDevice(const std::string& id);
std::string state();              // the report text ("" while nothing is known)

} // namespace sf::membersignin
