// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The only file compiled with SF_STORE_BILLING (CMakeLists.txt: SCULPTFORGE_STORE_BILLING), so switching between the Play
// and the F-Droid build of one native folder rebuilds this file alone.
#include "app/StoreBilling.h"

#include "core/StoreMembership.h"

#include <cstdlib>
#include <ctime>
#include <mutex>
#include <string>

#ifndef SF_STORE_OWN
#define SF_STORE_OWN 0
#endif
#ifndef SF_STORE_FACTS
#define SF_STORE_FACTS 0
#endif

#if defined(__APPLE__)
#include <TargetConditionals.h> // (TARGET_OS_SIMULATOR for the demo plans below)
#endif

#if SF_STORE_BILLING && defined(__ANDROID__)
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

#ifndef SF_STORE_BILLING
#define SF_STORE_BILLING 0
#endif
#ifndef SF_IOS
#define SF_IOS 0
#endif
#ifndef SF_STORE_GATE
#define SF_STORE_GATE 0
#endif

namespace sf::storebilling {

bool enabled() { return SF_STORE_BILLING != 0; }
bool factsShown() { return SF_STORE_FACTS != 0; }

#if !SF_STORE_BILLING

bool gateOn() { return false; }
bool fakeEnded() { return false; }
bool ownOffered() { return false; }
void start() {}
void refresh() {}
void restore() {}
bool buy(bool) { return false; }
bool buyUnlock() { return false; }
bool buyTrial() { return false; }
void noteTrialSeen(int64_t) {}
void manage() {}
std::string state() { return ""; }

#elif defined(__ANDROID__)

bool gateOn() { return SF_STORE_GATE != 0; }
bool fakeEnded() { return false; }
bool ownOffered() { return SF_STORE_OWN != 0; }

namespace {

// org.sculptforge.app.PlayBilling through the activity's class loader (FindClass on SDL's thread only sees the system's).
// Kept as a global reference after the first look-up; null when the APK has no such class (not a Play build).
jclass billingClass(JNIEnv* env, jobject activity) {
    static jclass cls = nullptr;
    static bool looked = false;
    if (looked) return cls;
    looked = true;
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getLoader = actCls ? env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;") : nullptr;
    jobject loader = getLoader ? env->CallObjectMethod(activity, getLoader) : nullptr;
    jclass loaderCls = env->FindClass("java/lang/ClassLoader");
    jmethodID load = loaderCls ? env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;") : nullptr;
    jstring name = env->NewStringUTF("org.sculptforge.app.PlayBilling");
    jobject found = (loader && load && name) ? env->CallObjectMethod(loader, load, name) : nullptr;
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        found = nullptr;
    }
    if (found) cls = static_cast<jclass>(env->NewGlobalRef(found));
    for (jobject o : {static_cast<jobject>(actCls), loader, static_cast<jobject>(loaderCls), static_cast<jobject>(name), found})
        if (o) env->DeleteLocalRef(o);
    return cls;
}

struct Call {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
    jclass cls = (env && activity) ? billingClass(env, activity) : nullptr;
    ~Call() {
        if (env && env->ExceptionCheck()) env->ExceptionClear();
        if (env && activity) env->DeleteLocalRef(activity);
    }
    jmethodID method(const char* name, const char* sig) const {
        jmethodID m = cls ? env->GetStaticMethodID(cls, name, sig) : nullptr;
        if (!m && cls && env->ExceptionCheck()) env->ExceptionClear();
        return m;
    }
};

} // namespace

void start() {
    Call c;
    if (jmethodID m = c.method("start", "(Landroid/app/Activity;)V")) c.env->CallStaticVoidMethod(c.cls, m, c.activity);
}

void refresh() {
    Call c;
    if (jmethodID m = c.method("refresh", "()V")) c.env->CallStaticVoidMethod(c.cls, m);
}

void restore() { refresh(); } // (Play: the purchases are asked again; nothing more to sync)

bool buy(bool yearly) {
    Call c;
    jmethodID m = c.method("buy", "(Landroid/app/Activity;Ljava/lang/String;)Z");
    if (!m) return false;
    jstring id = c.env->NewStringUTF(yearly ? store::kProductYearly : store::kProductMonthly);
    const bool ok = id && c.env->CallStaticBooleanMethod(c.cls, m, c.activity, id);
    if (id) c.env->DeleteLocalRef(id);
    return ok && !c.env->ExceptionCheck();
}

bool buyUnlock() {
    Call c;
    jmethodID m = c.method("buyUnlock", "(Landroid/app/Activity;)Z");
    if (!m) return false;
    const bool ok = c.env->CallStaticBooleanMethod(c.cls, m, c.activity);
    return ok && !c.env->ExceptionCheck();
}

