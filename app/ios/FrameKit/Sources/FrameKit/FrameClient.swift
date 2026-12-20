import Foundation

// The fields of docs/home-api.md. Nothing here is made up.

public struct FrameName: Codable, Equatable, Sendable {
    public var id: String
    public var name: String
}

public struct FrameStatus: Decodable, Equatable, Sendable {
    public struct Card: Decodable, Equatable, Sendable {
        public enum State: String, Sendable {
            case ok, missing, wrongFormat = "wrong_format", unreadable, waitingForButton = "waiting_for_button", erasing
        }
        private var state: String
        /// An unknown one counts as a card we cannot read.
        public var condition: State { State(rawValue: state) ?? .unreadable }
        public var totalBytes: Int64
        public var freeBytes: Int64
        public var photos: Int
    }
    public struct Skipped: Decodable, Equatable, Sendable {
        public var why: String
        public var count: Int
    }
    public struct Display: Decodable, Equatable, Sendable {
        public var width: Int
        public var height: Int
        public var hangs: FrameWay
        public var screen: Screen { Screen(width: width, height: height) }
    }
    public struct Mailbox: Decodable, Equatable, Sendable { public var state: MailboxInfo.State }
    public var id: String
    public var name: String
    public var version: String?
    public var card: Card
    public var skipped: [Skipped]?
    public var display: Display
    /// Missing on a frame with older software.
    public var mailbox: Mailbox?
}

/// How the frame and the owner's mailbox get on.
public struct MailboxInfo: Decodable, Equatable, Sendable {
    public enum State: String, Decodable, Sendable {
        case off, ok, unreachable, wrongPassword = "wrong_password"
        /// A word we do not know comes from a newer frame. It has a mailbox, and it is not well.
        public init(from decoder: any Decoder) throws {
            self = try State(rawValue: decoder.singleValueContainer().decode(String.self)) ?? .unreachable
        }
    }
    public var state: State
    public var url: String?
    public var lastCheck: Date?
    /// The link to share, as the frame made it.
    public var invite: String?

    public init(state: State) { self.state = state }
}

public struct FramePhoto: Decodable, Identifiable, Equatable, Sendable {
    public var id: String
    public var name: String
    public var album: String?
    public var width: Int
    public var height: Int
    public var bytes: Int64?
    public var receivedAt: Date?
    public var takenAt: Date?
    public var caption: String?
    public var sender: String?
}

public struct FramePhotoPage: Decodable, Sendable {
    public var photos: [FramePhoto]
    public var next: String?
}

public struct FrameSettings: Codable, Equatable, Sendable {
    public enum Order: String, Codable, Sendable { case shuffled, inOrder = "in_order" }
    public struct Slideshow: Codable, Equatable, Sendable {
        public var seconds: Int
        public var order: Order
    }
    public struct Schedule: Codable, Equatable, Sendable {
        public var enabled: Bool
        public var on: String
        public var off: String
    }
    public var name: String
    public var hangs: FrameWay
    public var slideshow: Slideshow
    public var schedule: Schedule
    public var timeZone: String
    public var brightness: Int

    /// Only what differs, because the frame leaves the rest alone. Another phone may have
    /// changed something else in the meantime.
    func changes(from old: FrameSettings) -> [String: Any] {
        var c: [String: Any] = [:]
        if name != old.name { c["name"] = name }
        if hangs != old.hangs { c["hangs"] = hangs.rawValue }
        if timeZone != old.timeZone { c["timeZone"] = timeZone }
        if brightness != old.brightness { c["brightness"] = brightness }
        var show: [String: Any] = [:]
        if slideshow.seconds != old.slideshow.seconds { show["seconds"] = slideshow.seconds }
        if slideshow.order != old.slideshow.order { show["order"] = slideshow.order.rawValue }
        if !show.isEmpty { c["slideshow"] = show }
        var plan: [String: Any] = [:]
        if schedule.enabled != old.schedule.enabled { plan["enabled"] = schedule.enabled }
        if schedule.on != old.schedule.on { plan["on"] = schedule.on }
        if schedule.off != old.schedule.off { plan["off"] = schedule.off }
        if !plan.isEmpty { c["schedule"] = plan }
        return c
    }
}

public enum FrameError: Error, Equatable, Sendable {
    case noAnswer
    case badToken, wrongCode, codeChanged, notFound, cardFull, cardMissing, tooLarge, notShowable, badRequest
    case mailboxUnreachable, mailboxPassword
    /// Any other answer. Waiting may fix it.
    case other(Int)

    init(status: Int, code: String?) {
        self = switch code {
        case "bad_token": .badToken
        case "wrong_code": .wrongCode
        case "code_changed": .codeChanged
        case "not_found": .notFound
        case "card_full": .cardFull
        case "card_missing": .cardMissing
        case "too_large": .tooLarge
        case "not_showable": .notShowable
        case "bad_request": .badRequest
        case "mailbox_unreachable": .mailboxUnreachable
        case "mailbox_password": .mailboxPassword
        default: .other(status)
        }
    }
}

