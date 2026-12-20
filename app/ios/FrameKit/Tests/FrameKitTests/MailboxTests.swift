#if os(macOS)
import CoreImage
import CryptoKit
import XCTest
@testable import FrameKit

/// Reading addresses, passwords and invites, and sealing, against the shared examples.
final class InviteTests: XCTestCase {
    private let shared = sharedFile(SharedInvites.self, "invites.json")

    func testAddresses() {
        XCTAssertGreaterThan(shared.addresses.good.count, 5)
        XCTAssertGreaterThan(shared.addresses.bad.count, 10)
        for g in shared.addresses.good {
            XCTAssertEqual(MailboxAddress(typed: g.typed, trials: true)?.text, g.url, g.typed)
            XCTAssertEqual(MailboxAddress(typed: g.typed, trials: false)?.text, g.debugOnly == true ? nil : g.url, "normal build: \(g.typed)")
        }
        for b in shared.addresses.bad { XCTAssertNil(MailboxAddress(typed: b.typed, trials: true), "\(b.typed): \(b.why)") }
    }

    func testPasswords() {
        for g in shared.passwords.good { XCTAssertEqual(try? MailboxPassword.read(g.typed).get(), g.password, g.typed) }
        for b in shared.passwords.bad { XCTAssertNil(try? MailboxPassword.read(b.typed).get(), "\(b.typed): \(b.why)") }
        XCTAssertEqual(MailboxPassword.read("contraseña"), .failure(.strange), "said first, because more letters would not help")
        XCTAssertEqual(MailboxPassword.read("short"), .failure(.short))
    }

    func testInvites() {
        XCTAssertGreaterThan(shared.invites.good.count, 10)
        XCTAssertGreaterThan(shared.invites.bad.count, 20)
        for g in shared.invites.good {
            let i = Invite(g.link, trials: true)
            XCTAssertEqual(i?.mailbox.text, g.mailbox, g.link)
            XCTAssertEqual(i?.box, g.box, g.link)
            XCTAssertEqual(i?.token, g.token, g.link)
            XCTAssertEqual(i?.key, g.key, g.link)
            XCTAssertEqual(i?.hangs, g.hangs, g.link)
            XCTAssertEqual(Invite(g.link, trials: false) == nil, g.debugOnly == true, "normal build: \(g.link)")
            // What goes into the Keychain comes out the same.
            XCTAssertEqual(i.flatMap { Invite($0.link, trials: true) }, i)
        }
        for b in shared.invites.bad { XCTAssertNil(Invite(b.link, trials: true), "\(b.link): \(b.why)") }
    }

    func testTheKeyIsNeverPrinted() throws {
        let good = shared.invites.good[0], i = try XCTUnwrap(Invite(good.link))
        var dumped = ""
        dump(i, to: &dumped)
        for text in ["\(i)", String(reflecting: i), String(describing: Optional(i)), dumped] {
            XCTAssertFalse(text.contains(good.key) || text.contains(good.token) || text.contains(good.box), text)
        }
    }

    func testSealingByteForByte() throws {
        let examples = projectFile(SealedExamples.self, "docs/test-vectors/envelope.json")
        let photo = try XCTUnwrap(Data(base64url: examples.photo)), good = examples.cases.filter { $0.expect == "ok" }
        XCTAssertEqual(good.count, 9)
        for c in good {
            let key = try XCTUnwrap(c.key.flatMap { Data(base64url: $0) }), iv = try XCTUnwrap(c.iv.flatMap { Data(base64url: $0) })
            let sealed = try Envelope.seal(json: Data(XCTUnwrap(c.json).utf8), photo: photo, key: SymmetricKey(data: key), iv: AES.GCM.Nonce(data: iv))
            XCTAssertEqual(FrameClient.base64url(sealed), c.item, c.name)
        }
    }

    /// The code to scan holds the invite, read back by somebody else's reader.
    func testTheCodeToScan() throws {
        let link = shared.invites.good[0].link, small = try XCTUnwrap(CodeImage.make(link)), size = PixelSize(small.width * 8 + 80, small.height * 8 + 80)
        let c = try PictureMaker.canvas(size)
        c.setFillColor(CGColor(gray: 1, alpha: 1))
        c.fill(CGRect(x: 0, y: 0, width: size.width, height: size.height))
        c.interpolationQuality = .none
        c.draw(small, in: CGRect(x: 40, y: 40, width: small.width * 8, height: small.height * 8))
        let reader = CIDetector(ofType: CIDetectorTypeQRCode, context: nil), found = reader?.features(in: CIImage(cgImage: c.makeImage()!)) ?? []
        XCTAssertEqual(found.compactMap { ($0 as? CIQRCodeFeature)?.messageString }, [link])
    }

