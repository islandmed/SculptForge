// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Member sign-in, the iPad side (docs/design/member-signin.md; the native side is src/app/MemberSignin.cpp, which calls the
// sf_signin_* functions below and reads sf_signin_state()). The same protocol as android/.../MemberSignin.java, which services/
// member-worker serves; iOS target only (CMake SCULPTFORGE_MEMBER_SIGNIN), no other build has a line of it.
//
// - The member code, a random install id and the device key live in the Keychain (kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly:
//   never in a backup, never synced, never on another device).
// - The device key is EC P-256, signing only: in the Secure Enclave when the device has one (every iPad that runs iPadOS 16), else a
//   software key in the Keychain (the simulator). Each request is signed with it (proof of possession); its public half goes along.
// - Requests: POST https://<host>/v1/token {code, install_hash, app_version, device_key, device_name, ts, sig}, and
//   /v1/devices/remove (the same + remove) when the membership has its devices (2) and the member signs one out. One fixed host, https
//   only (App Transport Security, nothing is excepted), no redirect is ever followed (the code could travel with it), no cookies,
//   no cache, 10 s timeouts, at most 4 KB read back. The install id itself never leaves the device, only its hash.
// - This file never decides who is a member: it hands the answer's body to the app, which checks the signature (core/MemberToken.h).
// - Threads: everything runs on one serial queue and writes this file's own state under one lock; the app polls
//   sf_signin_state(). Nothing calls into C++. Across the boundary go plain integers, NUL-terminated input text copied at once, and a
//   caller-owned output buffer with an explicit length.
// - Nothing here logs: no code, install id, key or token can reach the system log.
import CryptoKit
import Foundation
import Security

private let host = "member.sculptforge.app"
private let timeout: TimeInterval = 10
private let maxBody = 4096
private let minGap: TimeInterval = 60 // the service allows one request per install a minute
private let service = "app.sculptforge.member"
private let deviceDomain = "sculptforge-member-device-v1\0"

private let lock = NSLock()
private let io = DispatchQueue(label: "sf-member")
private var started = false
// Guarded by lock (read by sf_signin_state on the app's thread):
private var installId = ""
private var hasCode = false
private var queued = 0
private var gen = 0
private var net = "none"
private var body = ""
private var devices = ""
private var removing = false
// The io queue's own:
private var pendingCode: String?
private var lastRequest: TimeInterval = -minGap   // (systemUptime: a clock set back doesn't block requests)
private var clockOffset: Int64 = 0                  // the service's time minus ours, from its Date header

private func locked<T>(_ work: () -> T) -> T {
    lock.lock()
    defer { lock.unlock() }
    return work()
}

private func isCode(_ text: String) -> Bool {
    text.utf8.count == 26 && text.utf8.allSatisfy { ($0 >= 48 && $0 <= 57) || ($0 >= 65 && $0 <= 90 && $0 != 73 && $0 != 76 && $0 != 79 && $0 != 85) }
}

private func isHex(_ text: String, _ count: Int) -> Bool {
    text.utf8.count == count && text.utf8.allSatisfy { ($0 >= 48 && $0 <= 57) || ($0 >= 97 && $0 <= 102) }
}

// --- Keychain ---

private func query(_ name: String) -> [String: Any] {
    [kSecClass as String: kSecClassGenericPassword, kSecAttrService as String: service, kSecAttrAccount as String: name]
}

private func keychainRead(_ name: String) -> Data? {
    var q = query(name)
    q[kSecReturnData as String] = true
    q[kSecMatchLimit as String] = kSecMatchLimitOne
    var out: CFTypeRef?
    return SecItemCopyMatching(q as CFDictionary, &out) == errSecSuccess ? out as? Data : nil
}

private func keychainExists(_ name: String) -> Bool {
    SecItemCopyMatching(query(name) as CFDictionary, nil) != errSecItemNotFound
}

@discardableResult
private func keychainWrite(_ name: String, _ data: Data) -> Bool {
    SecItemDelete(query(name) as CFDictionary)
    var q = query(name)
    q[kSecValueData as String] = data
    q[kSecAttrAccessible as String] = kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly
    q[kSecAttrSynchronizable as String] = false
    return SecItemAdd(q as CFDictionary, nil) == errSecSuccess
}

private func keychainRemove(_ name: String) {
    SecItemDelete(query(name) as CFDictionary)
}

