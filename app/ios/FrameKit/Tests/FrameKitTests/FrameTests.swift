#if os(macOS)
import UniformTypeIdentifiers
import XCTest
@testable import FrameKit

/// Real calls over HTTP to the fake frame.
final class FrameTests: XCTestCase {
    private func expect(_ wanted: FrameError, _ what: () async throws -> Void, line: UInt = #line) async {
        do {
            try await what()
            XCTFail("expected \(wanted)", line: line)
        } catch { XCTAssertEqual(error as? FrameError, wanted, line: line) }
    }

    private func picture(_ size: PixelSize = PixelSize(640, 400), taken: Date? = nil) throws -> OutgoingPicture {
        let url = FileManager.default.temporaryDirectory.appending(path: "\(UUID()).jpg")
        try PictureMaker.jpeg(TestPhoto.image(size), quality: 0.8).write(to: url)
        addTeardownBlock { try? FileManager.default.removeItem(at: url) }
        return OutgoingPicture(file: url, takenAt: taken)
    }

    func testJoining() async throws {
        let frame = try FakeFrame(), client = FrameClient(frame.address)
        await expect(.badToken) { _ = try await client.status() }
        for _ in 0..<4 { await expect(.wrongCode) { _ = try await client.pair(code: "000000", device: "x") } }
        await expect(.codeChanged) { _ = try await client.pair(code: "000000", device: "x") }
        await expect(.wrongCode) { _ = try await client.pair(code: FakeFrame.code, device: "x") }
    }

    func testStatusAndSettings() async throws {
        let frame = try FakeFrame(), client = try await frame.join()
        let s = try await client.status()
        XCTAssertEqual(s.card.condition, .ok)
        XCTAssertEqual(s.display.screen, Screen())
        XCTAssertEqual(s.display.hangs, .landscape)
        XCTAssertEqual(s.card.totalBytes, 32_000_000_000)

        let old = try await client.settings()
        var new = old
        new.name = "Wohnzimmer Ü"
        new.hangs = .portrait
        new.slideshow = .init(seconds: 60, order: .inOrder)
        new.schedule = .init(enabled: true, on: "08:30", off: "21:15")
        new.timeZone = "Europe/Madrid"
        new.brightness = 35
        let answer = try await client.change(old, to: new)
        XCTAssertEqual(answer, new)
        let after = try await client.status()
        XCTAssertEqual(after.display.hangs, .portrait)
        XCTAssertEqual(after.name, "Wohnzimmer Ü")

        var wrong = new
        wrong.slideshow.seconds = 1
        await expect(.badRequest) { _ = try await client.change(new, to: wrong) }
        try await frame.set(["cardState": "wrong_format"])
        let broken = try await client.status()
        XCTAssertEqual(broken.card.condition, .wrongFormat)
    }

    func testTurningTheFrame() async throws {
        struct State: Decodable { var hangs: FrameWay, log: [String] }
        let frame = try FakeFrame(), client = try await frame.join(), before = try await client.settings()
        func state() async throws -> State {
            try JSONDecoder().decode(State.self, from: try await URLSession.shared.data(from: frame.address.base!.appending(path: "fake/state")).0)
        }
        let answer = try await client.turn(.portrait)
        var wanted = before
        wanted.hangs = .portrait
        XCTAssertEqual(answer, wanted)
        let after = try await state()
        XCTAssertEqual(after.hangs, .portrait)
        XCTAssertTrue(after.log.last!.hasSuffix("Settings changed: {\"hangs\": \"portrait\"}"), "nothing else is sent: \(after.log.last!)")
        let status = try await client.status()
        XCTAssertEqual(status.display, .init(width: 1280, height: 800, hangs: .portrait), "only hangs changes")

        try await frame.set(["offline": true])
        await expect(.noAnswer) { _ = try await client.turn(.landscape) }
        let same = try await state()
        XCTAssertEqual(same.hangs, .portrait)
    }

    /// The frame has a list of time zones, and a phone may have a newer one.
    func testTimeZoneTheFrameDoesNotKnow() async throws {
        let frame = try FakeFrame(), client = try await frame.join()
        let old = try await client.settings()
        var new = old
        new.schedule.enabled = true
        let kept = try await client.change(old, to: new, zone: "Mars/Olympus_Mons")
        XCTAssertFalse(kept.zoneKnown)
        XCTAssertEqual(kept.settings, new, "the hours are saved, the time zone stays")
        new.schedule.on = "06:30"
        let changed = try await client.change(kept.settings, to: new, zone: "America/Lima")
        XCTAssertTrue(changed.zoneKnown)
        XCTAssertEqual(changed.settings.timeZone, "America/Lima")
        new.slideshow.seconds = 1
        await expect(.badRequest) { _ = try await client.change(changed.settings, to: new, zone: "Europe/Madrid") }
        let after = try await client.settings()
        XCTAssertEqual(after, changed.settings, "another mistake changes nothing")
    }

