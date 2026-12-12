// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The simulator layer of the flow suite (tools/flows/README.md): REAL taps, a real on-screen keyboard and a real rotation in the iPad
// simulator, against the real iOS app. The app is an ImGui view with no accessibility tree, so it tells the test its own state: each
// flow launches it with a script (scripts/*.sfui, the same runner as the Linux flows) that ends in `state_log FILE ...`; the app
// keeps FILE up to date ("NAME=value", "@Label=x,y,visible" as a fraction of the window), and the test taps where the app says an
// item is and asserts what the app says afterwards. No model, no screenshots compared.
import XCTest

final class FlowUITests: XCTestCase {
    let bundleId = "app.sculptforge.ipad"
    var stateFile = ""
    var app: XCUIApplication!
    var frameNote = ""

    override func setUp() {
        continueAfterFailure = false
        stateFile = (ProcessInfo.processInfo.environment["SF_FLOW_STATE_DIR"] ?? NSTemporaryDirectory()) + "/state-\(name.filter { $0.isLetter }).txt"
        try? FileManager.default.removeItem(atPath: stateFile)
        XCUIDevice.shared.orientation = .landscapeLeft // (the size every launch asks for is the landscape one)
        Thread.sleep(forTimeInterval: 1.0)
    }

    override func tearDown() {
        app?.terminate()
    }

    // MARK: harness

    /// Launches SculptForge on `script`; `{STATE}` in the script is replaced by this test's state file.
    func launch(_ script: String) {
        let dir = ProcessInfo.processInfo.environment["SF_FLOW_SCRIPTS"] ?? "/tmp"
        let text = (try? String(contentsOfFile: "\(dir)/\(script)", encoding: .utf8)) ?? ""
        XCTAssertFalse(text.isEmpty, "script \(script) not found in \(dir)")
        let resolved = "\(NSTemporaryDirectory())/\(name.filter { $0.isLetter }).sfui"
        try? text.replacingOccurrences(of: "{STATE}", with: stateFile).write(toFile: resolved, atomically: true, encoding: .utf8)
        app = XCUIApplication(bundleIdentifier: bundleId)
        app.launchArguments = ["--ui-test", resolved, "--ui-out", NSTemporaryDirectory() + "/ui-out-\(name.filter { $0.isLetter })"]
        app.launch()
        XCTAssertTrue(app.wait(for: .runningForeground, timeout: 60))
    }

    /// The app's last state file as a dictionary ("window" and "@x" keys hold comma lists).
    func state() -> [String: String] {
        guard let text = try? String(contentsOfFile: stateFile, encoding: .utf8) else { return [:] }
        var out: [String: String] = [:]
        for line in text.split(separator: "\n") {
            guard let eq = line.firstIndex(of: "=") else { continue }
            out[String(line[..<eq])] = String(line[line.index(after: eq)...])
        }
        return out
    }

    /// A picture of the app for the human reading a red run (never compared).
    func snap(_ tag: String) {
        let dir = ProcessInfo.processInfo.environment["SF_FLOW_STATE_DIR"] ?? NSTemporaryDirectory()
        try? app.screenshot().pngRepresentation.write(to: URL(fileURLWithPath: "\(dir)/\(name.filter { $0.isLetter })-\(tag).png"))
    }

    func value(_ name: String) -> Double? { state()[name].flatMap { Double($0) } }

    /// Waits until the app says NAME == v (the app writes its state twice a second at least).
    func waitFor(_ name: String, _ v: Double, timeout: TimeInterval = 20, file: StaticString = #filePath, line: UInt = #line) {
        let end = Date().addingTimeInterval(timeout)
        while Date() < end {
            if value(name) == v { return }
            Thread.sleep(forTimeInterval: 0.2)
        }
        snap("fail")
        XCTFail("\(name) is \(value(name).map { String($0) } ?? "missing"), expected \(v) within \(timeout) s; state: \(state()); \(frameNote)", file: file, line: line)
    }

    func assertValue(_ name: String, _ v: Double, file: StaticString = #filePath, line: UInt = #line) {
        XCTAssertEqual(value(name), v, "\(name); state: \(state())", file: file, line: line)
    }

    /// Where the app drew the item `label` (a fraction of the window), once it shows.
    func position(_ label: String, timeout: TimeInterval = 20) -> CGVector? {
        let end = Date().addingTimeInterval(timeout)
        while Date() < end {
            if let s = state()["@" + label] {
                let p = s.split(separator: ",").compactMap { Double($0) }
                if p.count == 3, p[2] == 1, p[0] >= 0 { return CGVector(dx: p[0], dy: p[1]) }
            }
            Thread.sleep(forTimeInterval: 0.2)
        }
        return nil
    }

    /// A real finger tap on the item the app says is there.
    func tap(_ label: String, file: StaticString = #filePath, line: UInt = #line) {
        guard let p = position(label) else { return XCTFail("no visible item \(label); state: \(state())", file: file, line: line) }
        tapAt(Double(p.dx), Double(p.dy))
    }

