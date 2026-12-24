// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SF_STORE_OWN (CMake SCULPTFORGE_STORE_OWN, default off): the app trial and the one-time unlock. Off,
// this asks for the two subscriptions only and reports what it did before.
//
// The iPad's membership through the App Store (StoreKit 2): the iOS target only (CMake SCULPTFORGE_STORE_BILLING on iOS compiles
// this one file; desktop and Android never see it). The native side (src/app/StoreBilling.cpp) calls the sf_iap_* functions
// below from the app's main loop and reads sf_iap_state(): text, "sfapple 1" then lines. It holds no policy: it reports the raw
// facts of every transaction it found (core/StoreMembership.h appleSnapshot decides who is a member, unit tested on Linux CI).
//
// Threads (cto 12-07): Transaction.updates, the purchase and the refreshes run in Swift Tasks. They never call into C++; they
// only write this file's own state under one lock, which the main loop reads by polling sf_iap_state(). Across the boundary go
// plain integers and one caller-owned byte buffer with an explicit length: no Swift String or pointer outlives a call.
//
// Trust: a transaction counts only as `verified` (StoreKit checked Apple's signature chain on the device); an unverified one is
// reported as such and the fold ignores it (fail closed). Nothing here logs a transaction id, an account or a receipt.
import Foundation
import StoreKit
import UIKit

private let monthlyID = "app.sculptforge.ipad.member.monthly"
private let yearlyID = "app.sculptforge.ipad.member.yearly"
// The one-time app unlock (a non-consumable): the app and nothing else, no membership (core/StoreMembership.h kUnlockProduct).
private let unlockID = "app_unlock"
// The app's free trial: a free non-consumable named for its length (App Review 3.1.1); its signed purchase date starts it.
private let trialID = "app_trial7"

private let lock = NSLock()
private var started = false
private var billing = "starting"
private var purchases = "unknown"
private var flow = "idle"
private var errorText = ""
private var restoreState = "" // "asking" while Restore Purchases runs, then "", "failed" or "cancelled" (the sync)
private var environmentText = ""
private var pendingPurchase = false
private var gen = 0
private var signedFloor: Int64 = 0              // the newest time the App Store itself signed (a floor for the device clock)
private var txnLines: [String] = []
private var prices: [String: String] = [:]
private var trials: [String: String] = [:]
private var products: [String: Product] = [:]
private var updatesTask: Task<Void, Never>?
private var refreshInFlight = false
// The app or its trial, just bought: its verified transaction counts from that moment, until a read lists it itself (one that
// was already running, or Transaction.currentEntitlements right after a purchase, can miss it) or it is refunded.
private var bought: [UInt64: Transaction] = [:]
// Refunded ones seen in this run: a later read that is still behind can't bring them back.
private var refunded: [UInt64: Transaction] = [:]
private var sawUnverifiedUnlock = false         // the App Store listed the app's purchase, but its signature didn't check out

private func locked<T>(_ body: () -> T) -> T {
    lock.lock()
    defer { lock.unlock() }
    return body()
}

// Short text for the paywall's small print: no control characters, never long.
private func short(_ text: String) -> String {
    let clean = text.unicodeScalars.filter { $0.value >= 0x20 && $0.value != 0x7f && $0 != "," && $0 != "=" }
    return String(String.UnicodeScalarView(clean).prefix(40))
}

private func epoch(_ date: Date?) -> Int64 {
    guard let date = date else { return 0 }
    let t = date.timeIntervalSince1970
    return t > 0 && t < 4_000_000_000 ? Int64(t) : 0
}

private func noteSigned(_ transaction: Transaction) {
    let t = epoch(transaction.signedDate)
    locked { if t > signedFloor { signedFloor = t } }
}

// "P7D" / "P1W" for a free trial of days or weeks; "" for anything else (core/StoreMembership.h trialDays).
private func isoTrial(_ period: Product.SubscriptionPeriod) -> String {
    switch period.unit {
    case .day: return "P\(period.value)D"
    case .week: return "P\(period.value)W"
    default: return ""
    }
}

private func stateName(_ state: Product.SubscriptionInfo.RenewalState) -> String {
    switch state {
    case .subscribed: return "subscribed"
    case .inGracePeriod: return "grace"
    case .inBillingRetryPeriod: return "retry"
    case .revoked: return "revoked"
    default: return "expired"
    }
}

