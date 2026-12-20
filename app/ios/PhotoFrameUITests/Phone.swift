import XCTest

/// The app on the simulator, and the fake frame it talks to. `test.sh` starts the fake
/// frame and passes its port.
@MainActor class PhoneTest: XCTestCase {
    static let code = "123456"
    let app = XCUIApplication()
    let frame = URL(string: "http://127.0.0.1:\(ProcessInfo.processInfo.environment["FRAME_PORT"] ?? "8080")")!

    override func setUp() async throws {
        continueAfterFailure = false
        try await trouble(["offline": false, "bytesPerSecond": 0, "dropNext": 0, "loseAnswer": 0, "freeBytes": NSNull(), "cardState": "ok"])
        if try await state().hangs != "landscape" { try await otherPhoneTurns("landscape") }
    }

    // MARK: The fake frame

    struct State: Decodable {
        var log: [String], photos: [String], hangs: String
        /// Photos that came in. One that the frame has already is kept once, so counting the
        /// photos on the card is not enough.
        var arrivals: Int { log.filter { $0.contains("Saved ") || $0.contains("kept once") }.count }
        /// The size of each photo that was saved, the newest last.
        var saved: [(width: Int, height: Int)] {
            log.compactMap { line in
                line.firstMatch(of: #/Saved (\d+)x(\d+)/#).flatMap { m in Int(m.1).flatMap { w in Int(m.2).map { (w, $0) } } }
            }
        }
    }

    func state() async throws -> State {
        try await JSONDecoder().decode(State.self, from: URLSession.shared.data(from: frame.appending(path: "fake/state")).0)
    }

    func trouble(_ change: [String: Any]) async throws {
        var r = URLRequest(url: frame.appending(path: "fake/set"))
        r.httpMethod = "POST"
        r.httpBody = try JSONSerialization.data(withJSONObject: change)
        let (_, answer) = try await URLSession.shared.data(for: r)
        XCTAssertEqual((answer as? HTTPURLResponse)?.statusCode, 200)
    }

    /// Somebody else in the family turns the same frame.
    func otherPhoneTurns(_ way: String) async throws {
        struct Joined: Decodable { var token: String }
        func call(_ method: String, _ path: String, _ body: [String: String], _ token: String? = nil) async throws -> Data {
            var r = URLRequest(url: frame.appending(path: "api/v1/" + path))
            r.httpMethod = method
            r.httpBody = try JSONSerialization.data(withJSONObject: body)
            if let token { r.setValue("Bearer " + token, forHTTPHeaderField: "Authorization") }
            return try await URLSession.shared.data(for: r).0
        }
        let joined = try JSONDecoder().decode(Joined.self, from: try await call("POST", "pair", ["code": Self.code, "device": "Other phone"]))
        _ = try await call("PUT", "settings", ["hangs": way], joined.token)
        let now = try await state().hangs
        XCTAssertEqual(now, way)
    }

    // MARK: The app

    /// Without `finding` the app looks for no frames, so it never meets someone else's fake frame.
    func start(fresh: Bool = true, finding: Bool = false, _ more: [String] = []) {
        app.launchArguments = (fresh ? ["-fresh"] : []) + (finding ? [] : ["-findNothing"]) + more
        app.launch()
    }

    func see(_ e: XCUIElement, _ seconds: TimeInterval = 10, file: StaticString = #filePath, line: UInt = #line) {
        XCTAssertTrue(e.waitForExistence(timeout: seconds), "not on the screen: \(e)", file: file, line: line)
    }

    func press(_ name: String, file: StaticString = #filePath, line: UInt = #line) {
        let b = app.buttons[name].firstMatch
        // It can be below the edge, in a long list or with very large text.
        if !b.waitForExistence(timeout: 10) { for _ in 0..<4 where !b.exists { app.swipeUp(velocity: .slow) } }
        see(b, 2, file: file, line: line)
        for _ in 0..<8 where !b.isHittable { app.swipeUp(velocity: .slow) }
        b.tap()
    }

    /// Scrolls until it can be touched. A list only knows the rows that are on the screen.
    func bring(_ e: XCUIElement, down: Bool = true, file: StaticString = #filePath, line: UInt = #line) {
        for _ in 0..<8 where !(e.exists && e.isHittable) { down ? app.swipeUp(velocity: .slow) : app.swipeDown(velocity: .slow) }
        see(e, file: file, line: line)
    }

    func text(_ part: String) -> XCUIElement {
        app.staticTexts.matching(NSPredicate(format: "label CONTAINS %@", part)).firstMatch
    }

    /// Up to "You're connected", which has the button to choose photos.
    func join() {
        press("Look for my frame")
        typeAddress()
        digits(Self.code)
        leaveItTurned()
    }

    /// The question after joining, up to "You're connected". The frame stays as it is.
    func leaveItTurned() {
        see(text("Which way is your frame turned?"), 15)
        see(app.buttons["Landscape, chosen"])
        picture("turn")
        press("Continue")
        see(text("You're connected to Fake frame"))
    }

    /// The last resort, so it only shows up after the app has looked for a while.
    func typeAddress() {
        see(text("We can't see your frame yet"), 15)
        press("Type an address")
        let field = app.textFields["Address of the frame"], address = frame.host()! + ":\(frame.port!)"
        see(field)
        see(app.keyboards.firstMatch)
        field.typeText(address)
        XCTAssertEqual(field.value as? String, address)
        field.typeText("\n")
    }

    func digits(_ code: String) {
        let field = app.textFields["The 6 digits"]
        see(field)
        field.typeText(code)
    }

    /// Takes photos from the phone's own picker, which belongs to another program.
    func pick(_ numbers: [Int], button: String = "Choose photos", total: Int? = nil) {
        let total = total ?? numbers.count
        press(button)
        // Not the icons on our own buttons, whose names start with "photo" too.
        let photos = app.images.matching(NSPredicate(format: "label BEGINSWITH 'Photo' AND NOT identifier BEGINSWITH 'photo'"))
        // Apple's own card about privacy. With very large text it covers all photos.
        if !photos.firstMatch.waitForExistence(timeout: 6), app.buttons["Close"].firstMatch.exists { app.buttons["Close"].firstMatch.tap() }
        see(photos.firstMatch, 20)
        for n in numbers { photos.element(boundBy: n).coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).tap() }
        let done = app.buttons.matching(NSPredicate(format: "label IN {'Add', 'Done'}")).firstMatch
        see(done)
        done.tap()
        XCTAssertTrue(photos.firstMatch.waitForNonExistence(timeout: 15), "the picker closes")
        see(text("Tap a photo to change it"), 30)
        for _ in 0..<8 where !app.buttons["Change photo \(total)"].exists { app.swipeUp(velocity: .slow) }
        see(app.buttons["Change photo \(total)"], 20)
    }

    /// Only there while the frame answers at home.
    var keepFullSize: XCUIElement { app.switches["keepFullSize"].firstMatch }

    func picture(_ name: String) {
        let a = XCTAttachment(screenshot: app.screenshot())
        a.name = name
        a.lifetime = .keepAlways
        add(a)
    }
}
