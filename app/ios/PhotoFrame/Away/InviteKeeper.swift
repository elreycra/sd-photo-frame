import FrameKit
import SwiftUI

/// The invite this phone sends with when it is not at home. It lives in the Keychain only.
@Observable final class InviteKeeper {
    private(set) var invite: Invite?
    /// The frame that gave it to us at home. Nil when a person shared it.
    private(set) var from: String?
    /// The mailbox does not take it any more.
    private(set) var refused = false
    /// The one to send with.
    var good: Invite? { refused ? nil : invite }

    /// Says only that this app has an invite, because the Keychain outlives the app.
    static let mark = "hasInvite"
    private struct Saved: Codable { var link: String, from: String?, refused: Bool }

    init() {
        guard UserDefaults.standard.bool(forKey: Self.mark) else {
            Keychain.deleteAll(.invite)
            return
        }
        guard let data = Keychain.read(.invite, "mine"), let s = try? JSONDecoder().decode(Saved.self, from: data) else { return }
        invite = Invite(s.link)
        from = s.from
        refused = s.refused
    }

    func take(_ new: Invite, from frame: String?) {
        guard new != invite || from != frame || refused else { return }
        (invite, from, refused) = (new, frame, false)
        save()
    }

    /// Only if it is still the one we have. A new one can have arrived in the meantime.
    func refuse(_ old: Invite) {
        guard old == invite else { return }
        refused = true
        save()
    }

    func forget() {
        (invite, from, refused) = (nil, nil, false)
        Keychain.deleteAll(.invite)
        UserDefaults.standard.removeObject(forKey: Self.mark)
    }

    private func save() {
        guard let invite, let data = try? JSONEncoder().encode(Saved(link: invite.link, from: from, refused: refused)) else { return }
        Keychain.save(.invite, data, for: "mine")
        UserDefaults.standard.set(true, forKey: Self.mark)
    }
}
