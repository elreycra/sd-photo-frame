import XCTest
@testable import FrameKit

/// A frame made of a list of answers.
private actor PretendFrame: SendRoute {
    nonisolated let way: SendWay
    var reachable: [Reach] = []
    var answers: [SendError?] = []
    private(set) var got: [Data] = []
    private(set) var tries = 0
    var hold = false

    init(_ way: SendWay = .home) { self.way = way }
    func plan(reach: [Reach] = [], answers: [SendError?] = []) { reachable = reach; self.answers = answers }
    func holdOn(_ on: Bool) { hold = on }

    func reach() -> Reach {
        tries += 1
        return reachable.isEmpty ? .ready : reachable.removeFirst()
    }

    func send(_ picture: OutgoingPicture, progress: @escaping @Sendable (Double) -> Void) async throws {
        progress(0.5)
        while hold { try await Task.sleep(for: .milliseconds(5)) }
        let data = try Data(contentsOf: picture.file)
        // A lost answer: the frame has it, the phone does not know.
        got.append(data)
        if !answers.isEmpty, let error = answers.removeFirst() { throw error }
        progress(1)
    }
}

/// Does not really wait, and remembers how long it should have.
private final class Waits: @unchecked Sendable {
    private let lock = NSLock()
    private var list: [Duration] = []
    var all: [Duration] { lock.withLock { list } }
    func sleep(_ d: Duration) async {
        lock.withLock { list.append(d) }
        await Task.yield()
    }
}

@MainActor final class QueueTests: XCTestCase {
    private var folder: URL!
    private var files: [URL] = []

    override func setUp() async throws { folder = FileManager.default.temporaryDirectory.appending(path: "queue-\(UUID())") }
    override func tearDown() async throws { for f in files + [folder!] { try? FileManager.default.removeItem(at: f) } }

    private func photo(_ size: PixelSize = PixelSize(800, 600)) -> URL {
        let url = TestPhoto.file(size)
        files.append(url)
        return url
    }

    private func queue(_ routes: [any SendRoute], _ waits: Waits = Waits()) throws -> SendQueue {
        SendQueue(store: try QueueStore(folder: folder), routes: routes, sleep: { await waits.sleep($0) })
    }

    private func until(_ what: String, _ done: () async -> Bool) async {
        for _ in 0..<2000 {
            if await done() { return }
            try? await Task.sleep(for: .milliseconds(5))
        }
        XCTFail("never happened: \(what)")
    }

    func testPickEditSend() async throws {
        let frame = PretendFrame(), q = try queue([frame])
        let a = try await q.add(photo(), way: .landscape), b = try await q.add(photo(PixelSize(600, 800)), way: .landscape)
        XCTAssertEqual(q[a]?.recipe.shape, .fill)
        XCTAssertEqual(q[b]?.recipe.shape, .whole, "a suggestion without opening the editor")
        var r = q[a]!.recipe
        r.light.brightness = 20
        q.edit(a, r)
        XCTAssertTrue(q[a]!.edited)
        XCTAssertFalse(q[b]!.edited)
        let before = await frame.tries
        XCTAssertEqual(before, 0, "nothing goes before the button is pressed")
        q.sendChosen(fullSize: false)
        await until("both sent") { q.sent.allSatisfy { $0.state == .done } }
        let got = await frame.got
        XCTAssertEqual(got.map { JPEGInfo($0)!.size }, [PixelSize(800, 500), PixelSize(600, 800)])
        XCTAssertFalse(FileManager.default.fileExists(atPath: q.store.finished(a).path))
        q.clearDone()
        XCTAssertTrue(q.photos.isEmpty)
        XCTAssertEqual(try FileManager.default.contentsOfDirectory(atPath: folder.path), ["list.json"])
    }

    func testOriginalIsNotTouched() async throws {
        let url = photo(), before = try Data(contentsOf: url), q = try queue([PretendFrame()])
        try await q.add(url, way: .portrait)
        q.sendChosen(fullSize: false)
        await until("sent") { q.sent.first?.state == .done }
        q.clearDone()
        XCTAssertEqual(try Data(contentsOf: url), before)
    }

