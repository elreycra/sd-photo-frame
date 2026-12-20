import Foundation
import Observation

/// The waiting list: photos being chosen, waiting, sent or stopped. It is saved after every
/// change, so it carries on after a lost connection and after the app was closed.
///
/// One photo at a time is read and drawn, so memory stays low.
@MainActor @Observable public final class SendQueue {
    public private(set) var photos: [QueuedPhoto]
    /// How far the photo that is being sent now has come, from 0 to 1.
    public private(set) var progress: [UUID: Double] = [:]
    /// The frame does not know this phone any more. Without a mailbox the photos wait.
    public private(set) var needsJoin = false
    /// The last look found no way for the photos that wait.
    public private(set) var outOfReach = false
    /// The mailbox had no room. It is tried again every 10 minutes.
    public private(set) var mailboxFull = false
    /// It is drawing, sending or looking for a way now, and not waiting for a better moment.
    public private(set) var isWorking = false

    @ObservationIgnored public let store: QueueStore
    @ObservationIgnored private let routes: [any SendRoute]
    /// The screen of the frame the photos go to.
    public private(set) var screen: Screen
    @ObservationIgnored private let sleep: @Sendable (Duration) async -> Void
    @ObservationIgnored private var loop: Task<Void, Never>?
    @ObservationIgnored private var nap: Task<Void, Never>?
    @ObservationIgnored private var sending: (id: UUID, job: Task<Void, any Error>)?
    @ObservationIgnored private var failures = 0
    /// Until when the frame counts as out of reach. Otherwise every photo for the mailbox
    /// would wait 5 seconds for a frame that is not there.
    @ObservationIgnored private var awayUntil: ContinuousClock.Instant?

    /// Seconds to wait after each failed try. The last one repeats.
    public static let delays = [2, 5, 10, 30]
    static let delayWhenFull = 600
    static let away = Duration.seconds(60)
    /// After this many tries that closed the app, the photo is given up.
    static let mostTries = 2

    public init(store: QueueStore, routes: [any SendRoute], screen: Screen = Screen(),
                sleep: @escaping @Sendable (Duration) async -> Void = { try? await Task.sleep(for: $0) }) {
        self.store = store
        self.routes = routes
        self.screen = screen
        self.sleep = sleep
        photos = store.load()
    }

    public var choosing: [QueuedPhoto] { photos.filter { $0.state == .choosing } }
    /// Everything that was sent with the button, in order.
    public var sent: [QueuedPhoto] { photos.filter { $0.state != .choosing } }
    public var waiting: [QueuedPhoto] { photos.filter { $0.state == .waiting } }
    /// What would be lost, or go to the wrong frame, if this phone went on to another one.
    public var unsent: [QueuedPhoto] { sent.filter { !$0.isGone } }
    public var isSending: Bool { !progress.isEmpty }

    public subscript(_ id: UUID) -> QueuedPhoto? { photos.first { $0.id == id } }

    // MARK: Choosing

    /// Takes a copy of a photo file. The original is only read.
    @discardableResult
    public func add(_ file: URL, way: FrameWay) async throws -> UUID {
        let id = UUID(), copy = store.photo(id)
        let source = try await Task.detached(priority: .userInitiated) {
            do {
                try FileManager.default.copyItem(at: file, to: copy)
                return try PhotoSource(url: copy)
            } catch {
                try? FileManager.default.removeItem(at: copy)
                throw error
            }
        }.value
        let r = Geometry.suggest(source.size, way: way, screen: screen)
        photos.append(QueuedPhoto(id: id, size: source.size, takenAt: source.takenAt, suggested: r, recipe: r))
        save()
        return id
    }

    /// - Parameter start: what "start again" went back to in the editor, when the frame was
    ///   turned after the photo was picked
    public func edit(_ id: UUID, _ recipe: Recipe, start: Recipe? = nil) {
        change(id) {
            guard $0.state == .choosing else { return }
            $0.recipe = recipe
            if let start { $0.suggested = start }
        }
    }