    func testOnlyChangesAreSent() {
        let a = FrameSettings(name: "A", hangs: .landscape, slideshow: .init(seconds: 30, order: .shuffled),
                              schedule: .init(enabled: false, on: "07:00", off: "22:00"), timeZone: "UTC", brightness: 80)
        var b = a
        XCTAssertTrue(b.changes(from: a).isEmpty)
        b.slideshow.order = .inOrder
        XCTAssertEqual(b.changes(from: a) as NSDictionary, ["slideshow": ["order": "in_order"]])
    }

    func testPhotosGoThereAndComeBack() async throws {
        let frame = try FakeFrame(), client = try await frame.join()
        let taken = Date(timeIntervalSince1970: 1_780_000_000), p = try picture(taken: taken)
        let parts = Parts()
        let saved = try await client.send(p) { parts.add($0) }
        XCTAssertFalse(saved.duplicate)
        XCTAssertEqual(parts.last, 1)
        let again = try await client.send(p) { _ in }
        XCTAssertEqual(again, .init(id: saved.id, duplicate: true))
        for i in 1...4 { _ = try await client.send(picture(PixelSize(640 + i * 8, 400))) { _ in } }

        var seen: [FramePhoto] = [], after: String?
        repeat {
            let page = try await client.photos(after: after, limit: 2)
            seen += page.photos
            after = page.next
        } while after != nil
        XCTAssertEqual(Set(seen.map(\.id)).count, 5)
        let first = try XCTUnwrap(seen.first { $0.id == saved.id })
        XCTAssertEqual([first.width, first.height], [640, 400])
        XCTAssertEqual(first.takenAt, taken)
        XCTAssertNotNil(first.receivedAt)

        let whole = try await client.picture(saved.id, small: false)
        XCTAssertEqual(whole, try Data(contentsOf: p.file))
        let small = try await client.picture(saved.id, small: true)
        XCTAssertLessThanOrEqual(try XCTUnwrap(JPEGInfo(small)).size.longest, 320)

        try await client.delete(saved.id)
        try await client.delete(saved.id) // gone already is fine
        await expect(.notFound) { _ = try await client.picture(saved.id, small: true) }
        XCTAssertEqual(frame.files.count, 4)
    }

    func testTrouble() async throws {
        let frame = try FakeFrame(), client = try await frame.join(), p = try picture()
        try await frame.set(["freeBytes": 1000])
        await expect(.cardFull) { _ = try await client.send(p) { _ in } }
        try await frame.set(["freeBytes": NSNull(), "cardState": "missing"])
        await expect(.cardMissing) { _ = try await client.send(p) { _ in } }
        try await frame.set(["cardState": "ok", "offline": true])
        await expect(.noAnswer) { _ = try await client.status() }
        try await frame.set(["offline": false])
        let text = FileManager.default.temporaryDirectory.appending(path: "\(UUID()).jpg")
        try Data("not a photo".utf8).write(to: text)
        defer { try? FileManager.default.removeItem(at: text) }
        await expect(.notShowable) { _ = try await client.send(.init(file: text, takenAt: nil)) { _ in } }
        try await frame.set(["forgetPhones": true])
        await expect(.badToken) { _ = try await client.status() }
    }

    /// The whole way: pick, edit, send, with a dropped photo, a lost answer, a frame that was
    /// off and a phone that was forgotten.
    @MainActor func testTheWaitingListAgainstTheFrame() async throws {
        let frame = try FakeFrame(), folder = FileManager.default.temporaryDirectory.appending(path: "queue-\(UUID())")
        defer { try? FileManager.default.removeItem(at: folder) }
        let connection = Connection(try await frame.join())
        let q = SendQueue(store: try QueueStore(folder: folder), routes: [HomeRoute { await connection.client }],
                          sleep: { _ in try? await Task.sleep(for: .milliseconds(20)) })
        for type in [UTType.heic, .jpeg, .png] {
            let url = TestPhoto.file(PixelSize(1200, 900), rotation: 6, type: type)
            defer { try? FileManager.default.removeItem(at: url) }
            try await q.add(url, way: .landscape)
        }
        try await frame.set(["dropNext": 1, "loseAnswer": 1])
        q.sendChosen(fullSize: false)
        try await until("all there") { q.waiting.isEmpty }
        XCTAssertEqual(q.sent.map(\.state), [.done, .done, .done])
        XCTAssertEqual(frame.files.count, 3, "the photo whose answer was lost is kept once")

        try await frame.set(["offline": true])
        let last = TestPhoto.file(PixelSize(3000, 2000))
        defer { try? FileManager.default.removeItem(at: last) }
        try await q.add(last, way: .landscape)
        q.sendChosen(fullSize: true)
        try await until("out of reach") { q.outOfReach }
        try await frame.set(["offline": false, "forgetPhones": true])
        try await until("asks to join") { q.needsJoin }
        XCTAssertEqual(q.waiting.count, 1)
        await connection.set(try await frame.join())
        q.wake()
        try await until("there") { q.waiting.isEmpty }
        let sizes = try frame.files.map { try JPEGInfo(Data(contentsOf: $0))!.size.longest }
        XCTAssertEqual(sizes.max(), 2992, "full size is not shrunk")
    }

