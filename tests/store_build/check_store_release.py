#!/usr/bin/env python3
"""What keeps the store builds honest, that no C++ test reaches.

  check_store_release.py REPO          the sources:
    - SCULPTFORGE_STORE_OWN (the app trial and one-time unlock) is OFF in a plain build, on in the scripts that make the store
      builds, and no workflow says otherwise;
    - the stand-in store's switches and the UI tests' store verbs are not compiled into an Android or iPad build;
    - the StoreKit test file is never bundled, and the screens name no price of their own;
    - the Play glue asks for one-time products only with the option, and Android's backup takes the
      app trial's preferences and nothing else (users' projects stay on the device).
  check_store_release.py --shipped P   a shipped build (a library, a binary, or an app folder): the same, on what was built.
"""
import pathlib
import re
import sys

NEVER_SHIPPED = (b"SF_STORE_FAKE_", b"store_resume",  # the stand-in store's switches; a store test verb
                 b"sculta_session_new", b"sculta-core")  # Sculta's engine file (cmake/Sculta.cmake): desktop builds only
bad = []


def shipped(target):
    files = [target] if target.is_file() else [p for p in target.rglob("*") if p.is_file()]
    if not files:
        bad.append(f"{target}: nothing to check")
    if target.is_file() and not target.stat().st_size:
        bad.append(f"{target}: empty")
    for f in files:
        if f.suffix == ".storekit":
            bad.append(f"{f}: the StoreKit test file is in the app")
        data = f.read_bytes()
        bad.extend(f"{f}: {word.decode()} is in a shipped build" for word in NEVER_SHIPPED if word in data)


def sources(root):
    def read(path):
        return (root / path).read_text(encoding="utf-8")

    cmake = read("CMakeLists.txt")
    if not re.search(r'option\(SCULPTFORGE_STORE_OWN "[^"]*" OFF\)', cmake):
        bad.append("CMakeLists.txt: SCULPTFORGE_STORE_OWN must be an option that is OFF")
    for wf in sorted((root / ".github/workflows").glob("*.yml")):
        if re.search(r"SF_STORE_OWN|STORE_OWN=|sfStoreOwn", wf.read_text(encoding="utf-8")):
            bad.append(f"{wf.name}: the store scripts decide what the store builds sell, no workflow")
    for script in ("ios-build.sh", "ios-install.sh", "android-build.sh"):
        if read(f"scripts/{script}").count('"${SF_STORE_OWN:-1}" = 1 ]; then own=ON; fi') != 1:
            bad.append(f"{script}: a store build has the app trial and unlock unless SF_STORE_OWN=0")
    for made, call in (("scripts/ios-build.sh", '--shipped "$app"'), (".github/workflows/android.yml", "--shipped play-libmain.so")):
        if not re.search(r"^\s*python3 -I tests/store_build/check_store_release\.py " + re.escape(call), read(made), re.M):
            bad.append(f"{made}: it must check the finished store build (check_store_release.py --shipped)")
    if not re.search(r"if\(SCULPTFORGE_EXACT_PARTS AND [^\n]*NOT IOS AND NOT ANDROID\)", read("cmake/Sculta.cmake")):
        bad.append("Sculta.cmake: its engine file must stay out of the iPad and Android builds")
    if ".storekit" in cmake:
        bad.append("CMakeLists.txt: the StoreKit test file must not be bundled")

    # The stand-in store is the last branch of StoreBilling.cpp; nothing before it, and no other file, reads its switches.
    billing = read("src/app/StoreBilling.cpp")
    marker = "#else // a desktop build with the option on"
    if marker not in billing or "SF_STORE_FAKE_" in billing.split(marker)[0]:
        bad.append("StoreBilling.cpp: SF_STORE_FAKE_* only in the desktop stand-in's branch")
    for f in sorted((root / "src").rglob("*")):
        if f.suffix in (".cpp", ".h", ".swift") and f.name not in ("StoreBilling.cpp",):
            if re.search(r'getenv\("SF_STORE_FAKE', f.read_text(encoding="utf-8", errors="replace")):
                bad.append(f"{f.name}: reads a stand-in store switch outside the stand-in")
    if "SCULPTFORGE_STORE_BILLING AND NOT ANDROID AND NOT SF_IOS" not in cmake:
        bad.append("CMakeLists.txt: SF_STORE_STANDIN must be off on Android and iOS")
    outside = re.sub(r"(?ms)^#if SF_STORE_STANDIN.*?^#(else|endif).*?$", "", read("src/app/UiTest.cpp"))
    for verb in ("store_resume", "store_clock"):
        if f'"{verb}"' in outside:
            bad.append(f"UiTest.cpp: the verb {verb} must be inside #if SF_STORE_STANDIN")

    for screen in ("src/app/PanelStoreMembership.cpp", "src/app/QuickTour.cpp"):
        if re.search(r'"[^"\n]*(US\$|\$\d|€ ?\d)[^"\n]*"', read(screen)):
            bad.append(f"{screen}: a price in a string (prices come from the store)")

    play = root / "android/app/src/play"
    java = read("android/app/src/play/java/org/sculptforge/app/PlayBilling.java")
    for call in (r"queryUnlock\(\);", r"ProductType\.INAPP\)\.build\(\),\s*\(result", r"trial = app\.getSharedPreferences"):
        for m in re.finditer(call, java):
            if "BuildConfig.STORE_OWN" not in java[max(0, m.start() - 260):m.start()]:
                bad.append(f"PlayBilling.java: {call} must be behind BuildConfig.STORE_OWN")
    gradle = read("android/app/build.gradle")
    if "if (sfPlay && sfStoreOwn && !sfMember)" not in gradle or "if (sfPlay && sfStoreOwn) main" not in gradle:
        bad.append("build.gradle: the backup manifest and rules only with sfStoreOwn")
    for name, sections in (("play_backup.xml", 1), ("play_data_extraction.xml", 2)):
        text = re.sub(r"<!--.*?-->", "", (play / "res/xml" / name).read_text(encoding="utf-8"), flags=re.S)
        included = re.findall(r"<include\s+([^>]*?)\s*/>", text)
        if included != ['domain="sharedpref" path="sf_trial.xml"'] * sections or text.count("<include") != sections:
            bad.append(f"{name}: only sf_trial.xml may be backed up, found {included}")
    manifest = (play / "AndroidManifest.xml").read_text(encoding="utf-8")
    for want in ('android:fullBackupContent="@xml/play_backup"', 'android:dataExtractionRules="@xml/play_data_extraction"',
                 'android:name="android.permission.INTERNET" tools:node="remove"'):
        if want not in manifest:
            bad.append(f"play/AndroidManifest.xml: {want} missing")
    if manifest.count("uses-permission") != 1:
        bad.append("play/AndroidManifest.xml: it may only take INTERNET away")


if len(sys.argv) == 3 and sys.argv[1] == "--shipped":
    shipped(pathlib.Path(sys.argv[2]))
elif len(sys.argv) == 2:
    sources(pathlib.Path(sys.argv[1]))
else:
    sys.exit(__doc__)
print("\n".join(bad) or "store builds: as they should be")
sys.exit(1 if bad else 0)