    /// The frame was turned, or told us for the first time how it is. Photos nobody has
    /// edited get a new suggestion. Photos that were sent already stay as they are.
    public func frameIs(_ newScreen: Screen, hangs way: FrameWay) {
        let other = newScreen != screen
        if other { screen = newScreen }
        for p in choosing where !p.edited && (other || p.suggested.way != way) {
            let r = Geometry.suggest(p.size, way: way, screen: screen)
            change(p.id) { $0.suggested = r; $0.recipe = r }
        }
    }

    /// Takes a photo off the list. The one on the phone stays.
    public func remove(_ id: UUID) {
        if sending?.id == id { sending?.job.cancel() }
        photos.removeAll { $0.id == id }
        progress[id] = nil
        store.forget(id)
        save()
    }

    public func clearDone() {
        for p in photos where p.isGone { store.forget(p.id) }
        photos.removeAll { $0.isGone }
        save()
    }

    // MARK: Sending

    /// The Send button.
    public func sendChosen(fullSize: Bool) {
        for p in choosing { change(p.id) { $0.state = .waiting; $0.fullSize = fullSize } }
        wake()
    }

    /// - Parameter smaller: give up "keep full size" for this photo, because the person said so
    public func tryAgain(_ id: UUID, smaller: Bool = false) {
        switch self[id]?.state {
        case .failed: break
        case .waiting where smaller && progress[id] == nil: break
        default: return
        }
        if smaller { try? FileManager.default.removeItem(at: store.finished(id)) }
        change(id) {
            $0.state = .waiting
            $0.tries = 0
            if smaller { $0.fullSize = false; $0.reduced = false }
        }
        wake()
    }

    /// Call it when the network comes back, when the app is opened and after joining.
    public func wake() {
        needsJoin = false
        mailboxFull = false
        failures = 0
        awayUntil = nil
        nap?.cancel()
        guard loop == nil, !waiting.isEmpty else { return }
        loop = Task { await run() }
    }

    /// Stops after the photo that is being sent now has been let go. For tests.
    func stop() async {
        loop?.cancel()
        nap?.cancel()
        sending?.job.cancel()
        await loop?.value
    }

    private enum Outcome { case gone, look, later, stop }
    private enum Look {
        case go(QueuedPhoto, any SendRoute)
        /// Nothing can go now. Waiting may change that.
        case wait
        /// Only the person can change it, by joining again or with a new invite. Both wake us.
        case never
    }

    private func run() async {
        // No await between the last look at the list and this, so no photo can slip through.
        defer { loop = nil; isWorking = false }
        isWorking = true
        while !Task.isCancelled, !waiting.isEmpty {
            let outcome: Outcome
            switch await look() {
            case .go(let photo, let route):
                outcome = await attempt(photo, route)
                progress = [:]
                sending = nil
            case .wait: outcome = .later
            case .never: outcome = .stop
            }
            switch outcome {
            case .gone:
                failures = 0
                outOfReach = false
            case .look: continue
            case .stop:
                outOfReach = true
                return
            case .later:
                outOfReach = !mailboxFull
                let seconds = mailboxFull ? Self.delayWhenFull : Self.delays[min(failures, Self.delays.count - 1)]
                failures += 1
                let sleep = sleep
                let nap = Task { await sleep(.seconds(seconds)) }
                self.nap = nap
                isWorking = false
                await nap.value
                isWorking = true
                mailboxFull = false
            }
        }
        outOfReach = outOfReach && !waiting.isEmpty
    }

