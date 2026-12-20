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
    /// Called when the frame can be reached again, and when it was turned.
    @ObservationIgnored var back: () -> Void = {}
    @ObservationIgnored var told: (Joined) -> Void = { _ in }
    @ObservationIgnored private var token: String?
    @ObservationIgnored private let paths = NWPathMonitor()
    /// How often this phone turned the picture on the frame.
    @ObservationIgnored private var turns = 0

    /// The frame answered a moment ago, with our token, over the local network.
    var atHome: Bool { status != nil }
    var client: FrameClient? { joined.flatMap { j in token.map { FrameClient(j.address, token: $0) } } }

    init() {
        if let data = UserDefaults.standard.data(forKey: "frame"), let j = try? JSONDecoder().decode(Joined.self, from: data) {
            joined = j
            token = Keychain.token(for: j.id)
            refused = token == nil // a new phone, filled from a backup
        } else {
            Keychain.deleteAll()
        }
        finder.changed = { [weak self] in Task { await self?.follow() } }
        paths.pathUpdateHandler = { [weak self] _ in
            MainActor.assumeIsolated { () -> Void in Task { await self?.check() } }
        }
        paths.start(queue: .main)
    }

    private func save() {
        UserDefaults.standard.set(joined.flatMap { try? JSONEncoder().encode($0) }, forKey: "frame")
    }

    // MARK: Joining

    func join(_ address: FrameAddress, code: String) async throws {
        let answer = try await FrameClient(address).pair(code: code, device: UIDevice.current.name)
        if let old = joined, old.id != answer.frame.id { Keychain.delete(old.id) }
        _ = Keychain.save(answer.token, for: answer.frame.id)
        token = answer.token
        refused = false
        status = nil
        joined = Joined(id: answer.frame.id, name: answer.frame.name, address: address)
        await check()
    }

    func leave() {
        if let joined { Keychain.delete(joined.id) }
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
            try? await Task.sleep(for: .seconds(atHome ? 10 : 5))
        }
    }

    func check() async {
        guard let client, let before = joined else { return }
        let turnsBefore = turns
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
            status = s
            refused = false
            joined?.name = s.name
            joined?.screen = s.display.screen
            joined?.hangs = s.display.hangs
            if let joined { told(joined) }
            if wasAway { back() }
        } catch FrameError.badToken {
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

    /// The frame announced itself. Its address may be a new one.
    private func follow() async {
        guard let id = joined?.id, let f = finder.found.first(where: { $0.id == id }), let a = await finder.address(of: f),
              joined?.id == id, joined?.address != a else { return }
        joined?.address = a
        await check()
    }
}
