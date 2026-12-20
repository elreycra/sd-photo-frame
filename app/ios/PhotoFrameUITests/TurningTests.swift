import XCTest

/// Landscape or portrait, from the tap to the picture on the frame.
final class TurningTests: PhoneTest {
    func testTurningTheFrame() async throws {
        start()
        press("Look for my frame")
        typeAddress()
        digits(Self.code)
        see(text("Which way is your frame turned?"), 15)
        let photos = try await state().photos, changes = try await settingsChanged()
        press("Landscape, chosen")

        // No answer: nothing is claimed, and the choice stays where it was.
        try await trouble(["offline": true])
        press("Portrait")
        see(text("Your frame did not answer. Try again in a moment."))
        XCTAssertTrue(app.buttons["Landscape, chosen"].exists)
        picture("no answer")
        let same = try await state().hangs, none = try await settingsChanged()
        XCTAssertEqual(same, "landscape")
        XCTAssertEqual(none, changes, "the chosen one sends nothing")

        // The frame turned after all. For the app a lost answer and another phone look the same.
        try await trouble(["offline": false])
        try await otherPhoneTurns("portrait")
        see(app.buttons["Portrait, chosen"], 20)
        see(text("The picture has turned. Now turn your frame upright, with the cable at the bottom."))
        XCTAssertEqual(text("Photos already on your frame stay whole").exists, !photos.isEmpty)
        picture("turned")
        press("Continue")
        see(text("You're connected to Fake frame"))

        // From now on photos start upright. One is edited, one is not.
        pick([0, 1])
        press("Change photo 1")
        see(app.buttons["Portrait"])
        XCTAssertTrue(app.buttons["Portrait"].isSelected)
        press("Light")
        app.sliders["Brightness"].adjust(toNormalizedSliderPosition: 0.7)
        press("Done")
        see(app.buttons["Change photo 2"])
        app.navigationBars.buttons.firstMatch.tap()

        press("Photos on the frame")
        see(app.buttons["Portrait, chosen"])
        press("Landscape")
        see(text("The picture has turned. Now turn your frame onto its long side."))
        see(app.buttons["Landscape, chosen"])
        picture("frame screen")
        let after = try await state()
        XCTAssertEqual(after.hangs, "landscape")
        let last = try await settingsChanged().last
        XCTAssertTrue(last?.hasSuffix("Settings changed: {\"hangs\": \"landscape\"}") == true, "nothing else is sent: \(last ?? "")")
        XCTAssertEqual(after.photos, photos, "photos on the frame stay as they are")
        app.navigationBars.buttons.firstMatch.tap()

        press("Photos to send (2)")
        press("Change photo 1")
        see(text("Your frame is turned to landscape. This picture will have black at the sides there."))
        XCTAssertTrue(app.buttons["Portrait"].isSelected, "an edited photo stays as it is")
        press("Cancel")
        press("Change photo 2")
        see(app.buttons["Landscape"])
        XCTAssertTrue(app.buttons["Landscape"].isSelected, "the other one got a new crop")
        XCTAssertFalse(text("Your frame is turned to").exists)
    }

    private func settingsChanged() async throws -> [String] {
        try await state().log.filter { $0.contains("Settings changed") }
    }
}