    /// The first photo that can go now, and its way. Home comes first. A photo that keeps its
    /// full size waits for home, and does not hold up the ones behind it.
    private func look() async -> Look {
        var hope = false
        let small = waiting.contains { !$0.fullSize }, mailbox = await mayWork(.mailbox)
        for route in routes {
            // Not asked again for a minute, if the mailbox can take something in the meantime.
            if route.way == .home, let awayUntil, .now < awayUntil, small, mailbox {
                hope = true
                continue
            }
            switch await route.reach() {
            case .ready:
                if route.way == .home { needsJoin = false }
                if let photo = waiting.first(where: { route.takesFullSize || !$0.fullSize }) { return .go(photo, route) }
            case .notNow:
                hope = true
                if route.way == .home { awayUntil = .now + Self.away }
            case .joinAgain: needsJoin = true
            case .none: break
            }
        }
        return hope ? .wait : .never
    }

    private func mayWork(_ way: SendWay) async -> Bool {
        for route in routes where route.way == way { if await route.reach() == .ready { return true } }
        return false
    }

    private func attempt(_ photo: QueuedPhoto, _ route: any SendRoute) async -> Outcome {
        guard self[photo.id]?.state == .waiting else { return .look }
        progress[photo.id] = 0
        do {
            try await finish(photo)
            // It may have been taken off the list in the meantime.
            guard self[photo.id]?.state == .waiting, !Task.isCancelled else { return .look }
            let picture = OutgoingPicture(file: store.finished(photo.id), takenAt: photo.takenAt)
            let id = photo.id
            let note: @Sendable (Double) -> Void = { [weak self] part in
                Task { @MainActor in self?.note(part, for: id) }
            }
            let job = Task { try await route.send(picture, progress: note) }
            sending = (photo.id, job)
            try await job.value
            change(photo.id) { $0.state = route.way == .home ? .done : .onItsWay }
            try? FileManager.default.removeItem(at: store.finished(photo.id))
            return .gone
        } catch {
            guard self[photo.id]?.state == .waiting, !Task.isCancelled else { return .look }
            switch error as? SendError {
            case .refused:
                // A mailbox route that was refused is not ready any more.
                guard route.way == .home else { return .look }
                needsJoin = true
                return await mayWork(.mailbox) ? .look : .stop
            case .full:
                mailboxFull = true
                return .later
            case .stop(let problem):
                for p in problem.stopsEverything ? waiting : [photo] { change(p.id) { $0.state = .failed(problem) } }
                return .look
            case .later, nil:
                // The same finished picture goes the other way, if there is one.
                guard route.way == .home else { return .later }
                awayUntil = .now + Self.away
                if photo.fullSize { return .later }
                return await mayWork(.mailbox) ? .look : .later
            }
        }
    }

    private func note(_ part: Double, for id: UUID) {
        guard let now = progress[id] else { return }
        progress[id] = max(now, min(1, part))
    }

    /// Makes the JPEG, unless it is there already from an earlier try.
    private func finish(_ photo: QueuedPhoto) async throws {
        let from = store.photo(photo.id), to = store.finished(photo.id), screen = screen
        if FileManager.default.fileExists(atPath: to.path) { return }
        guard photo.tries < Self.mostTries else { throw SendError.stop(.unreadable) }
        // Written down first. If drawing closes the app, the next start knows.
        change(photo.id) { $0.tries += 1 }
        do {
            let reduced = try await Task.detached(priority: .utility) {
                try autoreleasepool {
                    let made = try PictureMaker.finish(PhotoSource(url: from), recipe: photo.recipe, screen: screen, fullSize: photo.fullSize)
                    try made.jpeg.write(to: to, options: .atomic)
                    return made.reduced
                }
            }.value
            change(photo.id) { $0.tries = 0; $0.reduced = reduced }
        } catch {
            change(photo.id) { $0.tries = 0 } // it did come back, so it did not close the app
            if error is PictureError { throw SendError.stop(.unreadable) }
            throw error
        }
    }

    // MARK: Saving

    private func change(_ id: UUID, _ edit: (inout QueuedPhoto) -> Void) {
        guard let i = photos.firstIndex(where: { $0.id == id }) else { return }
        edit(&photos[i])
        save()
    }

    private func save() { try? store.save(photos) }
}