bool buyTrial() {
    Call c;
    jmethodID m = c.method("startTrial", "()Z");
    if (!m) return false;
    const bool ok = c.env->CallStaticBooleanMethod(c.cls, m);
    return ok && !c.env->ExceptionCheck();
}

void noteTrialSeen(int64_t seen) {
    Call c;
    if (jmethodID m = c.method("noteTrialSeen", "(J)V")) c.env->CallStaticVoidMethod(c.cls, m, jlong(seen));
}

void manage() {
    Call c;
    if (jmethodID m = c.method("manage", "(Landroid/app/Activity;)V")) c.env->CallStaticVoidMethod(c.cls, m, c.activity);
}

std::string state() {
    Call c;
    jmethodID m = c.method("state", "()Ljava/lang/String;");
    if (!m) return "";
    auto text = static_cast<jstring>(c.env->CallStaticObjectMethod(c.cls, m));
    std::string out;
    if (text && !c.env->ExceptionCheck()) {
        if (c.env->GetStringUTFLength(text) <= jsize(store::kSnapshotMax)) { // (longer: refused, never copied)
            if (const char* chars = c.env->GetStringUTFChars(text, nullptr)) {
                out = chars;
                c.env->ReleaseStringUTFChars(text, chars);
            }
        }
    }
    if (text) c.env->DeleteLocalRef(text);
    return out;
}

#elif SF_IOS

// The Swift side (IosStoreKit.swift): plain integers and one buffer the caller owns; it never calls back into this program.
extern "C" {
void sf_iap_start(void);
void sf_iap_refresh(void);
void sf_iap_restore(void);
int sf_iap_buy(int yearly);
int sf_iap_buy_unlock(void);
int sf_iap_buy_trial(void);
void sf_iap_manage(void);
long sf_iap_state(char* buffer, long capacity);
}

bool gateOn() { return SF_STORE_GATE != 0; }
bool fakeEnded() { return false; }
bool ownOffered() { return SF_STORE_OWN != 0; }
void start() { sf_iap_start(); }
void refresh() { sf_iap_refresh(); }
void restore() { sf_iap_restore(); }
bool buy(bool yearly) { return sf_iap_buy(yearly ? 1 : 0) != 0; }
bool buyUnlock() { return sf_iap_buy_unlock() != 0; }
bool buyTrial() { return sf_iap_buy_trial() != 0; }
void noteTrialSeen(int64_t) {}
void manage() { sf_iap_manage(); }

std::string state() {
    char raw[store::kAppleRawMax + 1];
    const long n = sf_iap_state(raw, long(sizeof raw));
    if (n <= 0) return "";
    std::string out;
    if (!store::appleSnapshot(std::string_view(raw, size_t(n)), int64_t(std::time(nullptr)), out).empty()) return "";
    // Screenshots and the simulator check (tools/ci/ios-store-sim.sh): the plans' price and trial text of
    // packaging/ios/SculptForge.storekit, so the buttons can be seen where StoreKit has no products. Only text: no purchase
    // can start from it (sf_iap_buy finds no product) and it never makes a member.
    // A device build has no such hook at all (cto 12-08): it is compiled for the simulator only.
#if TARGET_OS_SIMULATOR
    if (std::getenv("SF_STORE_DEMO_PLANS")) {
        out += "billing=ready\nprice.monthly=$5.00\nprice.yearly=$48.00\ntrial.monthly=P7D\ntrial.yearly=P7D\n";
        if (ownOffered()) out += "price.unlock=$12.34\ntrial.app=1\n"; // (a made-up number, not a price)
    }
#endif
    return out;
}

#else // a desktop build with the option on: the stand-in store (UI tests and screenshots; it never charges anyone)

namespace {
std::mutex mu;
bool envOn(const char* name) { // (a script can switch it off again with 0)
    const char* v = std::getenv(name);
    return v && std::string(v) != "0";
}
bool restorableIs(const char* what) { // SF_STORE_FAKE_RESTORABLE=member|unlock|both
    const char* v = std::getenv("SF_STORE_FAKE_RESTORABLE");
    return v && (std::string(v) == what || (std::string(v) == "both" && (std::string(what) == "member" || std::string(what) == "unlock")));
}
// What the stand-in account bought here, and whether Restore has asked (a restorable purchase is listed from then on).
bool boughtMember = false, boughtUnlock = false; // (the switches are read when asked: a script sets them after the app started)
int64_t trialStarted = 0;
bool restored = false;
const char* product = store::kProductYearly;
const char* flow = "idle";
unsigned gen = 0;
} // namespace