    func testEverySealIsNew() throws {
        let key = SymmetricKey(size: .bits256), all = try (0..<50).map { _ in try Envelope.seal(json: Data("{}".utf8), photo: Data([1]), key: key) }
        XCTAssertEqual(Set(all.map { $0[1..<13] }).count, 50)
        XCTAssertEqual(try Envelope.fields(takenAt: nil), Data("{}".utf8))
    }
}

/// Real calls to the fake frame and the fake mailbox.
final class MailboxTests: XCTestCase {
    /// The invite of one phone, as the app keeps it.
    private actor Pocket {
        var invite: Invite?, refused = false
        init(_ i: Invite?) { invite = i }
        func take(_ i: Invite?) { invite = i; refused = false }
        func refuse() { refused = true }
        var good: Invite? { refused ? nil : invite }
    }

    private nonisolated static func route(_ pocket: Pocket) -> MailboxRoute {
        MailboxRoute(version: "1.0", invite: { await pocket.good }, refused: { _ in await pocket.refuse() })
    }

    private nonisolated static func connect(_ frame: FakeFrame) async throws -> (client: FrameClient, pocket: Pocket) {
        let client = try await frame.join()
        let info = try await client.connect(MailboxAddress(typed: frame.mailbox!.absoluteString)!, password: FakeFrame.password)
        return (client, Pocket(try XCTUnwrap(info.invite.flatMap { Invite($0) })))
    }

    private func picture(_ size: PixelSize = PixelSize(640, 400)) throws -> OutgoingPicture {
        let url = FileManager.default.temporaryDirectory.appending(path: "\(UUID()).jpg")
        try PictureMaker.jpeg(TestPhoto.image(size), quality: 0.8).write(to: url)
        addTeardownBlock { try? FileManager.default.removeItem(at: url) }
        return OutgoingPicture(file: url, takenAt: Date(timeIntervalSince1970: 1_790_000_000))
    }

    private func expect<E: Error & Equatable>(_ wanted: E, _ what: () async throws -> Void, line: UInt = #line) async {
        do {
            try await what()
            XCTFail("expected \(wanted)", line: line)
        } catch { XCTAssertEqual(error as? E, wanted, line: line) }
    }

    func testTheOwnerSetsItUp() async throws {
        let frame = try FakeFrame(mailbox: true), client = try await frame.join(), address = MailboxAddress(typed: frame.mailbox!.absoluteString)!
        var info = try await client.mailbox()
        XCTAssertEqual(info, MailboxInfo(state: .off))
        await expect(FrameError.mailboxPassword) { _ = try await client.connect(address, password: "this is not the one") }
        await expect(FrameError.mailboxUnreachable) { _ = try await client.connect(MailboxAddress(typed: "http://127.0.0.1:1")!, password: FakeFrame.password) }
        var status = try await client.status()
        XCTAssertEqual(status.mailbox?.state, .off)
        info = try await client.connect(address, password: FakeFrame.password)
        XCTAssertEqual(info.state, .ok)
        XCTAssertEqual(info.url, address.text)
        // The frame looks for the first time after its answer, so a time may be missing here.
        try await frame.collect()
        info = try await client.mailbox()
        XCTAssertNotNil(info.lastCheck)
        let first = try XCTUnwrap(Invite(info.invite!))
        status = try await client.status()
        XCTAssertEqual(status.mailbox?.state, .ok)

        // A new invite. If the mailbox does not answer, nothing at all changes.
        try await frame.setMailbox(["offline": true])
        await expect(FrameError.mailboxUnreachable) { _ = try await client.resetInvite() }
        _ = try await client.status()
        try await frame.setMailbox(["offline": false])
        let other = try await frame.join(), token = try await client.resetInvite()
        await expect(FrameError.badToken) { _ = try await other.status() }
        let now = FrameClient(frame.address, token: token), text = try await now.mailbox().invite, second = try XCTUnwrap(Invite(text!))
        XCTAssertTrue(first.sameFrame(as: second))
        XCTAssertNotEqual(first, second)

        try await now.disconnectMailbox()
        info = try await now.mailbox()
        XCTAssertEqual(info.state, .off)
        let problems = try await frame.problems()
        XCTAssertEqual(problems, [])
    }

