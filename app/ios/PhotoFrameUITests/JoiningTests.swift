import XCTest

final class JoiningTests: PhoneTest {
    /// The normal way: the app sees the frame on the Wi-Fi and asks for nothing but the digits.
    func testFindsTheFrameByItself() async throws {
        guard ProcessInfo.processInfo.environment["FRAME_ANNOUNCED"] == "1" else { throw XCTSkip("this fake frame is not announced") }
        start(finding: true)
        press("Look for my frame")
        see(text("Type the 6 digits on your frame"), 15)
        see(text("“Fake frame”"))
        picture("found")
        // Back must not jump forward again at once.
        press("Back")
        see(text("Tap your frame"))
        sleep(3)
        press("Fake frame")
        digits(Self.code)
        see(text("You're connected to Fake frame"), 15)
        press("Choose photos")
        let cancel = app.buttons["Cancel"].firstMatch
        see(cancel, 20)
        cancel.tap()
        see(text("Your frame is ready"))
    }

    /// Everything about scanning except the camera itself, which a simulator does not have.
    func testScanning() async throws {
        let code = { (digits: String) in "http://\(self.frame.host()!):\(self.frame.port!)/#c=\(digits)" }
        start(["-scanned", "https://example.com/menu", code("000000"), code(Self.code)])
        press("Look for my frame")
        press("Scan the code on the frame")
        see(text("The camera is used only to scan the code on your frame"))
        picture("camera why")
        press("Continue")
        see(text("That is not the code on the frame"))
        picture("wrong code")
        see(text("The frame shows a new code now. Scan it again."))
        see(text("You're connected to Fake frame"), 15)
    }

    /// What the real frame's code holds: a name, which the app swaps for the address it was given.
    func testScansTheNameOfAFrameItFound() async throws {
        guard ProcessInfo.processInfo.environment["FRAME_ANNOUNCED"] == "1" else { throw XCTSkip("this fake frame is not announced") }
        start(finding: true, ["-scanned", "http://photoframe.local:\(frame.port!)/#c=\(Self.code)"])
        press("Look for my frame")
        see(text("Type the 6 digits on your frame"), 15)
        press("Scan the code on the frame")
        press("Continue")
        see(text("You're connected to Fake frame"), 15)
    }

    /// Typing goes on when there is no camera, or when the person said no to it.
    func testWithoutACamera() async throws {
        start()
        press("Look for my frame")
        press("Scan the code on the frame")
        see(text("The app can't use the camera"))
        typeAddress()
        see(text("Type the 6 digits on your frame"))
        press("Scan the code on the frame")
        see(text("The app can't use the camera. Please type the 6 digits."))
        picture("no camera")
        digits(Self.code)
        see(text("You're connected to Fake frame"), 15)
    }
}