private func txnLine(_ t: Transaction, verified: Bool, state: String, renews: Bool) -> String {
    let revoked = t.revocationDate != nil
    let own = t.ownershipType == .purchased // (a family-shared one is never ours: sharing is off)
    if t.productID == trialID { // the trial: the expiry field carries when it was first taken (the fold counts from there)
        return "txn=\(t.productID),\(verified ? 1 : 0),\(epoch(t.originalPurchaseDate)),\(revoked ? "revoked" : "owned"),0,0,\(own ? 1 : 0)"
    }
    if t.productID == unlockID { // the unlock never expires: "owned" until a refund says "revoked"
        return "txn=\(t.productID),\(verified ? 1 : 0),0,\(revoked ? "revoked" : "owned"),0,0,\(own ? 1 : 0)"
    }
    return "txn=\(t.productID),\(verified ? 1 : 0),\(epoch(t.expirationDate)),\(revoked ? "revoked" : state),\(renews ? 1 : 0),\(t.isUpgraded ? 1 : 0),\(own ? 1 : 0)"
}

private func isApp(_ productID: String) -> Bool { return productID == unlockID || productID == trialID }

// The testers' facts line (CMake SCULPTFORGE_STORE_FACTS, off in every build we ship): what the App Store answered, in numbers.
#if SF_STORE_FACTS
private var lastFlow = "none"                   // the last purchase window's outcome, and why it failed
private var factsText = ""

// An error's kind for the testers' facts line: a case name or a domain and number, never its message (it may name an account).
private func kind(_ error: Error) -> String {
    if let e = error as? VerificationResult<Transaction>.VerificationError {
        switch e {
        case .revokedCertificate: return "revokedCertificate"
        case .invalidCertificateChain: return "invalidCertificateChain"
        case .invalidDeviceVerification: return "invalidDeviceVerification"
        case .invalidEncoding: return "invalidEncoding"
        case .invalidSignature: return "invalidSignature"
        case .missingRequiredProperties: return "missingRequiredProperties"
        @unknown default: return "unknown"
        }
    }
    let e = error as NSError
    return short("\(e.domain) \(e.code)")
}

private func noteFlow(_ text: String, _ error: Error? = nil) {
    let line = text + (error.map { " " + kind($0) } ?? "")
    locked { lastFlow = line }
}
#else
private func noteFlow(_ text: String, _ error: Error? = nil) {}
#endif

// Every transaction of the app's own two products that the App Store lists, from each place it lists them.
private struct AppFound {
    var verified: [UInt64: Transaction] = [:]   // by id; a refunded copy wins over one read before the refund
    var unverifiedUnlock = false
#if SF_STORE_FACTS
    var counts: [String: [Int]] = [:]           // "app_unlock now": verified, unverified, revoked, not bought by this account
    var why = ""                                // why the last unverified one was refused
    var sandbox = false                         // a test purchase by its own word: it only turns this line on
#endif

    mutating func add(_ result: VerificationResult<Transaction>, _ place: String) {
        let t = result.unsafePayloadValue
        guard isApp(t.productID) else { return }
        switch result {
        case .verified:
            noteSigned(t)
            if verified[t.id]?.revocationDate == nil { verified[t.id] = t }
        case .unverified: // (never counts; it is only said)
            if t.productID == unlockID { unverifiedUnlock = true }
        }
#if SF_STORE_FACTS
        count(result, place)
#endif
    }

#if SF_STORE_FACTS
    private mutating func count(_ result: VerificationResult<Transaction>, _ place: String) {
        let t = result.unsafePayloadValue
        if t.environment == .sandbox || t.environment == .xcode { sandbox = true }
        var n = counts["\(t.productID) \(place)"] ?? [0, 0, 0, 0]
        if case .unverified(_, let error) = result {
            n[1] += 1
            why = kind(error)
        } else {
            n[t.revocationDate != nil ? 2 : 0] += 1
            if t.ownershipType != .purchased { n[3] += 1 }
        }
        counts["\(t.productID) \(place)"] = n
    }

    func text() -> String {
        var s = ""
        for id in [unlockID, trialID] {
            s += "; \(id)"
            for place in ["now", "latest", "all"] {
                let n = counts["\(id) \(place)"] ?? [0, 0, 0, 0]
                s += " \(place) \(n[0])/\(n[1])/\(n[2])" + (n[3] > 0 ? " shared \(n[3])" : "")
            }
        }
        return s + (why.isEmpty ? "" : "; refused \(why)")
    }
#endif
}