private func readText(_ name: String) -> String? {
    keychainRead(name).flatMap { String(data: $0, encoding: .utf8) }
}

// --- ids and keys ---

private func hex(_ bytes: [UInt8]) -> String { bytes.map { String(format: "%02x", $0) }.joined() }

private func loadInstallId() -> String {
    if let id = readText("install"), isHex(id, 32) { return id }
    var random = [UInt8](repeating: 0, count: 16)
    guard SecRandomCopyBytes(kSecRandomDefault, random.count, &random) == errSecSuccess else { return "" }
    let id = hex(random)
    // (there but unreadable now: keep it, this id lives for this run only)
    if !keychainExists("install") { keychainWrite("install", Data(id.utf8)) }
    return id
}

private func installHash(_ id: String) -> String {
    var h = SHA256()
    h.update(data: Data("sf-install-v1\0".utf8))
    h.update(data: Data(id.utf8))
    return hex(Array(h.finalize()))
}

// A signing key and its public half (X.509 SubjectPublicKeyInfo, like Java's getEncoded()).
private struct DeviceKey {
    let sign: (Data) throws -> Data  // the signature as DER
    let publicKey: Data
}

private func deviceKey() -> DeviceKey? {
    if let stored = keychainRead("device_key"), stored.count > 1 {
        let blob = stored.dropFirst()
        if stored.first == 1, let key = try? SecureEnclave.P256.Signing.PrivateKey(dataRepresentation: blob) {
            return DeviceKey(sign: { try key.signature(for: $0).derRepresentation }, publicKey: key.publicKey.derRepresentation)
        }
        if stored.first == 2, let key = try? P256.Signing.PrivateKey(rawRepresentation: blob) {
            return DeviceKey(sign: { try key.signature(for: $0).derRepresentation }, publicKey: key.publicKey.derRepresentation)
        }
        return nil // (there but unreadable: never replace a key the service may know)
    }
    if SecureEnclave.isAvailable, let key = try? SecureEnclave.P256.Signing.PrivateKey() {
        var blob = Data([1])
        blob.append(key.dataRepresentation)
        if keychainWrite("device_key", blob) {
            return DeviceKey(sign: { try key.signature(for: $0).derRepresentation }, publicKey: key.publicKey.derRepresentation)
        }
    }
    let key = P256.Signing.PrivateKey()
    var blob = Data([2])
    blob.append(key.rawRepresentation)
    guard keychainWrite("device_key", blob) else { return nil }
    return DeviceKey(sign: { try key.signature(for: $0).derRepresentation }, publicKey: key.publicKey.derRepresentation)
}

// --- the one request ---

private final class NoRedirect: NSObject, URLSessionTaskDelegate {
    func urlSession(_ session: URLSession, task: URLSessionTask, willPerformHTTPRedirection response: HTTPURLResponse,
                    newRequest request: URLRequest, completionHandler: @escaping (URLRequest?) -> Void) {
        completionHandler(nil) // (never follow: the answer is the redirect itself, and counts as no answer)
    }
}

private let session: URLSession = {
    let config = URLSessionConfiguration.ephemeral
    config.timeoutIntervalForRequest = timeout
    config.timeoutIntervalForResource = timeout
    config.httpCookieAcceptPolicy = .never
    config.httpShouldSetCookies = false
    config.urlCache = nil
    config.requestCachePolicy = .reloadIgnoringLocalAndRemoteCacheData
    config.tlsMinimumSupportedProtocolVersion = .TLSv12
    return URLSession(configuration: config, delegate: NoRedirect(), delegateQueue: nil)
}()

// What one request got back, written by URLSession's queue and read once by the io queue.
private final class Answer {
    private let guardLock = NSLock()
    private var data: Data?
    private var response: HTTPURLResponse?
    func set(_ d: Data?, _ r: HTTPURLResponse?) {
        guardLock.lock()
        data = d
        response = r
        guardLock.unlock()
    }
    func get() -> (Data?, HTTPURLResponse?) {
        guardLock.lock()
        defer { guardLock.unlock() }
        return (data, response)
    }
}

private func finish(_ how: String, _ answer: String) {
    locked {
        net = how
        body = answer
        gen += 1
        if queued > 0 { queued -= 1 }
    }
}

