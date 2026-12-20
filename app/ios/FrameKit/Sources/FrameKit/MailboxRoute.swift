import CryptoKit
import Foundation

/// Section 5 of docs/interfaces.md: what the mailbox gets. It cannot read any of it.
enum Envelope {
    private static let version = Data([1])

    /// - Parameter iv: only tests give one. It must be new for everything that is sealed.
    static func seal(json: Data, photo: Data, key: SymmetricKey, iv: AES.GCM.Nonce = AES.GCM.Nonce()) throws -> Data {
        var inside = Data(capacity: 4 + json.count + photo.count)
        withUnsafeBytes(of: UInt32(json.count).bigEndian) { inside.append(contentsOf: $0) }
        inside.append(json)
        inside.append(photo)
        let box = try AES.GCM.seal(inside, using: key, nonce: iv, authenticating: version)
        return version + Data(iv) + box.ciphertext + box.tag
    }

    /// Empty fields are left out.
    static func fields(takenAt: Date?) throws -> Data {
        try JSONSerialization.data(withJSONObject: takenAt.map { ["takenAt": $0.formatted(.iso8601)] } ?? [String: String]())
    }
}

/// Sending from anywhere, through the owner's mailbox.
public struct MailboxRoute: SendRoute {
    public let way = SendWay.mailbox
    private let invite: @Sendable () async -> Invite?
    private let refused: @Sendable (Invite) async -> Void
    private let agent: String

    /// - Parameters:
    ///   - invite: the one this phone has, or nil when there is none or it was refused
    ///   - refused: the mailbox does not take this one any more
    public init(version: String, invite: @escaping @Sendable () async -> Invite?, refused: @escaping @Sendable (Invite) async -> Void) {
        self.invite = invite
        self.refused = refused
        agent = "SD-Photo-Frame/\(version) (iPhone)"
    }

    private static let session: URLSession = {
        let c = URLSessionConfiguration.ephemeral
        c.timeoutIntervalForRequest = 30 // without a single byte, not for the whole photo
        c.waitsForConnectivity = false
        c.urlCache = nil
        c.httpCookieStorage = nil
        c.httpShouldSetCookies = false
        return URLSession(configuration: c)
    }()

    /// Nothing is asked here. Whether the internet works shows when a photo is sent.
    public func reach() async -> Reach { await invite() == nil ? .none : .ready }

    public func send(_ picture: OutgoingPicture, progress: @escaping @Sendable (Double) -> Void) async throws {
        guard let invite = await invite(), let key = Data(base64url: invite.key) else { throw SendError.later }
        let item = try Envelope.seal(json: Envelope.fields(takenAt: picture.takenAt), photo: Data(contentsOf: picture.file), key: SymmetricKey(data: key))
        var r = URLRequest(url: invite.mailbox.url.appending(path: "v1/box/\(invite.box)/items"), timeoutInterval: 30)
        r.httpMethod = "POST"
        r.setValue("Bearer \(invite.token)", forHTTPHeaderField: "Authorization")
        r.setValue("application/octet-stream", forHTTPHeaderField: "Content-Type")
        r.setValue(agent, forHTTPHeaderField: "User-Agent")
        let data: Data, response: URLResponse
        do {
            (data, response) = try await Self.session.upload(for: r, from: item, delegate: UploadWatcher(progress))
        } catch {
            try Task.checkCancellation()
            throw SendError.later
        }
        struct Taken: Decodable { var id: String }
        switch (response as? HTTPURLResponse)?.statusCode {
        case 201:
            // Anything else that answers, such as the page of a hotel's Wi-Fi, has not taken it.
            guard let taken = try? JSONDecoder().decode(Taken.self, from: data), !taken.id.isEmpty else { throw SendError.later }
        case 401, 404:
            await refused(invite)
            throw SendError.refused
        case 400: throw SendError.stop(.refused)
        case 413: throw SendError.stop(.tooLarge)
        case 507: throw SendError.full
        default: throw SendError.later
        }
    }
}
