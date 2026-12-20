import FrameKit
import Network
import SwiftUI

/// The frame this phone has joined, and whether it can be reached now.
@Observable final class FrameLink {
    struct Joined: Codable, Equatable {
        var id: String
        var name: String
        var address: FrameAddress
        var screen = Screen()
        var hangs = FrameWay.landscape
    }

    private(set) var joined: Joined? { didSet { if joined != oldValue { save() } } }
    /// The frame's last answer. Empty while it is out of reach.
    private(set) var status: FrameStatus?
    /// The frame does not know our token any more.
    private(set) var refused = false
    let finder = FrameFinder()
    /// Called when the frame can be reached again or the network changed, when the frame was
    /// turned, and with every answer. `true` is for the first one after it was out of reach.
    @ObservationIgnored var back: () -> Void = {}
    @ObservationIgnored var told: (Joined) -> Void = { _ in }
    @ObservationIgnored var heard: (FrameStatus, Bool) -> Void = { _, _ in }
    @ObservationIgnored private var token: String?
    @ObservationIgnored private let paths = NWPathMonitor()
    /// How often this phone turned the picture on the frame.
    @ObservationIgnored private var turns = 0

    /// The frame answered a moment ago, with our token, over the local network.
    var atHome: Bool { status != nil }
    var client: FrameClient? { joined.flatMap { j in token.map { FrameClient(j.address, token: $0) } } }
    /// For the waiting list.
    var home: HomeRoute.Frame {
        guard joined != nil else { return .none }
        guard let client else { return .forgotten }
        return onlyMobileData ? .away : .at(client)
    }
    @ObservationIgnored private var onlyMobileData = false

    init() {
        if let data = UserDefaults.standard.data(forKey: "frame"), let j = try? JSONDecoder().decode(Joined.self, from: data) {
            joined = j
            token = Keychain.read(.token, j.id).map { String(decoding: $0, as: UTF8.self) }
            refused = token == nil // a new phone, filled from a backup
        } else {
            Keychain.deleteAll(.token)
        }
        finder.changed = { [weak self] in Task { await self?.follow() } }
        paths.pathUpdateHandler = { [weak self] path in
            MainActor.assumeIsolated { () -> Void in
                self?.onlyMobileData = path.status == .satisfied && path.availableInterfaces.allSatisfy { $0.type == .cellular }
                self?.back()
                Task { await self?.check() }
            }
        }
        paths.start(queue: .main)
    }

    private func save() {
        UserDefaults.standard.set(joined.flatMap { try? JSONEncoder().encode($0) }, forKey: "frame")
    }

    // MARK: Joining

    func pair(_ address: FrameAddress, code: String) async throws -> FrameClient.Joined {
        try await FrameClient(address).pair(code: code, device: UIDevice.current.name)
    }

    /// From now on this phone sends to the frame that gave this answer.
    func keep(_ answer: FrameClient.Joined, at address: FrameAddress) async {
        if let old = joined, old.id != answer.frame.id { Keychain.delete(.token, old.id) }
        use(answer.token, for: answer.frame.id)
        refused = false
        status = nil
        joined = Joined(id: answer.frame.id, name: answer.frame.name, address: address)
        await check()
    }

    private func use(_ new: String, for id: String) {
        token = new
        Keychain.save(.token, Data(new.utf8), for: id)
    }

    func leave() {
        if let joined { Keychain.delete(.token, joined.id) }
        token = nil
        joined = nil
        status = nil
        refused = false
    }

    // MARK: Being at home

    /// Asks every few seconds for as long as the app is open.
    func watch() async {
        guard joined != nil else { return }
        while !Task.isCancelled {
            finder.start() // does nothing while it is looking already
            await check()
            try? await Task.sleep(for: Trial.restless ? .milliseconds(200) : .seconds(atHome ? 10 : 5))
        }
    }

    func check() async {
        guard let client, let before = joined else { return }
        let turnsBefore = turns, tokenBefore = token
        do {
            let s = try await client.status()
            guard joined?.id == before.id else { return }
            // This answer can be from before the frame turned, so ask again.
            guard turns == turnsBefore else { return await check() }
            // Another frame can have the same address after the router was restarted.
            guard s.id == before.id else {
                status = nil
                return
            }
            let wasAway = status == nil
            // Only news is written down, because every write draws the screens again.
            if status != s || Trial.restless { status = s }
            if refused { refused = false }
            if var j = joined {
                (j.name, j.screen, j.hangs) = (s.name, s.display.screen, s.display.hangs)
                if j != joined || Trial.restless { joined = j }
                told(j)
            }
            heard(s, wasAway)
            if wasAway { back() }
        } catch FrameError.badToken {
            // This phone got a new token in the meantime, with a new invite.
            guard token == tokenBefore else { return await check() }
            status = nil
            refused = true
        } catch is CancellationError {
        } catch {
            status = nil
        }
    }

    /// Turns the picture on the frame. Nothing changes here before the frame has confirmed it.
    func turn(_ way: FrameWay) async throws {
        guard let client, let before = joined else { throw FrameError.noAnswer }
        let answer = try await client.turn(way)
        guard joined?.id == before.id else { return }
        guard answer.hangs == way else { throw FrameError.other(200) }
        turns += 1
        joined?.hangs = way
        if let joined { told(joined) }
    }

    /// Blocks every old invite and all other phones. This one gets a new token and stays.
    func resetInvite() async throws {
        guard let client, let before = joined else { throw FrameError.noAnswer }
        let new = try await client.resetInvite()
        guard joined?.id == before.id else { return }
        use(new, for: before.id)
    }

    /// The frame announced itself. Its address may be a new one.
    private func follow() async {
        guard let id = joined?.id, let f = finder.found.first(where: { $0.id == id }), let a = await finder.address(of: f),
              joined?.id == id, joined?.address != a else { return }
        joined?.address = a
        await check()
    }
}