    func testCarriesOnAfterTheAppWasClosed() async throws {
        let away = PretendFrame()
        await away.plan(reach: Array(repeating: .notNow, count: 10000))
        var q: SendQueue! = try queue([away])
        let a = try await q.add(photo(), way: .landscape), b = try await q.add(photo(), way: .landscape)
        var r = q[b]!.recipe
        r.tilt = 7
        q.edit(b, r)
        q.sendChosen(fullSize: true)
        let c = try await q.add(photo(), way: .landscape)
        await until("noticed") { q.outOfReach }
        await q.stop()
        q = nil

        let frame = PretendFrame(), again = try queue([frame])
        XCTAssertEqual(again.photos.map(\.id), [a, b, c])
        XCTAssertEqual(again[b]?.recipe.tilt, 7)
        XCTAssertEqual(again[b]?.fullSize, true)
        XCTAssertEqual(again[c]?.state, .choosing, "not sent before, so not sent now")
        again.wake()
        await until("sent") { again.waiting.isEmpty }
        let got = await frame.got
        XCTAssertEqual(got.count, 2)
    }

    func testWaitsLongerEachTimeAndSendsTheSameBytes() async throws {
        let frame = PretendFrame(), waits = Waits(), q = try queue([frame], waits)
        await frame.plan(reach: [.notNow, .notNow, .notNow], answers: [.later, .later, .later, nil, .later, nil])
        try await q.add(photo(), way: .landscape)
        try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("sent") { q.waiting.isEmpty }
        XCTAssertEqual(waits.all, [2, 5, 10, 30, 30, 30, 2].map { .seconds($0) })
        let got = await frame.got
        XCTAssertEqual(Set(got[0..<4]).count, 1, "the frame can see that it has this one")
        XCTAssertFalse(q.outOfReach)
    }

    func testTriesAtOnceWhenTheNetworkComesBack() async throws {
        let frame = PretendFrame()
        await frame.plan(reach: [.notNow])
        // This one really waits, until it is woken.
        let q = SendQueue(store: try QueueStore(folder: folder), routes: [frame], sleep: { _ in try? await Task.sleep(for: .seconds(600)) })
        try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("out of reach") { q.outOfReach }
        q.wake()
        await until("sent") { q.sent.first?.state == .done }
    }

    func testARefusedPhotoDoesNotHoldUpTheOthers() async throws {
        let frame = PretendFrame(), q = try queue([frame])
        await frame.plan(answers: [.stop(.refused), nil])
        let a = try await q.add(photo(), way: .landscape), b = try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("done") { q.waiting.isEmpty }
        XCTAssertEqual(q[a]?.state, .failed(.refused))
        XCTAssertEqual(q[b]?.state, .done)
        q.tryAgain(a)
        await until("done") { q[a]?.state == .done }
    }

    func testSendingItSmallerAfterAll() async throws {
        let frame = PretendFrame(), q = try queue([frame])
        await frame.plan(answers: [.stop(.tooLarge)])
        let a = try await q.add(photo(PixelSize(3200, 2000)), way: .landscape)
        q.sendChosen(fullSize: true)
        await until("stopped") { q[a]?.state == .failed(.tooLarge) }
        q.tryAgain(a, smaller: true)
        await until("sent") { q[a]?.state == .done }
        let got = await frame.got
        XCTAssertEqual(got.map { JPEGInfo($0)!.size.width }, [3200, 2560])
    }

    func testAFullCardStopsAll() async throws {
        let frame = PretendFrame(), q = try queue([frame])
        await frame.plan(answers: [.stop(.cardFull)])
        for _ in 0..<3 { try await q.add(photo(), way: .landscape) }
        q.sendChosen(fullSize: false)
        await until("stopped") { q.waiting.isEmpty }
        XCTAssertEqual(q.sent.map(\.state), Array(repeating: .failed(.cardFull), count: 3))
        let got = await frame.got
        XCTAssertEqual(got.count, 1, "the others are not sent for nothing")
    }

    func testARefusedPhoneKeepsThePhotosWaiting() async throws {
        let frame = PretendFrame(), q = try queue([frame])
        await frame.plan(answers: [.refused])
        try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("asks to join") { q.needsJoin }
        XCTAssertEqual(q.waiting.count, 1)
        q.wake()
        await until("sent") { q.waiting.isEmpty }
        XCTAssertFalse(q.needsJoin)
    }

