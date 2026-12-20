import XCTest

final class FrameScreenTests: PhoneTest {
    func testLookDeleteAndSettings() async throws {
        start()
        press("Look for my frame")
        typeAddress()
        digits("000000")
        see(text("Those are not the digits"))
        digits(Self.code)
        leaveItTurned()
        pick([0, 3])
        press("Send 2 photos")
        see(app.buttons["Done"], 30)
        press("Done")

        press("Photos on the frame")
        bring(app.buttons["Photo 2"])
        let before = try await state().photos
        press("Photo 1")
        press("Delete from the frame")
        see(text("This cannot be undone"))
        press("Keep it")
        let same = try await state().photos
        XCTAssertEqual(same, before)
        press("Delete from the frame")
        press("Delete")
        XCTAssertTrue(app.buttons["Close"].waitForNonExistence(timeout: 10))
        let after = try await state().photos
        XCTAssertEqual(after, Array(before.dropFirst()))
        picture("frame")

        press("Settings")
        let name = app.textFields["frameName"]
        see(name)
        let night = app.switches["Switch the screen off at night"].firstMatch
        bring(night)
        night.coordinate(withNormalizedOffset: CGVector(dx: 0.9, dy: 0.5)).tap()
        bring(app.staticTexts["Off at"])
        let log = try await waitForLog("\"enabled\": true")
        XCTAssertTrue(log.contains("timeZone"), "the app fills in the time zone: \(log)")
        picture("settings")
        // Leaving at once must not lose the change.
        bring(night, down: false)
        night.coordinate(withNormalizedOffset: CGVector(dx: 0.9, dy: 0.5)).tap()
        app.navigationBars.buttons.firstMatch.tap()
        _ = try await waitForLog("\"enabled\": false")
        press("Settings")

        try await trouble(["offline": true])
        see(text("Settings can only be changed at home"), 25)
        app.navigationBars.buttons.firstMatch.tap()
        see(text("Your frame is out of reach"))
        try await trouble(["offline": false])
        see(text("Which way is your frame turned?"), 20)

        press("Settings")
        press("Disconnect this phone")
        press("Disconnect")
        see(app.buttons["Look for my frame"])
    }

    private func waitForLog(_ part: String) async throws -> String {
        for _ in 0..<20 {
            if let line = try await state().log.last(where: { $0.contains(part) }) { return line }
            try await Task.sleep(for: .milliseconds(500))
        }
        XCTFail("the frame never heard \(part)")
        return ""
    }

    /// Everything can still be reached with the largest text there is.
    func testVeryLargeText() async throws {
        _ = try await ownerConnectsTheMailbox()
        start(["-UIPreferredContentSizeCategoryName", "UICTContentSizeCategoryAccessibilityXXXL"])
        picture("large join")
        press("I have an invite")
        see(app.buttons["Scan the code"])
        picture("large invite ways")
        press("Back")
        join()
        picture("large connected")
        pick([1])
        picture("large to send")
        press("Change photo 1")
        see(app.buttons["Portrait"])
        picture("large editor")
        press("My own crop")
        press("Turn")
        press("Light")
        see(app.sliders["Colour"])
        press("Landscape")
        press("Undo")
        press("Done")
        press("Send")
        see(app.buttons["Done"], 30)
        picture("large sending")
        press("Done")
        see(text("Your frame is ready"))
        picture("large home")
        press("Photos on the frame")
        see(app.buttons["Landscape, chosen"])
        picture("large frame")
        bring(text("Sending from away"))
        text("Sending from away").tap()
        see(app.buttons["Share the invite"], 20)
        picture("large mailbox on")
        bring(app.buttons["Turn off"])
        press("Share the invite")
        see(app.buttons["Continue"])
        picture("large question")
    }

    /// The frame prepares a card on its own screen. The app only says where to look.
    func testACardToPrepare() async throws {
        start()
        join()
        skipThePhotos()
        try await trouble(["cardState": "wrong_format"])
        press("Photos on the frame")
        let words = text("The card in your frame has to be prepared. Look at the frame's screen, it shows what to do.")
        see(words, 20)
        XCTAssertLessThan(words.frame.minY, text("Which way is your frame turned?").frame.minY, "what needs attention comes first")
        picture("card to prepare")
        try await trouble(["cardState": "ok"])
        see(text("free on the card"), 20)
    }

    private func start(_ more: [String]) { start(fresh: true, more) }
}