// The app's own lines: the purchase that counts if there is one, and the trial's first start. A refund counts for every copy of its
// purchase (a restored one has another id, the same originalID); only a purchase made after the refund counts again.
private func appLines(_ all: [Transaction]) -> [String] {
    var lines: [String] = []
    let unlocks = all.filter { $0.productID == unlockID }
    let refunds = unlocks.filter { $0.revocationDate != nil }
    let owned = unlocks.first { t in
        t.revocationDate == nil && t.ownershipType == .purchased &&
            !refunds.contains { $0.originalID == t.originalID && ($0.revocationDate ?? .distantFuture) >= t.purchaseDate }
    }
    if let t = owned ?? refunds.first ?? unlocks.first(where: { $0.ownershipType != .purchased }) {
        lines.append(txnLine(t, verified: true, state: "owned", renews: false))
    }
    let trials = all.filter { $0.productID == trialID && $0.ownershipType == .purchased }
    if let t = trials.min(by: { $0.originalPurchaseDate < $1.originalPurchaseDate }) {
        lines.append(txnLine(t, verified: true, state: "owned", renews: false))
    }
    return lines
}

// A verified transaction the App Store handed over (a purchase, or Transaction.updates).
private func noteTransaction(_ t: Transaction) {
    noteSigned(t)
    guard isApp(t.productID) else { return } // (a plan can be renewed or replaced: only a read says)
    locked {
        if t.revocationDate != nil {
            bought[t.id] = nil
            refunded[t.id] = t
        }
        if refunded[t.id] != nil { return } // (the read that follows says so)
        bought[t.id] = t
        pendingPurchase = false
        let line = txnLine(t, verified: true, state: "owned", renews: false)
        if !txnLines.contains(line) { txnLines.insert(line, at: 0) }
        gen += 1
    }
}

private func loadProducts() async {
    do {
#if SF_STORE_OWN
        let ids = [monthlyID, yearlyID, unlockID, trialID]
#else
        let ids = [monthlyID, yearlyID]
#endif
        let found = try await Product.products(for: ids)
        var newPrices: [String: String] = [:]
        var newTrials: [String: String] = [:]
        var byID: [String: Product] = [:]
        for p in found {
            byID[p.id] = p
            newPrices[p.id] = short(p.displayPrice)
            if let sub = p.subscription, let offer = sub.introductoryOffer, offer.paymentMode == .freeTrial,
               await sub.isEligibleForIntroOffer {
                let iso = isoTrial(offer.period)
                if !iso.isEmpty { newTrials[p.id] = iso }
            }
        }
        locked {
            products = byID
            prices = newPrices
            trials = newTrials
            if byID.isEmpty {
                billing = "unavailable" // (the plans aren't set up in the store yet, or can't be reached: the screen says so)
            } else {
                billing = "ready"
                errorText = ""
            }
        }
    } catch {
        locked {
            billing = "unavailable"
        }
    }
}

