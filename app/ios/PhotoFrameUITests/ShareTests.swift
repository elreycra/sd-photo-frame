import XCTest

/// The phone's Share button (AP7), and sending after the person has left the app (AP8).
final class ShareTests: PhoneTest {
    /// Shares two photos from the phone's own Photos app before any frame is joined. They wait
    /// for the person to join, and nothing goes out before Send.
    func testSharingFromThePhotosApp() async throws {
        start()
        see(app.buttons["Look for my frame"])
        app.terminate()
        let before = try await state().arrivals

        let photos = XCUIApplication(bundleIdentifier: "com.apple.mobileslideshow")
        photos.launch()
        for name in ["Continue", "Not Now", "Get Started"] {
            let b = photos.buttons[name].firstMatch
            if b.waitForExistence(timeout: 3) { b.tap() }
        }
        let select = photos.buttons["Select"].firstMatch
        see(select, 20)
        select.tap()
        // Pictures on a new system, and cells on an old one.
        let pictures = photos.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH 'Photo,'"))
        see(pictures.firstMatch, 20)
        let share = photos.buttons["Share"].firstMatch
        // An old system only listens to a tap on a point, and not while the screen is changing.
        func choose(_ n: Int, _ seconds: TimeInterval = 0) {
            let middle = pictures.element(boundBy: n).coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
            if seconds > 0 { middle.press(forDuration: seconds) } else { middle.tap() }
        }
        choose(0)
        if !share.wait(for: \.isEnabled, toEqual: true, timeout: 4) { choose(0, 0.15) }
        if !share.wait(for: \.isEnabled, toEqual: true, timeout: 4) {
            if #unavailable(iOS 18) { throw XCTSkip("Apple's old Photos app does not let a test choose photos") }
        }
        choose(1)
        picture("photos app", of: photos)
        share.tap()
        let ours = photos.descendants(matching: .any).matching(NSPredicate(format: "label == 'Photo Frame'")).firstMatch
        see(ours, 20)
        picture("share window", of: photos)
        ours.tap()
        let ready = photos.staticTexts["2 photos are ready. Open Photo Frame to send them."]
        see(ready, 20)
        picture("shared", of: photos)
        photos.buttons["Done"].firstMatch.tap()

        start(fresh: false)
        press("Look for my frame")
        typeAddress()
        digits(Self.code)
        leaveItTurned()
        press("Show my photos")
        see(app.buttons["Change photo 2"], 20)
        XCTAssertFalse(app.buttons["Change photo 3"].exists)
        let still = try await state().arrivals
        XCTAssertEqual(still, before)
        press("Send 2 photos")
        see(app.buttons["Done"], 30)
        let after = try await state().arrivals
        XCTAssertEqual(after, before + 2)
    }

    func testGoesOnAfterLeavingTheApp() async throws {
        start()
        join()
        pick([0, 1, 2])
        let before = try await state().arrivals
        try await trouble(["bytesPerSecond": 300_000])
        press("Send 3 photos")
        see(app.progressIndicators.firstMatch)
        XCUIDevice.shared.press(.home)
        XCTAssertTrue(app.wait(for: .runningBackground, timeout: 5))
        let early = try await state().arrivals
        XCTAssertLessThan(early, before + 3, "not all were there before the app was left")
        for _ in 0..<50 {
            if try await state().arrivals == before + 3 { return }
            try await Task.sleep(for: .milliseconds(500))
        }
        XCTFail("they did not all arrive while the app was in the background")
    }
}