    func testFullSizeIsNeverQuietlyShrunk() async throws {
        let small = PretendFrame(.mailbox), q = try queue([small])
        let a = try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: true)
        let b = try await q.add(photo(), way: .landscape)
        await until("waits") { q.outOfReach }
        XCTAssertEqual(q[a]?.state, .waiting)
        let got = await small.got
        XCTAssertEqual(got.count, 0)
        q.remove(a)
        await until("stopped") { q.waiting.isEmpty }
        q.sendChosen(fullSize: false)
        await until("sent") { q[b]?.state == .onItsWay }
    }

    // MARK: Two ways

    func testHomeFirstAndTheMailboxWhenAway() async throws {
        let home = PretendFrame(), mailbox = PretendFrame(.mailbox), q = try queue([home, mailbox])
        await home.plan(reach: [.ready, .notNow])
        let a = try await q.add(photo(), way: .landscape), b = try await q.add(photo(), way: .landscape), c = try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("sent") { q.waiting.isEmpty }
        XCTAssertEqual([a, b, c].map { q[$0]?.state }, [.done, .onItsWay, .onItsWay])
        let asked = await home.tries
        XCTAssertEqual(asked, 2, "away counts for a minute, so the third photo does not wait for home")

        try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false) // wakes it, like a network that changes
        await until("sent") { q.waiting.isEmpty }
        XCTAssertEqual(q.sent.last?.state, .done, "home again")
        q.clearDone()
        XCTAssertTrue(q.photos.isEmpty)
    }

    func testHomeBreaksOffAndTheSamePictureGoesToTheMailbox() async throws {
        let home = PretendFrame(), mailbox = PretendFrame(.mailbox), waits = Waits(), q = try queue([home, mailbox], waits)
        await home.plan(answers: [.later])
        try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("sent") { q.sent.first?.state == .onItsWay }
        let first = await home.got, second = await mailbox.got
        XCTAssertEqual(first, second, "the frame keeps equal bytes once")
        XCTAssertEqual(waits.all, [])
    }

    func testFullSizeWaitsForHomeAndLetsTheOthersPass() async throws {
        let home = PretendFrame(), mailbox = PretendFrame(.mailbox), q = try queue([home, mailbox])
        await home.plan(reach: Array(repeating: .notNow, count: 10000))
        let large = try await q.add(photo(PixelSize(3200, 2000)), way: .landscape)
        q.sendChosen(fullSize: true)
        let small = try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("the small one went") { q[small]?.state == .onItsWay }
        await until("the large one waits") { q.outOfReach }
        XCTAssertEqual(q[large]?.state, .waiting)
        q.tryAgain(large, smaller: true)
        await until("sent") { q[large]?.state == .onItsWay }
        let got = await mailbox.got
        XCTAssertEqual(got.map { JPEGInfo($0)!.size.width }, [800, 2560])
    }

    func testAForgottenPhoneStillUsesTheMailbox() async throws {
        let home = PretendFrame(), mailbox = PretendFrame(.mailbox), q = try queue([home, mailbox])
        await home.plan(reach: [.joinAgain], answers: [])
        try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("sent") { q.sent.first?.state == .onItsWay }
        XCTAssertTrue(q.needsJoin, "and the person is asked to join again")
    }

    func testAFullMailboxIsTriedEvery10Minutes() async throws {
        let mailbox = PretendFrame(.mailbox)
        await mailbox.plan(answers: [.full])
        let waits = Waits()
        let q = SendQueue(store: try QueueStore(folder: folder), routes: [mailbox], sleep: { await waits.sleep($0); try? await Task.sleep(for: .milliseconds(200)) })
        try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("full") { q.mailboxFull }
        XCTAssertFalse(q.outOfReach)
        await until("sent") { q.sent.first?.state == .onItsWay }
        XCTAssertEqual(waits.all, [.seconds(600)])
        XCTAssertFalse(q.mailboxFull)
    }

    func testTheInboxOfTheShareButton() throws {
        let inbox = SharedInbox(folder: folder.appending(path: "Shared"))
        XCTAssertEqual(inbox.photos, [])
        let texts = (0..<5).map { "photo \($0)" }
        for t in texts {
            let file = FileManager.default.temporaryDirectory.appending(path: UUID().uuidString)
            files.append(file)
            try Data(t.utf8).write(to: file)
            try inbox.put(file)
            Thread.sleep(forTimeInterval: 0.002)
        }
        XCTAssertEqual(try inbox.photos.map { try String(contentsOf: $0, encoding: .utf8) }, texts, "in the order they were shared")
        inbox.remove(inbox.photos[0])
        XCTAssertEqual(inbox.photos.count, 4)
        inbox.clear()
        XCTAssertEqual(inbox.photos, [])
    }

    func testTakingAPhotoOffWhileItIsSent() async throws {
        let frame = PretendFrame(), q = try queue([frame])
        await frame.holdOn(true)
        let a = try await q.add(photo(), way: .landscape), b = try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        await until("halfway") { (q.progress[a] ?? 0) >= 0.5 }
        q.remove(a)
        XCTAssertNil(q.progress[a])
        await until("next one") { (q.progress[b] ?? 0) >= 0.5 }
        await frame.holdOn(false)
        await until("sent") { q[b]?.state == .done }
        XCTAssertNil(q[a])
        let got = await frame.got
        XCTAssertEqual(got.count, 1)
    }

    func testAPhotoThatClosesTheAppIsGivenUp() async throws {
        let q = try queue([PretendFrame()])
        let a = try await q.add(photo(), way: .landscape)
        var saved = q.photos
        saved[0].state = .waiting
        saved[0].tries = SendQueue.mostTries
        try q.store.save(saved)
        let again = try queue([PretendFrame()])
        again.wake()
        await until("given up") { again[a]?.state == .failed(.unreadable) }
        again.tryAgain(a)
        await until("sent") { again[a]?.state == .done }
    }

    func testABrokenListOrPhoto() async throws {
        let q = try queue([PretendFrame()])
        let a = try await q.add(photo(), way: .landscape), b = try await q.add(photo(), way: .landscape)
        try Data("broken".utf8).write(to: q.store.photo(a))
        q.sendChosen(fullSize: false)
        await until("done") { q.waiting.isEmpty }
        XCTAssertEqual(q[a]?.state, .failed(.unreadable))
        XCTAssertEqual(q[b]?.state, .done)
        do {
            let other = folder.appending(path: "text.jpg")
            try Data("hello".utf8).write(to: other)
            try await q.add(other, way: .landscape)
            XCTFail("text is not a photo")
        } catch { XCTAssertEqual(error as? PictureError, .notAPhoto) }
        try Data("{".utf8).write(to: folder.appending(path: "list.json"))
        XCTAssertTrue(try queue([]).photos.isEmpty)
        XCTAssertEqual(try FileManager.default.contentsOfDirectory(atPath: folder.path).filter { $0 != "list.json" }, [], "nothing is left behind")
    }

    func testTheFrameIsTurned() async throws {
        let away = PretendFrame()
        await away.plan(reach: Array(repeating: .notNow, count: 10000))
        let q = try queue([away]), size = PixelSize(800, 600)
        let lying = Geometry.suggest(size, way: .landscape, screen: Screen()), upright = Geometry.suggest(size, way: .portrait, screen: Screen())
        let sent = try await q.add(photo(), way: .landscape)
        q.sendChosen(fullSize: false)
        let a = try await q.add(photo(), way: .landscape), b = try await q.add(photo(), way: .landscape)
        var r = q[b]!.recipe
        r.tilt = 3
        q.edit(b, r, start: lying)
        q.frameIs(Screen(), hangs: .portrait)
        XCTAssertEqual(q[a]?.recipe, upright)
        XCTAssertEqual(q[b]?.recipe, r, "an edit is never thrown away")
        XCTAssertEqual(q[sent]?.recipe, lying, "a photo that was sent does not change any more")

        // Start again goes to the new way. After that nobody has edited it.
        q.edit(b, upright, start: upright)
        XCTAssertFalse(q[b]!.edited)
        q.frameIs(Screen(), hangs: .landscape)
        XCTAssertEqual(q[a]?.recipe, lying)
        XCTAssertEqual(q[b]?.recipe, lying)
        await q.stop()
    }
}