// Reads every transaction and subscription state: the answer the gate decides from. One at a time: false when another
// run was already at it.
@discardableResult
private func queryEntitlements() async -> Bool {
    let proceed: Bool = locked {
        if refreshInFlight { return false }
        refreshInFlight = true
        return true
    }
    if !proceed { return false }
    var lines: [String] = []
    var seen = Set<UInt64>()
    var sawUnverified = false
    var failed = false
    // The subscription states (grace, billing retry, will it renew), when the plans are known.
    let known: [Product] = locked { Array(products.values) }
    if known.isEmpty { failed = true } // (no plans loaded: an empty answer is "can't tell", not "not a member")
    if let any = known.first(where: { $0.subscription != nil }), let sub = any.subscription {
        do {
            for status in try await sub.status {
                guard case .verified(let t) = status.transaction else { sawUnverified = true; continue }
                noteSigned(t)
                var renews = true
                if case .verified(let info) = status.renewalInfo { renews = info.willAutoRenew }
                if seen.insert(t.id).inserted {
                    lines.append(txnLine(t, verified: true, state: stateName(status.state), renews: renews))
                }
            }
        } catch {
            failed = true
        }
    }
    // What the device holds locally (works offline); it also covers a status query that failed.
#if SF_STORE_OWN
    var app = AppFound()
#endif
    for await result in Transaction.currentEntitlements {
#if SF_STORE_OWN
        if isApp(result.unsafePayloadValue.productID) { app.add(result, "now"); continue }
#endif
        switch result {
        case .verified(let t):
            noteSigned(t)
            if seen.insert(t.id).inserted {
                let live = t.revocationDate == nil && (t.expirationDate ?? .distantFuture) > Date()
                lines.append(txnLine(t, verified: true, state: live ? "subscribed" : "expired", renews: true)) // (the unlock's line ignores `state`)
            }
        case .unverified:
            sawUnverified = true
        }
    }
#if SF_STORE_OWN
    // The latest transaction and the history too: a trial once taken stays taken, and an owned app counts wherever it is listed.
    for id in [unlockID, trialID] {
        if let result = await Transaction.latest(for: id) { app.add(result, "latest") }
    }
    for await result in Transaction.all { app.add(result, "all") }
    if app.unverifiedUnlock { sawUnverified = true }
#endif
    locked {
#if SF_STORE_OWN
        for (id, t) in app.verified where t.revocationDate != nil { refunded[id] = t }
        bought = bought.filter { app.verified[$0.key] == nil && refunded[$0.key] == nil } // (listed now: from here on the App Store's own answer counts)
        lines = appLines(Array(app.verified.values) + Array(bought.values) + Array(refunded.values)) + lines
        sawUnverifiedUnlock = app.unverifiedUnlock
#if SF_STORE_FACTS
        factsText = app.text() + (bought.isEmpty ? "" : "; bought, not listed \(bought.count)")
        if environmentText.isEmpty && app.sandbox { environmentText = "Sandbox" }
#endif
#endif
        txnLines = lines
        purchases = "ok"
        if failed && lines.isEmpty { purchases = "error"; errorText = "can't reach the App Store" }
        else if sawUnverified && lines.isEmpty { errorText = "couldn't verify a purchase" }
        gen += 1
        refreshInFlight = false
    }
    return true
}

// A read of our own, begun after what just happened: not one that was already running.
private func queryAgain() async {
    while !(await queryEntitlements()) { try? await Task.sleep(nanoseconds: 100_000_000) }
}

private func refreshAll() async {
    let needProducts: Bool = locked { products.isEmpty }
    if needProducts { await loadProducts() }
    await queryEntitlements()
}

private func listenForUpdates() {
    updatesTask = Task.detached {
        for await result in Transaction.updates {
            switch result {
            case .verified(let t):
                noteTransaction(t)
                await t.finish()
                locked { pendingPurchase = false }
                await queryAgain()
            case .unverified:
                locked { errorText = "couldn't verify a purchase" } // (never counts)
            }
        }
    }
}

@_cdecl("sf_iap_start")
public func sf_iap_start() {
    let first: Bool = locked {
        if started { return false }
        started = true
        return true
    }
    if !first { return }
    listenForUpdates()
    // The environment testers see: TestFlight and the sandbox hold a "sandboxReceipt" (read locally: AppTransaction.shared can
    // open an Apple Account sign-in sheet at launch, which a gate that starts with the app must never do).
    let receipt = Bundle.main.appStoreReceiptURL?.lastPathComponent
    locked { environmentText = receipt == "sandboxReceipt" ? "Sandbox" : "" }
    Task { await refreshAll() }
}

@_cdecl("sf_iap_refresh")
public func sf_iap_refresh() {
    Task { await refreshAll() }
}

// Restore Purchases: asks the App Store to sync (it may ask for the Apple ID's password), then reads everything again.
@_cdecl("sf_iap_restore")
public func sf_iap_restore() {
    // Said before the Task: the app also asks for a plain refresh right away, whose answer is not the restore's.
    let running: Bool = locked {
        if restoreState == "asking" { return true } // (a second tap: the first one is still at it)
        restoreState = "asking"
        return false
    }
    if running { return }
    Task {
        var outcome = ""
        do {
            try await AppStore.sync()
        } catch StoreKitError.userCancelled {
            outcome = "cancelled" // (they closed the password window: nothing to report)
        } catch {
            outcome = "failed"
            locked { errorText = "couldn't restore" }
        }
        if locked({ products.isEmpty }) { await loadProducts() }
        await queryAgain()
        locked { restoreState = outcome }
    }
}