bool gateOn() { return SF_STORE_GATE != 0 || std::getenv("SF_STORE_FAKE_GATE") != nullptr; } // (stand-in: UI tests)
bool fakeEnded() { return std::getenv("SF_STORE_FAKE_ENDED") != nullptr; }
bool ownOffered() { return SF_STORE_OWN != 0; }
void start() {
    std::lock_guard<std::mutex> lock(mu);
    if (gen == 0) gen = 1; // (the stand-in answers at once)
}
void refresh() {
    std::lock_guard<std::mutex> lock(mu);
    ++gen;
}
void restore() {
    std::lock_guard<std::mutex> lock(mu);
    restored = true;
    ++gen;
}
bool buy(bool yearly) {
    std::lock_guard<std::mutex> lock(mu);
    boughtMember = true;
    product = yearly ? store::kProductYearly : store::kProductMonthly;
    flow = "done";
    ++gen;
    return true;
}
bool buyUnlock() {
    std::lock_guard<std::mutex> lock(mu);
    if (envOn("SF_STORE_FAKE_NO_UNLOCK")) return false;
    boughtUnlock = true;
    flow = "done";
    ++gen;
    return true;
}
bool buyTrial() {
    std::lock_guard<std::mutex> lock(mu);
    if (envOn("SF_STORE_FAKE_NO_TRIAL")) return false;
    if (trialStarted == 0) trialStarted = int64_t(std::time(nullptr)); // (once, as the store does)
    flow = "done";
    ++gen;
    return true;
}
void noteTrialSeen(int64_t) {}
void manage() {}
std::string state() {
    std::lock_guard<std::mutex> lock(mu);
    const char* price = std::getenv("SF_STORE_FAKE_PRICE"); // (a long local price, for the layout tests)
    std::string s = "sfstore 1\nbilling=ready\nprice.monthly=" + std::string(price ? price : "US$4.99") +
                    "\nprice.yearly=" + (price ? price : "US$47.99") + "\n";
    if (!envOn("SF_STORE_FAKE_NO_UNLOCK")) s += std::string("price.unlock=") + (price ? price : "US$12.34") + "\n"; // (a stand-in number)
    s += std::string("flow=") + flow + "\n";
    if (!std::getenv("SF_STORE_FAKE_ENDED")) s += "trial.monthly=P7D\ntrial.yearly=P7D\n"; // (a trial is once per person)
    if (envOn("SF_STORE_FAKE_NO_PRICES")) s += "price.monthly=\nprice.yearly=\nprice.unlock=\nerror=Play billing 2\n"; // (offline; the last of a repeated key counts)
    if (envOn("SF_STORE_FAKE_OFFLINE")) return s + "purchases=error\ngen=" + std::to_string(gen) + "\nerror=offline\n"; // (no answer)
    if (gen > 0) s += "purchases=ok\ngen=" + std::to_string(gen) + "\n";
    const bool lapsed = std::getenv("SF_STORE_FAKE_LAPSED"); // (the membership ran out while the app was open)
    if (!lapsed && (boughtMember || envOn("SF_STORE_FAKE_MEMBER") || (restored && restorableIs("member")))) s += std::string("member=1\nrenewing=1\nproduct=") + product + "\n";
    if (const char* end = envOn("SF_STORE_FAKE_FLOW") ? std::getenv("SF_STORE_FAKE_FLOW") : nullptr)
        return s + "trial.start=" + std::to_string(std::time(nullptr) - 86400) + "\nflow=" + end + "\n"; // (the window ended so, and nothing is listed)
    if (envOn("SF_STORE_FAKE_UNVERIFIED")) s += "unverified=1\nenv=Sandbox\nfacts=build 1; window error app_unlock unverified; products 2; app_unlock now 0/1/0\n";
    if (envOn("SF_STORE_FAKE_UNVERIFIED")) boughtUnlock = false;
    if (boughtUnlock || envOn("SF_STORE_FAKE_UNLOCK") || (restored && restorableIs("unlock"))) s += "unlock=1\n";
    if (!envOn("SF_STORE_FAKE_NO_TRIAL")) s += "trial.app=1\n";
    int64_t started = trialStarted;
    if (const char* ago = std::getenv("SF_STORE_FAKE_TRIAL"); ago && (!restorableIs("trial") || restored))
        started = int64_t(std::time(nullptr)) - std::atoll(ago) * 86400;
    if (started > 0) s += "trial.start=" + std::to_string(started) + "\n";
    if (const char* r = std::getenv("SF_STORE_FAKE_RESTORE"); r && std::string(r) != "done")
        s += std::string("restore=") + r + "\n"; // (the App Store's: "asking", "failed", "cancelled")
    return s;
}

#endif

} // namespace sf::storebilling
