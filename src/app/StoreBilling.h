// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The store's billing (Google Play Billing in the Play build: android/app/src/play/.../PlayBilling.java), as seen by the
// app. Only a build with CMake SCULPTFORGE_STORE_BILLING ON has it (enabled()); every other build (desktop, the
// sideloaded APK, F-Droid) compiles this file without it, so none of them carries billing code or the cut-over.
// Calls go one way: the app asks the Java side to start, refresh, buy or open the subscription centre, and reads its
// state() text (core/StoreMembership.h parses it). No callbacks into native code, no thread of ours, no network of ours.
// The iPad (SF_IOS, src/app/IosStoreKit.swift, StoreKit 2): the same calls; the Swift side reports raw transactions and
// core/StoreMembership.h appleSnapshot turns them into the snapshot, so who is a member is decided in C++ (unit tested).
// A desktop build with the option ON (tests, screenshots) has a stand-in store that sells instantly and never charges; its
// env switches (UI tests): SF_STORE_FAKE_MEMBER / SF_STORE_FAKE_UNLOCK (already owned), SF_STORE_FAKE_RESTORABLE=member|unlock|both
// (owned by the account, listed only once Restore purchases asks), SF_STORE_FAKE_OFFLINE (the store can't be asked),
// SF_STORE_FAKE_NO_UNLOCK (the store doesn't sell the unlock).
#pragma once

#include <cstdint>
#include <string>

namespace sf::storebilling {

bool enabled();
// A members-only build (CMake SCULPTFORGE_STORE_GATE): the gate (core/StoreMembership.h) decides who sculpts.
bool gateOn();
// The desktop stand-in only (tests, screenshots): this device "had" a membership that has ended (SF_STORE_FAKE_ENDED).
bool fakeEnded();
void start();
void restore();        // Restore Purchases: the same as refresh() on Play; the App Store also syncs with the account first
void refresh();        // asks for the purchases again (Restore, the return to the foreground, every few hours)
bool buy(bool yearly); // opens the store's purchase window for a plan; false when the store isn't ready for it
bool buyUnlock();      // the one-time app unlock's purchase window (core/StoreMembership.h kUnlockProduct); false: not ready
void manage();         // the store's own subscription page (cancel, change the card)
std::string state();   // the snapshot text ("" while nothing is known)

} // namespace sf::storebilling