    /// A tap at a fraction of the screen (the app has no accessibility tree to ask: the screen's frame is the window's).
    func tapAt(_ x: Double, _ y: Double) {
        let window = app.windows.firstMatch
        let frame = window.exists ? window.frame : app.frame
        let origin = app.coordinate(withNormalizedOffset: .zero)
        let target = origin.withOffset(CGVector(dx: frame.minX + frame.width * x, dy: frame.minY + frame.height * y))
        frameNote = "frame \(frame), app \(app.frame), windows \(app.windows.count)"
        target.tap()
        Thread.sleep(forTimeInterval: 0.4)
    }

    /// The flows below need the device's own touches to reach the app while it runs a --ui-test script. They do not yet (12-12: a tap reaches the
    /// app in its normal loop, XCUITest opened a link in What's New, but in --ui-test mode no SDL event arrives, `real_events` stays 0: README, "Open").
    /// Until that is fixed they SKIP, loudly (run-on-mac.sh exits 5 when nothing asserted); SF_FLOW_SIM_TOUCH=1 runs them to retry.
    func requireRealTouch() throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["SF_FLOW_SIM_TOUCH"] == "1",
                          "real touches do not reach a --ui-test app yet (tools/flows/sim, testDiagnoseTouch); SF_FLOW_SIM_TOUCH=1 to try")
    }

    /// A diagnostic: does any real touch reach the app? (a diagnostic, not a flow: SF_FLOW_SIM_DIAG=1 runs it)
    func testDiagnoseTouch() throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["SF_FLOW_SIM_DIAG"] == "1", "diagnostic")
        launch("sim_picker.sfui")
        waitFor("picker_open", 0)
        let before = value("real_events") ?? -1
        print("HIERARCHY \(app.debugDescription)")
        tapAt(0.5, 0.5)
        app.windows.firstMatch.tap()
        app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).press(forDuration: 0.3)
        Thread.sleep(forTimeInterval: 2)
        XCTAssertGreaterThan(value("real_events") ?? -1, before, "no real event arrived after three taps; last \(value("real_last_event") ?? -1); \(state()); \(frameNote)")
    }

    func testDiagnoseRealLoop() throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["SF_FLOW_SIM_DIAG"] == "1", "diagnostic")
        app = XCUIApplication(bundleIdentifier: bundleId)
        app.launch()
        Thread.sleep(forTimeInterval: 20)
        let dir = ProcessInfo.processInfo.environment["SF_FLOW_STATE_DIR"] ?? NSTemporaryDirectory()
        try? XCUIScreen.main.screenshot().pngRepresentation.write(to: URL(fileURLWithPath: "\(dir)/real-a.png"))
        tapAt(0.696, 0.14)
        Thread.sleep(forTimeInterval: 2)
        try? XCUIScreen.main.screenshot().pngRepresentation.write(to: URL(fileURLWithPath: "\(dir)/real-b.png"))
    }

    // MARK: flows (each one mirrors a Linux flow in tests/ui/flows: the real input path under it)

    /// popup_close_inputs: a tap on a choice closes the Alpha and Stroke pickers; a tap outside closes one too.
    func testPickersCloseOnTap() throws {
        try requireRealTouch()
        launch("sim_picker.sfui")
        waitFor("picker_open", 0)
        tap("##tile.alpha")
        waitFor("picker_open", 1)
        tap("Square##alpha0")
        waitFor("picker_open", 0)
        tap("##tile.stroke")
        waitFor("picker_open", 1)
        tap("Spray##stroke")
        waitFor("picker_open", 0)
        tap("##tile.alpha")
        waitFor("picker_open", 1)
        tapAt(0.5, 0.8)
        waitFor("picker_open", 0)
    }

    /// typing_letters_stable: the real keyboard comes up for the command palette's field, typing letters (shortcut keys among them)
    /// opens and closes no panel and moves no shelf, and turning the iPad both ways changes nothing for good.
    func testTypingKeepsLayoutAndRotation() throws {
        try requireRealTouch()
        launch("sim_typing.sfui")
        waitFor("command_palette_open", 0)
        let left = value("left_tray_open"), right = value("right_tray_open"), shelves = value("shelves_visible")
        tap("##search")
        waitFor("command_palette_open", 1)
        XCTAssertTrue(app.keyboards.firstMatch.waitForExistence(timeout: 10), "the on-screen keyboard never came up for the palette's field")
        app.typeText("gfpmxbs")
        Thread.sleep(forTimeInterval: 1.0)
        assertValue("command_palette_open", 1)
        assertValue("left_tray_open", left ?? -1)
        assertValue("right_tray_open", right ?? -1)
        assertValue("shelves_visible", shelves ?? -1)
        XCUIDevice.shared.orientation = .portrait
        Thread.sleep(forTimeInterval: 2.0)
        XCUIDevice.shared.orientation = .landscapeLeft
        Thread.sleep(forTimeInterval: 2.0)
        assertValue("command_palette_open", 1)
        assertValue("shelves_visible", shelves ?? -1)
    }
}