private func appVersion() -> String {
    let v = (Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String) ?? ""
    return String(v.unicodeScalars.filter { s in
        (s.value >= 48 && s.value <= 57) || (s.value >= 65 && s.value <= 90) || (s.value >= 97 && s.value <= 122) || s == "." || s == "+" || s == "-"
    }.prefix(32).map(Character.init))
}

private func readDate(_ response: HTTPURLResponse) -> Int64? {
    guard let text = response.value(forHTTPHeaderField: "Date") else { return nil }
    let f = DateFormatter()
    f.locale = Locale(identifier: "en_US_POSIX")
    f.timeZone = TimeZone(identifier: "GMT")
    f.dateFormat = "EEE, dd MMM yyyy HH:mm:ss zzz"
    return f.date(from: text).map { Int64($0.timeIntervalSince1970) }
}

// {"devices":[{id,name,last_seen}]} as id,lastSeen,base64url(name);... (the app checks every field again).
private func deviceList(_ data: Data) -> String? {
    guard let root = try? JSONSerialization.jsonObject(with: data) as? [String: Any], let list = root["devices"] as? [[String: Any]] else { return nil }
    var out: [String] = []
    for d in list.prefix(8) {
        guard let id = d["id"] as? String, isHex(id, 12), let seen = (d["last_seen"] as? NSNumber)?.int64Value else { return nil }
        let name = String(((d["name"] as? String) ?? "").unicodeScalars.filter { $0.value >= 0x20 && $0.value <= 0x7e }.prefix(40).map(Character.init))
        let b64 = Data(name.utf8).base64EncodedString().replacingOccurrences(of: "+", with: "-").replacingOccurrences(of: "/", with: "_")
            .replacingOccurrences(of: "=", with: "")
        out.append("\(id),\(max(0, seen)),\(b64)")
    }
    return out.joined(separator: ";")
}

// One signed request. /v1/token finishes itself on 200 (the body) and 409 (the device list); every other case is left to the
// caller. Returns the HTTP status, or -1 when nothing usable came back.
private func post(_ path: String, _ code: String, _ route: String, _ remove: String?) -> Int {
    let id = locked { installId }
    guard !id.isEmpty, let key = deviceKey() else { return -1 }
    let install = installHash(id)
    let ts = Int64(Date().timeIntervalSince1970) + clockOffset
    guard let signature = try? key.sign(Data("\(deviceDomain)\(route)\n\(install)\n\(ts)".utf8)) else { return -1 }
    var json: [String: Any] = [
        "code": code, "install_hash": install, "app_version": appVersion(), "device_key": key.publicKey.base64EncodedString(),
        "device_name": "iPad", "ts": ts, "sig": signature.base64EncodedString(),
    ]
    if let remove = remove { json["remove"] = remove }
    guard let payload = try? JSONSerialization.data(withJSONObject: json), let url = URL(string: "https://\(host)\(path)") else { return -1 }
    var request = URLRequest(url: url)
    request.httpMethod = "POST"
    request.httpBody = payload
    request.setValue("application/json", forHTTPHeaderField: "Content-Type")
    let box = Answer() // (a fresh one per request: a late callback of a cancelled request lands in its own, never in the next one's)
    let done = DispatchSemaphore(value: 0)
    let task = session.dataTask(with: request) { data, response, _ in
        box.set(data, response as? HTTPURLResponse)
        done.signal()
    }
    task.resume()
    if done.wait(timeout: .now() + timeout + 5) == .timedOut { task.cancel() }
    let result = box.get()
    guard let response = result.1 else { return -1 }
    let status = response.statusCode
    if let date = readDate(response) { clockOffset = date - Int64(Date().timeIntervalSince1970) }
    if path != "/v1/token" || (status != 200 && status != 409) { return status }
    guard let data = result.0, data.count <= maxBody else { return -1 } // (too long: not ours)
    if status == 200 {
        guard let text = String(data: data, encoding: .utf8)?.trimmingCharacters(in: .whitespacesAndNewlines), !text.isEmpty,
              text.utf8.allSatisfy({ ($0 >= 48 && $0 <= 57) || ($0 >= 65 && $0 <= 90) || ($0 >= 97 && $0 <= 122) || $0 == 45 || $0 == 95 })
        else { return -1 } // (not an answer of ours: a portal page...)
        finish("ok", text)
        return 200
    }
    guard let list = deviceList(data) else { return -1 }
    locked { devices = list }
    finish("devices", "")
    return 409
}