/// Talks to one frame over the home network.
public struct FrameClient: Sendable {
    public let address: FrameAddress
    let token: String?

    public init(_ address: FrameAddress, token: String? = nil) {
        self.address = address
        self.token = token
    }

    private static let session: URLSession = {
        let c = URLSessionConfiguration.ephemeral
        c.timeoutIntervalForRequest = 15 // without a single byte, not for the whole call
        c.waitsForConnectivity = false
        c.allowsCellularAccess = false
        c.urlCache = nil
        c.httpCookieStorage = nil
        c.httpMaximumConnectionsPerHost = 4 // the frame is a small computer
        return URLSession(configuration: c)
    }()

    // MARK: Calls

    public struct Joined: Decodable, Sendable {
        public var token: String
        public var frame: FrameName
    }

    public func pair(code: String, device: String) async throws -> Joined {
        try decode(await call("POST", "pair", json: ["code": code, "device": device]))
    }

    public func status() async throws -> FrameStatus { try decode(await call("GET", "status", patience: 5)) }

    public func photos(after: String? = nil, limit: Int = 100) async throws -> FramePhotoPage {
        var query = [URLQueryItem(name: "limit", value: String(limit))]
        if let after { query.append(URLQueryItem(name: "after", value: after)) }
        return try decode(await call("GET", "photos", query: query))
    }

    public func picture(_ id: String, small: Bool) async throws -> Data {
        try await call("GET", "photos/" + Self.safe(id), query: small ? [URLQueryItem(name: "size", value: "thumb")] : [])
    }

    /// A photo that is gone already counts as deleted.
    public func delete(_ id: String) async throws {
        do { _ = try await call("DELETE", "photos/" + Self.safe(id)) } catch FrameError.notFound {}
    }

    public func settings() async throws -> FrameSettings { try decode(await call("GET", "settings")) }

    public func change(_ old: FrameSettings, to new: FrameSettings) async throws -> FrameSettings {
        let c = new.changes(from: old)
        return c.isEmpty ? old : try decode(await call("PUT", "settings", json: c))
    }

    /// Turns the picture on the frame, and changes nothing else.
    public func turn(_ way: FrameWay) async throws -> FrameSettings {
        try decode(await call("PUT", "settings", json: ["hangs": way.rawValue], patience: 8))
    }

    /// Also changes the time zone to the one of this phone. A frame that does not know its
    /// name keeps the old one and gets the rest, and `zoneKnown` says so.
    public func change(_ old: FrameSettings, to new: FrameSettings, zone: String) async throws -> (settings: FrameSettings, zoneKnown: Bool) {
        var all = new
        all.timeZone = zone
        do {
            return (try await change(old, to: all), true)
        } catch FrameError.badRequest where zone != old.timeZone {
            all.timeZone = old.timeZone
            return (try await change(old, to: all), false)
        }
    }

    // The mailbox. The frame talks to it while we wait, for up to 25 seconds.

    public func mailbox() async throws -> MailboxInfo { try decode(await call("GET", "mailbox")) }

    public func connect(_ mailbox: MailboxAddress, password: String) async throws -> MailboxInfo {
        try decode(await call("PUT", "mailbox", json: ["url": mailbox.text, "password": password], patience: 30))
    }

    public func disconnectMailbox() async throws { _ = try await call("DELETE", "mailbox", patience: 30) }

    /// Blocks every old invite and every other phone. Gives the new token for this one.
    public func resetInvite() async throws -> String {
        struct Answer: Decodable { var token: String }
        return try decode(await call("POST", "invite/reset", patience: 30), as: Answer.self).token
    }

    public struct Saved: Decodable, Equatable, Sendable {
        public var id: String
        public var duplicate: Bool
    }

    public func send(_ picture: OutgoingPicture, progress: @escaping @Sendable (Double) -> Void) async throws -> Saved {
        var r = try request("POST", "photos", patience: 30)
        r.setValue("image/jpeg", forHTTPHeaderField: "Content-Type")
        if let t = picture.takenAt {
            let meta = try JSONSerialization.data(withJSONObject: ["takenAt": t.formatted(.iso8601)])
            r.setValue(Self.base64url(meta), forHTTPHeaderField: "X-Photo-Meta")
        }
        return try decode(await answer { try await Self.session.upload(for: r, fromFile: picture.file, delegate: UploadWatcher(progress)) })
    }

    // MARK: Inside

