import UIKit
import XCTest

/// Sending from anywhere through the owner's mailbox, against the fake one.
final class AwayTests: PhoneTest {
    /// Set up, share, show the code, make a new invite, turn off.
    func testTheOwnerSetsItUp() async throws {
        start()
        join()
        skipThePhotos()
        press("Photos on the frame")
        bring(text("Sending from away"))
        text("Sending from away").tap()
        press("Connect my mailbox")
        let address = app.textFields["Address of the mailbox"], password = app.secureTextFields["Password of the mailbox"]
        see(address)
        address.tap()
        address.typeText("photo-mailbox")
        password.tap()
        password.typeText("short")
        press("Connect")
        see(text("That does not look like a mailbox address"))
        address.tap()
        address.typeText(String(repeating: XCUIKeyboardKey.delete.rawValue, count: 13) + mailbox.absoluteString)
        press("Connect")
        see(text("The password has at least 16 characters"))
        password.tap()
        password.typeText("this is not the one") // a field with a password empties itself first
        press("Connect")
        see(text("The mailbox says that this is not its password"))
        picture("mailbox form")
        press("Show the password")
        let open = app.textFields["Password of the mailbox"]
        see(open)
        open.tap()
        open.typeText(String(repeating: XCUIKeyboardKey.delete.rawValue, count: 30) + Self.password)
        press("Connect")
        see(text("Sending from away is on"), 30)
        doNotSaveThePassword()
        picture("mailbox on")
        try await collect()

        press("Share the invite")
        see(text("Give it only to people you trust"))
        press("Continue")
        let close = app.buttons.matching(NSPredicate(format: "label IN {'Close', 'header.closeButton'} OR identifier == 'header.closeButton'")).firstMatch
        // A new system shows a small window without a cross. A tap beside it closes it.
        let cross = close.waitForExistence(timeout: 8)
        picture("share")
        if cross { close.tap() } else { app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.15)).tap() }
        press("Show a code to scan")
        see(app.images["The code to scan"])
        picture("invite code")
        press("Done")

        see(text("Last checked"), 40) // the screen asks again every half a minute
        let first = try await invite()
        try await mailboxTrouble(["offline": true])
        press("Make a new invite")
        see(text("every phone has to join again"))
        app.alerts.buttons["Make a new invite"].tap()
        see(text("Nothing has changed"), 30)
        let same = try await invite()
        XCTAssertEqual(same, first)
        try await mailboxTrouble(["offline": false])
        press("Make a new invite")
        app.alerts.buttons["Make a new invite"].tap()
        see(text("There is a new invite"), 30)
        let second = try await invite()
        XCTAssertNotEqual(second, first)

        // Somebody installed the mailbox again, so it does not know the frame any more.
        try await mailboxTrouble(["forgetBoxes": true])
        try await collect()
        see(text("The mailbox did not accept the frame"), 20)
        XCTAssertEqual(app.textFields["Address of the mailbox"].value as? String, mailbox.absoluteString)
        let again = app.secureTextFields["Password of the mailbox"]
        again.tap()
        again.typeText(Self.password)
        press("Connect")
        see(text("Sending from away is on"), 30)
        doNotSaveThePassword()
        let third = try await invite()
        XCTAssertEqual(third, second, "invites stay good")

        press("Turn off")
        app.alerts.buttons["Turn off"].tap()
        see(app.buttons["Connect my mailbox"], 20)
        let off = try await state().mailbox.state
        XCTAssertEqual(off, "off")
    }

    /// A phone that joined at home learns the invite by itself. Then home, away, a hotel, a full
    /// mailbox, full size that waits, and home again.
    func testHomeAwayAndBack() async throws {
        _ = try await ownerConnectsTheMailbox()
        start()
        join()
        pick([0])
        press("Send")
        see(text("On the frame"), 30)
        press("Done")

        pick([1])
        let before = try await state().arrivals
        try await trouble(["offline": true])
        press("Send")
        see(text("On its way"), 40)
        see(text("The frame collects these by itself"))
        picture("on its way")
        press("Done")
        see(text("You are not at home. Photos you send go to your frame by themselves."), 20)
        try await trouble(["offline": false])
        try await collect()
        let after = try await state().arrivals
        XCTAssertEqual(after, before + 1, "it is on the card")

        // Full size waits for home, and never goes out smaller by itself.
        pick([2])
        see(keepFullSize, 20)
        keepFullSize.coordinate(withNormalizedOffset: CGVector(dx: 0.93, dy: 0.5)).tap()
        try await trouble(["offline": true])
        press("Send")
        see(text("Waiting until you are home, because it keeps its full size"), 30)
        picture("full size waits")
        try await mailboxTrouble(["full": true])
        press("Send a smaller one now")
        see(text("The mailbox is full. We try again every 10 minutes."), 30)
        picture("mailbox full")
        // A hotel's page must not count as sent.
        try await mailboxTrouble(["full": false, "wifiLogin": true])
        app.terminate()
        start(fresh: false)
        app.buttons.matching(NSPredicate(format: "label BEGINSWITH 'Sending'")).firstMatch.tap()
        see(text("Waiting for the internet"), 40)
        try await mailboxTrouble(["wifiLogin": false])
        see(text("On its way"), 60)
        try await trouble(["offline": false])
        try await collect()
        let all = try await state().arrivals
        XCTAssertEqual(all, before + 2)
    }

    /// Somebody who has never been near the frame: scans an invite, sends, and gets a new
    /// invite after the owner has blocked the old one.
    func testSendingWithOnlyAnInvite() async throws {
        let invite = try await ownerConnectsTheMailbox(), before = try await state().arrivals
        start(["-scanned", "https://example.com/menu", invite])
        press("I have an invite")
        picture("invite ways")
        press("Scan the code")
        press("Continue")
        see(text("That is not an invite"))
        see(text("Send photos to this frame?"))
        see(text("127.0.0.1"))
        picture("invite question")
        press("Yes, connect")
        see(text("Photos you send go to the frame by themselves"))
        pick([0])
        XCTAssertFalse(keepFullSize.exists, "only offered at home")
        press("Send")
        see(text("On its way"), 30)
        press("Done")
        try await collect()
        let arrived = try await state().arrivals
        XCTAssertEqual(arrived, before + 1)

        _ = try await owner("POST", "invite/reset")
        pick([1])
        press("Send")
        see(text("This invite does not work any more. Ask the owner of the frame for a new one."), 30)
        picture("invite refused")
        press("I have a new invite")
        UIPasteboard.general.string = "With this you can send photos to our picture frame. Install the SD Photo Frame app, then open this link: " + (try await self.invite())
        press("Paste")
        see(text("Your invite is up to date"))
        press("Done")
        see(text("On its way"), 30)
        press("Done")
        try await collect()
        let both = try await state().arrivals
        XCTAssertEqual(both, before + 2, "the photo that was refused was kept")

        press("About the frame")
        see(text("To see its photos and settings, join it at home with the 6 digits"))
        picture("invite only")
        press("Leave this frame")
        app.alerts.buttons["Leave"].tap()
        see(app.buttons["I have an invite"])
    }

    /// Any web page can open such a link, so it never connects by itself.
    func testALinkAlwaysAsksFirst() async throws {
        let invite = try await ownerConnectsTheMailbox(), mark = invite.firstIndex(of: "#")!
        let host = mailbox.absoluteString.replacingOccurrences(of: ":", with: "%3A").replacingOccurrences(of: "/", with: "%2F")
        // Like the button on the mailbox's page.
        let link = URL(string: "photoframe://join#u=\(host)&" + invite[invite.index(after: mark)...])!
        start()
        see(app.buttons["Look for my frame"])
        follow(link)
        see(text("Send photos to this frame?"), 20)
        press("No")
        see(app.buttons["Look for my frame"])
        follow(URL(string: "photoframe://join#b=broken")!)
        see(text("That is not a complete invite"), 20)
        press("Cancel")
        follow(link)
        press("Yes, connect")
        skipThePhotosOfAnInvitedPhone()

        // Another frame: not without asking, and not while photos wait for this one.
        let other = URL(string: link.absoluteString.replacingOccurrences(of: "&b=", with: "&b=A"))!
        follow(other)
        see(text("Send to the other frame instead?"), 20)
        press("Keep this one")
        try await mailboxTrouble(["offline": true])
        pick([0])
        press("Send")
        see(text("Waiting for the internet"), 30)
        follow(other)
        see(text("1 photo is still waiting for the frame. Send them or take them off the list first."), 20)
        press("OK")
        try await mailboxTrouble(["offline": false])
        see(text("On its way"), 45)
        press("Done")

        // Later this phone is at the frame, and joins it with the digits. Then it can do both.
        press("About the frame")
        press("Join at home")
        press("Look for my frame")
        typeAddress()
        digits(Self.code)
        leaveItTurned()
        press("Done")
        see(text("free on the card"), 15)
    }

    private func skipThePhotosOfAnInvitedPhone() {
        press("Choose photos")
        let cancel = app.buttons["Cancel"].firstMatch
        see(cancel, 20)
        cancel.tap()
        see(app.buttons["About the frame"])
    }
}