private func request(_ given: String?) {
    guard let code = given ?? readText("code") else {
        finish("none", "")
        return
    }
    lastRequest = ProcessInfo.processInfo.systemUptime
    let before = clockOffset
    var status = post("/v1/token", code, "token", nil)
    if status == 400 && abs(clockOffset - before) > 300 { status = post("/v1/token", code, "token", nil) } // (clock learnt: once more)
    // (423: this member's code was used on too many new devices lately; 403: this device's key no longer matches; -1: nothing
    // came back, or not ours: "offline"; any other status: "failed")
    if status != 200 && status != 409 { finish(status == 429 ? "limited" : status == 423 ? "newdevices" : status == 403 ? "refused" : status < 0 ? "offline" : "failed", "") }
}

// --- the C interface ---

@_cdecl("sf_signin_start")
public func sf_signin_start() {
    let first: Bool = locked {
        if started { return false }
        started = true
        queued += 1
        return true
    }
    if !first { return }
    io.async {
        let id = loadInstallId()
        let code = readText("code") != nil
        locked {
            installId = id
            hasCode = code
        }
        if code { request(nil) } else { finish("none", "") }
    }
}

@_cdecl("sf_signin_submit")
public func sf_signin_submit(_ text: UnsafePointer<CChar>?) -> Int32 {
    guard let text = text, let code = Optional(String(cString: text)), isCode(code) else { return 0 }
    let ok: Bool = locked {
        if !started { return false }
        queued += 1
        return true
    }
    if !ok { return 0 }
    io.async {
        pendingCode = code
        lastRequest = -minGap // (a typed code is always asked at once)
        request(code)
    }
    return 1
}

@_cdecl("sf_signin_commit")
public func sf_signin_commit(_ keep: Int32) {
    io.async {
        let code = pendingCode
        pendingCode = nil
        guard keep != 0, let code = code else { return }
        let stored = keychainWrite("code", Data(code.utf8))
        locked { hasCode = hasCode || stored }
    }
}

@_cdecl("sf_signin_check")
public func sf_signin_check() {
    let go: Bool = locked {
        if !started || !hasCode { return false }
        queued += 1
        return true
    }
    if !go { return }
    io.async {
        if ProcessInfo.processInfo.systemUptime - lastRequest < minGap { finish("soon", "") } // (too soon: decide from memory)
        else { request(nil) }
    }
}

@_cdecl("sf_signin_forget")
public func sf_signin_forget() {
    if !locked({ started }) { return }
    io.async {
        pendingCode = nil
        keychainRemove("code")
        locked { hasCode = false }
    }
}

// The membership has all its devices: sign out the one with this id, then ask again with the pending code.
@_cdecl("sf_signin_remove_device")
public func sf_signin_remove_device(_ text: UnsafePointer<CChar>?) {
    guard let text = text, let id = Optional(String(cString: text)), isHex(id, 12) else { return }
    let ok: Bool = locked {
        if !started { return false }
        queued += 1
        removing = true
        return true
    }
    if !ok { return }
    io.async {
        let code = pendingCode ?? readText("code")
        let status = code == nil ? -1 : post("/v1/devices/remove", code!, "remove:\(id)", id)
        locked { removing = false }
        if status == 200 { request(code) } else { finish(status == 429 ? "limited" : "offline", "") }
    }
}

// Copies the report text into the caller's buffer (UTF-8, NUL-terminated); returns its length, or -1 when it doesn't fit.
@_cdecl("sf_signin_state")
public func sf_signin_state(_ buffer: UnsafeMutablePointer<CChar>?, _ capacity: Int) -> Int {
    guard let buffer = buffer, capacity > 1 else { return -1 }
    let text: String = locked {
        var s = "sfsignin 1\ninstall=\(installId)\ncode=\(hasCode ? 1 : 0)\nbusy=\(queued > 0 ? 1 : 0)\ngen=\(gen)\nnet=\(net)\nbody=\(body)\nremoving=\(removing ? 1 : 0)\n"
        if net == "devices" { s += "devices=\(devices)\n" }
        return s
    }
    let bytes = Array(text.utf8)
    if bytes.count + 1 > capacity { return -1 }
    for (i, b) in bytes.enumerated() { buffer[i] = CChar(bitPattern: b) }
    buffer[bytes.count] = 0
    return bytes.count
}
