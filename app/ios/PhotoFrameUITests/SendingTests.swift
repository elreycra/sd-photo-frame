import XCTest

final class SendingTests: PhoneTest {
    /// Join, pick, edit, send, with the frame out of reach for a while.
    func testTheWholeWay() async throws {
        start()
        press("Look for my frame")
        XCTAssertFalse(app.buttons["Type an address"].exists, "only after looking for a while")
        see(text("We can't see your frame yet"), 15)
        see(text("A guest Wi-Fi does not work"))
        picture("not found")
        press("Type an address")
        let field = app.textFields["Address of the frame"]
        see(field)
        field.typeText("example.com\n")
        see(text("not the address of a frame in your home"))
        press("Back")
        join()
        picture("connected")

        pick([0, 1])
        press("Change photo 1")
        press("Portrait")
        see(text("Your frame is turned to landscape. This picture will have black at the sides there."))
        press("Turn")
        press("Turn a quarter to the right")
        app.sliders["Straighten"].adjust(toNormalizedSliderPosition: 0.7)
        XCTAssertTrue((app.sliders["Straighten"].value as? String)?.hasSuffix("°") == true, "VoiceOver says degrees")
        press("Light")
        app.sliders["Brightness"].adjust(toNormalizedSliderPosition: 0.7)
        picture("editor")
        press("Undo")
        press("Start again")
        XCTAssertFalse(app.buttons["Start again"].isEnabled)
        press("Undo")
        XCTAssertTrue(app.buttons["Start again"].isEnabled)
        press("Done")

        see(keepFullSize)
        let before = try await state()
        try await trouble(["offline": true])
        XCTAssertTrue(keepFullSize.waitForNonExistence(timeout: 20), "full size is only offered at home")
        press("Send 2 photos")
        see(text("Your frame is out of reach"))
        XCTAssertEqual(app.staticTexts.matching(identifier: "Waiting for the frame. It goes out when you are home.").count, 2)
        try await trouble(["offline": false])
        see(app.buttons["Done"], 45)
        picture("sent")
        XCTAssertEqual(app.staticTexts.matching(identifier: "On the frame").count, 2)
        let after = try await state()
        XCTAssertEqual(after.arrivals, before.arrivals + 2)
        XCTAssertEqual(after.saved.suffix(2).filter { abs($0.width * 8 - $0.height * 5) <= 8 }.count, 1, "one portrait picture that fills the screen: \(after.log.suffix(6))")
        press("Done")
        see(text("Your frame is ready"))
    }

    /// The picker closes every time, and never brings back what was chosen before. Also when
    /// the screens behind it are drawn again all the time.
    func testPickingAgainAndAgain() async throws {
        start(["-restless"])
        join()
        pick([0, 1])
        for total in 3...4 {
            pick([2], button: "Add", total: total)
            XCTAssertFalse(app.buttons["Change photo \(total + 1)"].exists)
        }
        app.navigationBars.buttons.firstMatch.tap()
        see(app.buttons["Photos to send (4)"])
        pick([3], total: 5)
    }

    /// The photos wait on the phone, also when the app is closed.
    func testCarriesOnAfterClosing() async throws {
        start()
        join()
        pick([2])
        try await trouble(["offline": true])
        press("Send")
        see(text("Your frame is out of reach"))
        app.terminate()
        let before = try await state().arrivals
        try await trouble(["offline": false])
        start(fresh: false)
        see(app.buttons["Photos on the frame"])
        for _ in 0..<40 {
            if try await state().arrivals == before + 1 { return }
            try await Task.sleep(for: .milliseconds(500))
        }
        XCTFail("the photo never arrived")
    }

    func testFullSizeAndAFullCard() async throws {
        start()
        join()
        pick([0])
        let keep = keepFullSize
        see(keep)
        keep.coordinate(withNormalizedOffset: CGVector(dx: 0.93, dy: 0.5)).tap()
        XCTAssertEqual(keep.value as? String, "1")
        try await trouble(["freeBytes": 1000])
        press("Send")
        see(text("The card in the frame is full"), 20)
        picture("card full")
        try await trouble(["freeBytes": NSNull()])
        press("Try again")
        see(app.buttons["Done"], 30)
        let saved = try await state().log.last { $0.contains("Saved") } ?? ""
        let size = saved.split(separator: " ").first { $0.contains("x") && $0.first?.isNumber == true }?.split(separator: "x").first.flatMap { Int($0) } ?? 0
        XCTAssertGreaterThan(size, 2560, saved)
        press("Done")

        // The frame forgets this phone. The photos wait until it has joined again.
        try await trouble(["forgetPhones": true])
        see(text("does not know this phone any more"), 25)
        press("Join again")
        press("Look for my frame")
        typeAddress()
        digits(Self.code)
        see(text("You're connected to Fake frame"), 15)
        press("Done")
        see(text("Your frame is ready"), 15)
    }
}