    func testAnswersOfTheMailbox() async throws {
        let frame = try FakeFrame(mailbox: true), (client, pocket) = try await Self.connect(frame), r = Self.route(pocket), p = try picture()
        func reach() async -> Reach { await r.reach() }
        var now = await reach()
        XCTAssertEqual(now, .ready)
        // The sign-in page of a hotel answers 200, and is not the mailbox.
        for trouble in [["wifiLogin": true], ["offline": true], ["busy": 1], ["dropNext": 1], ["loseAnswer": 1]] as [[String: Any]] {
            try await frame.setMailbox(trouble)
            await expect(SendError.later) { try await r.send(p) { _ in } }
            try await frame.setMailbox(["wifiLogin": false, "offline": false])
        }
        try await frame.setMailbox(["full": true])
        await expect(SendError.full) { try await r.send(p) { _ in } }
        try await frame.setMailbox(["full": false])
        try await r.send(p) { _ in }
        // Two copies, because one answer was lost. The frame keeps one.
        var waiting = try await frame.state(of: frame.mailbox!).waiting
        XCTAssertEqual(waiting, 2)
        try await frame.collect()
        waiting = try await frame.state(of: frame.mailbox!).waiting
        XCTAssertEqual(waiting, 0)
        XCTAssertEqual(try frame.files.map { try Data(contentsOf: $0) }, [try Data(contentsOf: p.file)], "the same bytes as at home")
        let photo = try await client.photos().photos.first
        XCTAssertEqual(photo?.takenAt, p.takenAt)

        _ = try await client.resetInvite()
        await expect(SendError.refused) { try await r.send(p) { _ in } }
        now = await reach()
        XCTAssertEqual(now, .none, "not tried again with this invite")
        let problems = try await frame.problems()
        XCTAssertEqual(problems, [])
    }

    /// The waiting list with both ways: home, away, back home, a lost answer, a hotel, an
    /// invite that was reset, and full size that waits.
    @MainActor func testHomeAwayAndBack() async throws {
        let frame = try FakeFrame(mailbox: true), (client, pocket) = try await Self.connect(frame), connection = Connection(client)
        let folder = FileManager.default.temporaryDirectory.appending(path: "queue-\(UUID())")
        defer { try? FileManager.default.removeItem(at: folder) }
        let q = SendQueue(store: try QueueStore(folder: folder), routes: [HomeRoute { .at(await connection.client) }, Self.route(pocket)],
                          sleep: { _ in try? await Task.sleep(for: .milliseconds(20)) })
        func add(_ width: Int, fullSize: Bool = false) async throws -> UUID {
            let url = TestPhoto.file(PixelSize(width, 900))
            defer { try? FileManager.default.removeItem(at: url) }
            let id = try await q.add(url, way: .landscape)
            q.sendChosen(fullSize: fullSize)
            return id
        }
        let a = try await add(1000)
        try await until("home") { q[a]?.state == .done }

        try await frame.set(["offline": true])
        try await frame.setMailbox(["loseAnswer": 1])
        let b = try await add(1010), c = try await add(1020)
        try await until("away") { q[b]?.state == .onItsWay && q[c]?.state == .onItsWay }

        try await frame.setMailbox(["wifiLogin": true])
        let d = try await add(1030)
        try await until("hotel") { q.outOfReach }
        XCTAssertEqual(q[d]?.state, .waiting, "the hotel's page is not the mailbox")
        try await frame.setMailbox(["wifiLogin": false])
        try await until("signed in") { q[d]?.state == .onItsWay }

        let large = try await add(3200, fullSize: true), small = try await add(1040)
        try await until("the small one went") { q[small]?.state == .onItsWay }
        XCTAssertEqual(q[large]?.state, .waiting)

        try await frame.set(["offline": false])
        q.wake() // the app does this when the frame answers again
        try await until("home again") { q[large]?.state == .done }
        try await frame.collect()
        XCTAssertEqual(frame.files.count, 6, "one copy of each, also of the one whose answer was lost")
        let widest = try frame.files.map { try JPEGInfo(Data(contentsOf: $0))!.size.longest }.max()
        XCTAssertEqual(widest, 3200, "full size is not shrunk")

        // Somebody asks for a new invite. This phone is away and knows only the old one.
        let token = try await client.resetInvite()
        try await frame.set(["offline": true])
        let e = try await add(1050)
        try await until("refused") { await pocket.refused }
        try await until("waits") { q.outOfReach }
        XCTAssertEqual(q[e]?.state, .waiting, "the photo is kept")
        let again = FrameClient(frame.address, token: token)
        try await frame.set(["offline": false])
        let invite = try await again.mailbox().invite
        try await frame.set(["offline": true])
        await pocket.take(Invite(invite!))
        q.wake()
        try await until("with the new invite") { q[e]?.state == .onItsWay }
        try await frame.collect()
        XCTAssertEqual(frame.files.count, 7)
        let problems = try await frame.problems()
        XCTAssertEqual(problems, [])
    }

    @MainActor private func until(_ what: String, _ done: () async -> Bool) async throws {
        for _ in 0..<2000 {
            if await done() { return }
            try await Task.sleep(for: .milliseconds(5))
        }
        XCTFail("never happened: \(what)")
    }
}
#endif