    private func request(_ method: String, _ path: String, query: [URLQueryItem] = [], patience: TimeInterval = 15) throws -> URLRequest {
        guard let base = address.base, var parts = URLComponents(url: base, resolvingAgainstBaseURL: false) else { throw FrameError.noAnswer }
        parts.percentEncodedPath = "/api/v1/" + path
        if !query.isEmpty { parts.queryItems = query }
        guard let url = parts.url else { throw FrameError.noAnswer }
        var r = URLRequest(url: url, timeoutInterval: patience)
        r.httpMethod = method
        if let token { r.setValue("Bearer \(token)", forHTTPHeaderField: "Authorization") }
        return r
    }

    private func call(_ method: String, _ path: String, query: [URLQueryItem] = [], json: [String: Any]? = nil, patience: TimeInterval = 15) async throws -> Data {
        var r = try request(method, path, query: query, patience: patience)
        if let json {
            r.httpBody = try JSONSerialization.data(withJSONObject: json)
            r.setValue("application/json", forHTTPHeaderField: "Content-Type")
        }
        let ready = r
        return try await answer { try await Self.session.data(for: ready, delegate: UploadWatcher { _ in }) }
    }

    private func answer(_ ask: () async throws -> (Data, URLResponse)) async throws -> Data {
        let data: Data, response: URLResponse
        do {
            (data, response) = try await ask()
        } catch {
            try Task.checkCancellation()
            throw FrameError.noAnswer
        }
        guard let http = response as? HTTPURLResponse else { throw FrameError.noAnswer }
        if (200..<300).contains(http.statusCode) { return data }
        struct Problem: Decodable { struct Inner: Decodable { var code: String }; var error: Inner }
        throw FrameError(status: http.statusCode, code: try? JSONDecoder().decode(Problem.self, from: data).error.code)
    }

    private func decode<T: Decodable>(_ data: Data, as type: T.Type = T.self) throws -> T {
        let d = JSONDecoder()
        d.dateDecodingStrategy = .custom { decoder in
            // A date we cannot read must not hide the photo.
            (try? Date(decoder.singleValueContainer().decode(String.self), strategy: .iso8601)) ?? .distantPast
        }
        // Something else answered, for example the sign-in page of a hotel.
        do { return try d.decode(T.self, from: data) } catch { throw FrameError.other(200) }
    }

    static func safe(_ id: String) -> String {
        id.addingPercentEncoding(withAllowedCharacters: .alphanumerics.union(CharacterSet(charactersIn: "-._~"))) ?? ""
    }

    static func base64url(_ data: Data) -> String {
        data.base64EncodedString().replacing("+", with: "-").replacing("/", with: "_").replacing("=", with: "")
    }
}

/// Follows an upload, and never carries a token to another address.
final class UploadWatcher: NSObject, URLSessionTaskDelegate {
    private let progress: @Sendable (Double) -> Void
    init(_ progress: @escaping @Sendable (Double) -> Void) { self.progress = progress }

    func urlSession(_ session: URLSession, task: URLSessionTask, didSendBodyData: Int64, totalBytesSent: Int64, totalBytesExpectedToSend: Int64) {
        if totalBytesExpectedToSend > 0 { progress(Double(totalBytesSent) / Double(totalBytesExpectedToSend)) }
    }

    func urlSession(_ session: URLSession, task: URLSessionTask, willPerformHTTPRedirection: HTTPURLResponse, newRequest: URLRequest) async -> URLRequest? { nil }
}

/// Sending at home, straight to the frame.
public struct HomeRoute: SendRoute {
    public let way = SendWay.home

    public enum Frame: Sendable {
        /// This phone has not joined one at home.
        case none
        /// We joined one, but have no token for it any more.
        case forgotten
        /// The phone has no Wi-Fi, so there is no need to ask.
        case away
        case at(FrameClient)
    }
    private let frame: @Sendable () async -> Frame

    public init(frame: @escaping @Sendable () async -> Frame) { self.frame = frame }

    public func reach() async -> Reach {
        let client: FrameClient
        switch await frame() {
        case .none: return .none
        case .forgotten: return .joinAgain
        case .away: return .notNow
        case .at(let c): client = c
        }
        do {
            _ = try await client.status()
            return .ready
        } catch FrameError.badToken {
            return .joinAgain
        } catch {
            return .notNow
        }
    }

    public func send(_ picture: OutgoingPicture, progress: @escaping @Sendable (Double) -> Void) async throws {
        guard case .at(let client) = await frame() else { throw SendError.later }
        do {
            _ = try await client.send(picture, progress: progress)
        } catch let error as FrameError {
            switch error {
            case .badToken: throw SendError.refused
            case .cardFull: throw SendError.stop(.cardFull)
            case .cardMissing: throw SendError.stop(.cardMissing)
            case .tooLarge: throw SendError.stop(.tooLarge)
            case .notShowable, .badRequest: throw SendError.stop(.refused)
            default: throw SendError.later
            }
        }
    }
}
