import Foundation

// Reading what people type, scan or open to use a mailbox. Rules in
// app/shared/sending-from-away.md, and every example of app/shared/invites.json is a test.

/// Where the owner's mailbox answers, such as `https://photo-mailbox.ana.workers.dev`. Always
/// in one form, so that two of them can be compared.
public struct MailboxAddress: Hashable, Sendable, CustomStringConvertible {
    public let text: String
    public var description: String { text }
    /// What people see of it: the name without the `https://`.
    public var name: String { text.split(separator: "/").last.map(String.init) ?? text }
    var url: URL { URL(string: text)! }

    /// A debug build also talks to the fake mailbox on the same computer, over plain HTTP.
    /// The app people get never does.
    public static let trials: Bool = {
        #if DEBUG
        true
        #else
        false
        #endif
    }()

    /// What the owner types. `https://` may be missing, and one `/` may be at the end.
    public init?(typed: String, trials: Bool = Self.trials) {
        var t = typed.trimmingCharacters(in: .whitespacesAndNewlines)
        if !t.contains("://") { t = "https://" + t }
        if t.hasSuffix("/") { t.removeLast() }
        self.init(exactly: t, trials: trials)
    }

    /// Only a scheme, a host with a dot in it, and perhaps a port. Nothing else is let through.
    init?(exactly text: String, trials: Bool) {
        guard let m = text.lowercased().wholeMatch(of: #/(https?)://([a-z0-9.-]+)(?::([0-9]{1,5}))?/#) else { return nil }
        let scheme = m.1, host = String(m.2), parts = host.split(separator: ".", omittingEmptySubsequences: false)
        guard host.utf8.count <= 253, parts.count >= 2, parts.allSatisfy({ 1...63 ~= $0.count && !$0.hasPrefix("-") && !$0.hasSuffix("-") }) else { return nil }
        if scheme == "http" { guard trials, host == "127.0.0.1" || host == "10.0.2.2" else { return nil } }
        var end = ""
        if let given = m.3 {
            guard let port = Int(given), 1...65535 ~= port else { return nil }
            if port != (scheme == "https" ? 443 : 80) { end = ":\(port)" }
        }
        self.text = "\(scheme)://\(host)\(end)"
    }
}

public enum MailboxPassword {
    public enum Problem: Error, Equatable, Sendable { case short, strange, long }

    /// It travels in a header, so only plain characters work. Spaces around it are cut off.
    public static func read(_ typed: String) -> Result<String, Problem> {
        let t = typed.trimmingCharacters(in: .whitespacesAndNewlines)
        guard t.unicodeScalars.allSatisfy({ 32...126 ~= $0.value }) else { return .failure(.strange) }
        return t.utf8.count < 16 ? .failure(.short) : t.utf8.count > 200 ? .failure(.long) : .success(t)
    }
}

/// Lets a phone send photos to one frame through its owner's mailbox. **It is a key.** It lives
/// in the Keychain and never goes into a log, a file or an address.
public struct Invite: Hashable, Sendable, CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public let mailbox: MailboxAddress
    let box: String, token: String, key: String
    /// How the frame was turned when the invite was made.
    public let hangs: FrameWay

    // So that nobody prints the key by mistake.
    public var description: String { "Invite for \(mailbox.name)" }
    public var debugDescription: String { description }
    public var customMirror: Mirror { Mirror(self, children: []) }

    /// `https://<mailbox>/#b=…&t=…&k=…&d=1280x800`, or `photoframe://join#u=<mailbox>&b=…`.
    public init?(_ link: String, trials: Bool = MailboxAddress.trials) {
        let text = link.trimmingCharacters(in: .whitespacesAndNewlines)
        guard let mark = text.firstIndex(of: "#") else { return nil }
        var front = String(text[..<mark]), fields: [Substring: Substring] = [:]
        for part in text[text.index(after: mark)...].split(separator: "&", omittingEmptySubsequences: false) {
            let name = part.prefix { $0 != "=" }
            guard fields.updateValue(part.dropFirst(name.count + 1), forKey: name) == nil else { return nil }
        }
        if front.lowercased().wholeMatch(of: #/photoframe://join/?/#) != nil {
            guard let u = fields["u"].flatMap({ String($0).removingPercentEncoding }), !u.isEmpty else { return nil }
            front = u.contains("://") ? u : "https://" + u
        } else if front.hasSuffix("/") {
            front.removeLast()
        }
        guard let mailbox = MailboxAddress(exactly: front, trials: trials),
              let b = fields["b"], b.wholeMatch(of: #/[A-Za-z0-9_-]{22,100}/#) != nil,
              let t = fields["t"], t.wholeMatch(of: #/[A-Za-z0-9_-]{22,128}/#) != nil,
              let k = fields["k"], k.wholeMatch(of: #/[A-Za-z0-9_-]{43}/#) != nil, Data(base64url: String(k))?.count == 32
        else { return nil }
        self.mailbox = mailbox
        box = String(b)
        token = String(t)
        key = String(k)
        if let d = fields["d"]?.wholeMatch(of: #/([0-9]{1,5})x([0-9]{1,5})/#), let w = Int(d.1), let h = Int(d.2), w < h { hangs = .portrait } else { hangs = .landscape }
    }

    /// The link to share, and to keep in the Keychain.
    public var link: String { "\(mailbox.text)/#b=\(box)&t=\(token)&k=\(key)&d=\(hangs == .portrait ? "800x1280" : "1280x800")" }

    /// Whether both lead to the same frame. Only the token and the key differ after a new invite.
    public func sameFrame(as other: Invite) -> Bool { mailbox == other.mailbox && box == other.box }
}

extension Data {
    /// Without `=` at the end, as in the interfaces.
    init?(base64url text: String) {
        let t = text.replacing("-", with: "+").replacing("_", with: "/")
        self.init(base64Encoded: t + String(repeating: "=", count: (4 - t.count % 4) % 4))
    }
}