@_cdecl("sf_iap_buy")
public func sf_iap_buy(_ yearly: Int32) -> Int32 {
    return startPurchase(yearly != 0 ? yearlyID : monthlyID)
}

private func startPurchase(_ id: String) -> Int32 {
    guard let product = locked({ products[id] }) else { return 0 }
    locked { flow = "open"; errorText = "" }
    noteFlow(id)
    Task {
        do {
            switch try await product.purchase() {
            case .success(let result):
                if case .verified(let t) = result {
                    noteTransaction(t)
                    await t.finish()
                    await queryAgain()
                    locked { flow = "done" }
                    noteFlow("\(id) \(t.revocationDate == nil ? "verified" : "revoked")")
                } else {
                    if case .unverified(_, let error) = result { noteFlow("\(id) unverified", error) }
                    await queryAgain()
                    locked { flow = "error"; errorText = "couldn't verify the purchase" }
                }
            case .pending:
                locked { flow = "idle"; pendingPurchase = true } // (Ask to Buy / payment waiting)
                noteFlow("\(id) pending")
            case .userCancelled:
                locked { flow = "cancelled" }
            @unknown default:
                locked { flow = "error" }
            }
        } catch {
            noteFlow(id, error)
            locked { flow = "error"; errorText = "the purchase didn't go through" }
        }
    }
    return 1
}

// Starts the app trial: the App Store's own window for the free "7-day Trial".
@_cdecl("sf_iap_buy_trial")
public func sf_iap_buy_trial() -> Int32 {
    return startPurchase(trialID)
}

// The one-time unlock's purchase window (the same flow states as a plan's).
@_cdecl("sf_iap_buy_unlock")
public func sf_iap_buy_unlock() -> Int32 {
    return startPurchase(unlockID)
}

@_cdecl("sf_iap_manage")
public func sf_iap_manage() {
    Task { @MainActor in
        let scene = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first
        if let scene = scene { try? await AppStore.showManageSubscriptions(in: scene) }
    }
}

// Copies the state text into the caller's buffer (UTF-8, NUL-terminated); returns its length, or -1 when it doesn't fit.
@_cdecl("sf_iap_state")
public func sf_iap_state(_ buffer: UnsafeMutablePointer<CChar>?, _ capacity: Int) -> Int {
    guard let buffer = buffer, capacity > 1 else { return -1 }
    let text: String = locked {
        var s = "sfapple 1\nbilling=\(billing)\npurchases=\(purchases)\ngen=\(gen)\nflow=\(flow)\n"
        if pendingPurchase { s += "pending=1\n" }
        if !restoreState.isEmpty { s += "restore=\(restoreState)\n" }
        if !errorText.isEmpty { s += "error=\(errorText)\n" }
        if !environmentText.isEmpty { s += "env=\(short(environmentText))\n" }
        if signedFloor > 0 { s += "signed=\(signedFloor)\n" }
        if let p = prices[monthlyID] { s += "price.monthly=\(p)\n" }
        if let p = prices[yearlyID] { s += "price.yearly=\(p)\n" }
        if let p = prices[unlockID] { s += "price.unlock=\(p)\n" }
        if products[trialID] != nil { s += "trial.app=1\n" }
        if let t = trials[monthlyID] { s += "trial.monthly=\(t)\n" }
        if let t = trials[yearlyID] { s += "trial.yearly=\(t)\n" }
#if SF_STORE_OWN
        if sawUnverifiedUnlock { s += "unverified=1\n" }
#endif
#if SF_STORE_FACTS
        if !environmentText.isEmpty { // (the sandbox only, never an App Store install; App Review runs in the sandbox and would see it)
            let build = Bundle.main.infoDictionary?["CFBundleVersion"] as? String ?? "?"
            s += "facts=build \(short(build)); window \(flow) \(lastFlow); products \(products.count)\(factsText)\n"
        }
#endif
        for line in txnLines.prefix(16) { s += line + "\n" }
        return s
    }
    let bytes = Array(text.utf8)
    if bytes.count + 1 > capacity { return -1 }
    for (i, b) in bytes.enumerated() { buffer[i] = CChar(bitPattern: b) }
    buffer[bytes.count] = 0
    return bytes.count
}