    @MainActor private func until(_ what: String, _ done: () -> Bool) async throws {
        for _ in 0..<2000 {
            if done() { return }
            try await Task.sleep(for: .milliseconds(5))
        }
        XCTFail("never happened: \(what)")
    }

    func testOnlyAddressesAtHome() {
        for good in ["photoframe.local", "127.0.0.1:8080", "192.168.1.20", "http://10.0.0.5:8080/", "172.20.1.1", "[fe80::1]", "[fd00::2]:8080", " Photoframe.local. "] {
            XCTAssertNotNil(FrameAddress(typed: good), good)
        }
        for bad in ["example.com", "8.8.8.8", "172.32.0.1", "https://photoframe.local", "", ".local", "192.168.1", "127.0.0.1.example.com",
                    "http://me@192.168.1.2", "[2001:db8::1]", "192.168.1.1:99999", "photoframe.local.example.com",
                    "010.0.0.1", "+10.0.0.1", "example.com%2F.local", "a..local"] {
            XCTAssertNil(FrameAddress(typed: bad), bad)
        }
        XCTAssertEqual(FrameAddress(typed: "192.168.1.20:8080")?.description, "192.168.1.20:8080")
        XCTAssertEqual(FrameAddress(typed: "http://PhotoFrame.local/")?.description, "photoframe.local")
    }
}

/// The code on the frame's screen, up to the moment the phone has joined.
final class ScanTests: XCTestCase {
    func testSharedExamples() {
        let links = sharedFile(SharedLinks.self, "links.json")
        XCTAssertGreaterThan(links.good.count, 10)
        XCTAssertGreaterThan(links.bad.count, 20)
        for g in links.good {
            let c = ScannedCode(g.link)
            XCTAssertEqual(c?.address, FrameAddress(host: g.host, port: g.port), g.link)
            XCTAssertEqual(c?.address.host, g.host, g.link)
            XCTAssertEqual(c?.digits, g.code, g.link)
        }
        for b in links.bad { XCTAssertNil(ScannedCode(b.link), "\(b.link): \(b.why)") }
    }

    func testMoreStrangeCodes() {
        for bad in ["http://010.0.0.1/#c=123456", "http://localhost/#c=123456", "http://[fe80::1]/#c=123456", "http://example.com%2F.local/#c=123456",
                    "http://photoframe.local/#c=１２３４５６", "http://photoframe.local/#c=123456&x=1", "http://photoframe.local/?#c=123456",
                    "http://photoframe.local/#c=123456\n", " http://photoframe.local/#c=123456", "http://@photoframe.local/#c=123456"] {
            XCTAssertNil(ScannedCode(bad), bad)
        }
    }

    /// The fake frame says what its code holds, so this is the whole way without a camera.
    func testJoinsWithTheCodeOfTheFrame() async throws {
        struct State: Decodable { var link: String }
        let frame = try FakeFrame()
        let (data, _) = try await URLSession.shared.data(from: frame.address.base!.appending(path: "fake/state"))
        let code = try XCTUnwrap(ScannedCode(try JSONDecoder().decode(State.self, from: data).link))
        XCTAssertEqual(code.address, frame.address)
        let token = try await FrameClient(code.address).pair(code: code.digits, device: "Test").token
        _ = try await FrameClient(code.address, token: token).status()
    }
}

private actor Connection {
    private(set) var client: FrameClient
    init(_ c: FrameClient) { client = c }
    func set(_ c: FrameClient) { client = c }
}

private final class Parts: @unchecked Sendable {
    private let lock = NSLock()
    private var list: [Double] = []
    func add(_ x: Double) { lock.withLock { list.append(x) } }
    var last: Double? { lock.withLock { list.last } }
}
#endif
