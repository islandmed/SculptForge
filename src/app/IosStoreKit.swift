// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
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
    return "txn=\(t.productID),\(verified ? 1 : 0),\(epoch(t.expirationDate)),\(revoked ? "revoked" : state),\(renews ? 1 : 0),\(t.isUpgraded ? 1 : 0),\(own ? 1 : 0)"
}

private func loadProducts() async {
    do {
        let found = try await Product.products(for: [monthlyID, yearlyID])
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
    for await result in Transaction.currentEntitlements {
        switch result {
        case .verified(let t):
            noteSigned(t)
            if seen.insert(t.id).inserted {
                let live = t.revocationDate == nil && (t.expirationDate ?? .distantFuture) > Date()
                lines.append(txnLine(t, verified: true, state: live ? "subscribed" : "expired", renews: true))
            }
        case .unverified:
            sawUnverified = true
        }
    }
    locked {
        txnLines = lines
        purchases = "ok"
        if failed && lines.isEmpty { purchases = "error"; errorText = "can't reach the App Store" }
        else if sawUnverified && lines.isEmpty { errorText = "couldn't verify a purchase" }
        gen += 1
        refreshInFlight = false
    }
    return true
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
                noteSigned(t)
                await t.finish()
                locked { pendingPurchase = false }
                await queryEntitlements()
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
        // Our own read, after the sync: not one that was already running.
        while !(await queryEntitlements()) { try? await Task.sleep(nanoseconds: 100_000_000) }
        locked { restoreState = outcome }
    }
}

@_cdecl("sf_iap_buy")
public func sf_iap_buy(_ yearly: Int32) -> Int32 {
    let id = yearly != 0 ? yearlyID : monthlyID
    guard let product = locked({ products[id] }) else { return 0 }
    locked { flow = "open"; errorText = "" }
    Task {
        do {
            switch try await product.purchase() {
            case .success(let result):
                if case .verified(let t) = result {
                    noteSigned(t)
                    await t.finish()
                    await queryEntitlements()
                    locked { flow = "done" }
                } else {
                    locked { flow = "error"; errorText = "couldn't verify the purchase" }
                }
            case .pending:
                locked { flow = "idle"; pendingPurchase = true } // (Ask to Buy / payment waiting)
            case .userCancelled:
                locked { flow = "cancelled" }
            @unknown default:
                locked { flow = "error" }
            }
        } catch {
            locked { flow = "error"; errorText = "the purchase didn't go through" }
        }
    }
    return 1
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
        if let t = trials[monthlyID] { s += "trial.monthly=\(t)\n" }
        if let t = trials[yearlyID] { s += "trial.yearly=\(t)\n" }
        for line in txnLines.prefix(16) { s += line + "\n" }
        return s
    }
    let bytes = Array(text.utf8)
    if bytes.count + 1 > capacity { return -1 }
    for (i, b) in bytes.enumerated() { buffer[i] = CChar(bitPattern: b) }
    buffer[bytes.count] = 0
    return bytes.count
}
