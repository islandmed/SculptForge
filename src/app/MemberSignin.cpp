// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The only file compiled with SF_MEMBER_SIGNIN (CMakeLists.txt: SCULPTFORGE_MEMBER_SIGNIN), so switching flavours of one
// native folder rebuilds this file alone.
#include "app/MemberSignin.h"

#include <cstdlib>
#include <ctime>
#include <mutex>

#if SF_MEMBER_SIGNIN && defined(__ANDROID__)
#include <SDL3/SDL_system.h>
#include <jni.h>
#elif SF_MEMBER_SIGNIN && !SF_IOS
#include "../../tests/member_token_fixtures.h" // (the stand-in's fixed tokens and their throwaway public keys)
#endif

#ifndef SF_MEMBER_SIGNIN
#define SF_MEMBER_SIGNIN 0
#endif
#ifndef SF_IOS
#define SF_IOS 0
#endif
#ifndef SF_STORE_BILLING
#define SF_STORE_BILLING 0
#endif

namespace sf::membersignin {

bool enabled() { return SF_MEMBER_SIGNIN != 0; }
bool signinOnly() { return SF_MEMBER_SIGNIN != 0 && SF_STORE_BILLING == 0; }

#if !SF_MEMBER_SIGNIN

membertoken::Keys keys() { return {}; }
int64_t clockShift() { return 0; }
void start() {}
bool submit(const std::string&) { return false; }
void commit(bool) {}
void check() {}
void forget() {}
void removeDevice(const std::string&) {}
std::string state() { return ""; }

#elif defined(__ANDROID__)

membertoken::Keys keys() { return membertoken::compiledKeys(); }
int64_t clockShift() { return 0; }

namespace {

// org.sculptforge.app.MemberSignin through the activity's class loader (FindClass on SDL's thread only sees the system's).
jclass signinClass(JNIEnv* env, jobject activity) {
    static jclass cls = nullptr;
    static bool looked = false;
    if (looked) return cls;
    looked = true;
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getLoader = actCls ? env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;") : nullptr;
    jobject loader = getLoader ? env->CallObjectMethod(activity, getLoader) : nullptr;
    jclass loaderCls = env->FindClass("java/lang/ClassLoader");
    jmethodID load = loaderCls ? env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;") : nullptr;
    jstring name = env->NewStringUTF("org.sculptforge.app.MemberSignin");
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
    jclass cls = (env && activity) ? signinClass(env, activity) : nullptr;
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

bool submit(const std::string& code) {
    Call c;
    jmethodID m = c.method("submit", "(Ljava/lang/String;)Z");
    if (!m) return false;
    jstring s = c.env->NewStringUTF(code.c_str());
    const bool ok = s && c.env->CallStaticBooleanMethod(c.cls, m, s);
    if (s) c.env->DeleteLocalRef(s);
    return ok && !c.env->ExceptionCheck();
}

void commit(bool keep) {
    Call c;
    if (jmethodID m = c.method("commit", "(Z)V")) c.env->CallStaticVoidMethod(c.cls, m, jboolean(keep));
}

void check() {
    Call c;
    if (jmethodID m = c.method("check", "()V")) c.env->CallStaticVoidMethod(c.cls, m);
}

void forget() {
    Call c;
    if (jmethodID m = c.method("forget", "()V")) c.env->CallStaticVoidMethod(c.cls, m);
}

void removeDevice(const std::string& id) {
    Call c;
    jmethodID m = c.method("removeDevice", "(Ljava/lang/String;)V");
    if (!m) return;
    jstring s = c.env->NewStringUTF(id.c_str());
    if (s) c.env->CallStaticVoidMethod(c.cls, m, s);
    if (s) c.env->DeleteLocalRef(s);
}

std::string state() {
    Call c;
    jmethodID m = c.method("state", "()Ljava/lang/String;");
    if (!m) return "";
    auto text = static_cast<jstring>(c.env->CallStaticObjectMethod(c.cls, m));
    std::string out;
    if (text && !c.env->ExceptionCheck()) {
        if (c.env->GetStringUTFLength(text) <= jsize(membertoken::kStateMax)) { // (longer: refused, never copied)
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

// The Swift side (IosMemberSignin.swift): plain integers, copied text and one buffer the caller owns; it never calls back.
extern "C" {
void sf_signin_start(void);
int sf_signin_submit(const char* code);
void sf_signin_commit(int keep);
void sf_signin_check(void);
void sf_signin_forget(void);
void sf_signin_remove_device(const char* id);
long sf_signin_state(char* buffer, long capacity);
}

membertoken::Keys keys() { return membertoken::compiledKeys(); }
int64_t clockShift() { return 0; }
void start() { sf_signin_start(); }
bool submit(const std::string& code) { return sf_signin_submit(code.c_str()) != 0; }
void commit(bool keep) { sf_signin_commit(keep ? 1 : 0); }
void check() { sf_signin_check(); }
void forget() { sf_signin_forget(); }
void removeDevice(const std::string& id) { sf_signin_remove_device(id.c_str()); }
std::string state() {
    char raw[membertoken::kStateMax + 1];
    const long n = sf_signin_state(raw, long(sizeof raw));
    return n > 0 ? std::string(raw, size_t(n)) : std::string();
}

#else // a desktop build with the option on: the stand-in service (UI tests and screenshots; it never connects)

namespace {
std::mutex mu;
bool hasCode = std::getenv("SF_SIGNIN_FAKE_CODE") != nullptr;
bool pending = false;
bool removed = false; // (SF_SIGNIN_FAKE=full: one device was signed out, so the next answer is a grant)
unsigned gen = 0;
std::string net = "none";
std::string body;

void answer() { // (called with mu held)
    ++gen;
    if (!hasCode && !pending) {
        net = "none";
        body.clear();
        return;
    }
    const char* how = std::getenv("SF_SIGNIN_FAKE");
    const std::string h = how ? how : "grant";
    net = h == "offline" || h == "limited" || h == "refused" || h == "failed" ? h // (429, 403, 503...)
          : h == "full" && !removed ? "devices" : h == "new_devices" ? "newdevices" : "ok";
    using namespace member_token_fixtures; // own: the app is theirs, no membership (own_other: another member's such code)
    body = net != "ok"        ? ""
           : h == "refuse"      ? kRevokedNewer
           : h == "own"         ? kOwn
           : h == "own_other"   ? kOwnOtherMember
           : h == "own_later"   ? kOwnLater // (asked again after 92 days)
           : h == "own_newer"   ? kOwnNewer // (a day after grant)
           : h == "grant_owned" ? kGrantOwned
           : h == "grant_unchecked" ? kGrantUnchecked
           : h == "grant_not_owned" ? kGrantNotOwned // (grant: a service that doesn't say)
                                    : kGrant;
}
} // namespace

membertoken::Keys keys() {
    membertoken::Keys k;
    membertoken::keysFromHex(member_token_fixtures::kCurrentKey, member_token_fixtures::kNextKey, k);
    return k;
}
int64_t clockShift() {
    static const int64_t shift = member_token_fixtures::kT - int64_t(std::time(nullptr)); // (the fixed tokens' time)
    return shift;
}
void start() {
    std::lock_guard<std::mutex> lock(mu);
    if (gen == 0) answer();
}
bool submit(const std::string& code) {
    std::lock_guard<std::mutex> lock(mu);
    if (code.empty()) return false;
    pending = true;
    answer();
    return true;
}
void commit(bool keep) {
    std::lock_guard<std::mutex> lock(mu);
    if (keep && pending) hasCode = true;
    pending = false;
}
void check() {
    std::lock_guard<std::mutex> lock(mu);
    answer();
}
void forget() {
    std::lock_guard<std::mutex> lock(mu);
    hasCode = false;
    body.clear();
    net = "none";
}
void removeDevice(const std::string&) {
    std::lock_guard<std::mutex> lock(mu);
    removed = true;
    answer();
}
std::string state() {
    std::lock_guard<std::mutex> lock(mu);
    std::string out = std::string("sfsignin 1\ninstall=") + member_token_fixtures::kInstall + "\ncode=" + (hasCode ? "1" : "0") +
                      "\nbusy=0\ngen=" + std::to_string(gen) + "\nnet=" + net + "\nbody=" + body + "\n";
    if (net == "devices") // (Pixel 9 Pro, Galaxy Tab S9: the two devices of a membership)
        out += "devices=0123456789ab,1799971200,UGl4ZWwgOSBQcm8;abcdef012345,1799539200,R2FsYXh5IFRhYiBTOQ\n";
    return out;
}

#endif

} // namespace sf::membersignin
