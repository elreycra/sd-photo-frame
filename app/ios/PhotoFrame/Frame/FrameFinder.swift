import dnssd
import FrameKit
import Network
import SwiftUI

/// Looks for frames on the home Wi-Fi. The first time, the phone asks the person whether
/// the app may do this.
@Observable final class FrameFinder {
    struct Found: Identifiable, Equatable {
        let id: String
        let name: String
        /// The name of the computer in it, such as "photoframe.local".
        let host: String
        let endpoint: NWEndpoint
    }

    private(set) var found: [Found] = []
    /// The person said no to the phone's question.
    private(set) var refused = false
    @ObservationIgnored var changed: () -> Void = {}
    @ObservationIgnored private var browser: NWBrowser?
    @ObservationIgnored private var reading: Task<Void, Never>?

    func start() {
        guard browser == nil, !Trial.findNothing else { return }
        // Plain on purpose. Asking for the text records here finds nothing that is only
        // announced on this computer, such as the fake frame.
        let b = NWBrowser(for: .bonjour(type: "_photoframe._tcp", domain: nil), using: .tcp)
        b.stateUpdateHandler = { [weak self] state in
            MainActor.assumeIsolated { self?.state(state) }
        }
        b.browseResultsChangedHandler = { [weak self] results, _ in
            MainActor.assumeIsolated { self?.update(results.map(\.endpoint)) }
        }
        browser = b
        b.start(queue: .main)
    }

    private func state(_ state: NWBrowser.State) {
        switch state {
        case .waiting(.dns(let code)): refused = code == DNSServiceErrorType(kDNSServiceErr_PolicyDenied)
        case .ready: refused = false
        case .failed: // for example after the phone was asleep. `start` is called again
            browser?.cancel()
            browser = nil
        default: break
        }
    }

    private func update(_ endpoints: [NWEndpoint]) {
        reading?.cancel()
        reading = Task {
            var list: [Found] = []
            for endpoint in endpoints {
                guard case .service(let service, let type, let domain, _) = endpoint else { continue }
                let (host, text) = await Announced.read(service, type, domain)
                guard !Task.isCancelled else { return }
                guard let id = text["id"], !id.isEmpty, !list.contains(where: { $0.id == id }) else { continue }
                let name = text["name"] ?? ""
                list.append(Found(id: id, name: name.isEmpty ? service : name, host: host, endpoint: endpoint))
            }
            found = list.sorted { ($0.name, $0.id) < ($1.name, $1.id) }
            changed()
        }
    }

    /// For a scanned address: the number the frame announced, when it is one that was found.
    /// Looking up a name ending in ".local" does not work on every home network.
    func address(for scanned: FrameAddress) async -> FrameAddress {
        guard let frame = found.first(where: { $0.host == scanned.host }) else { return scanned }
        return await address(of: frame) ?? scanned
    }

    /// The number behind a name that was found. Opens a connection for a moment to learn it.
    func address(of frame: Found) async -> FrameAddress? {
        let p = NWParameters.tcp
        (p.defaultProtocolStack.internetProtocol as? NWProtocolIP.Options)?.version = .v4
        let c = NWConnection(to: frame.endpoint, using: p)
        defer { c.cancel() }
        let states = AsyncStream<NWConnection.State> { s in
            c.stateUpdateHandler = { s.yield($0) }
            c.start(queue: .main)
            Task {
                try? await Task.sleep(for: .seconds(5))
                s.finish()
            }
        }
        for await state in states {
            switch state {
            case .ready:
                guard case .hostPort(let host, let port)? = c.currentPath?.remoteEndpoint else { return nil }
                // "192.168.1.20%en0" says which network it is on. A link has no place for that.
                let number = "\(host)".split(separator: "%")[0]
                return FrameAddress(host: String(number), port: Int(port.rawValue))
            case .failed, .cancelled: return nil
            default: continue
            }
        }
        return nil
    }
}

/// Reads what a service says about itself: the name of its computer, and texts such as "id=f3a9c1".
private nonisolated enum Announced {
    typealias Answer = (host: String, text: [String: String])

    private final class Box: @unchecked Sendable {
        var answer: CheckedContinuation<Answer, Never>?
        var ref: DNSServiceRef?

        /// Only called on the main queue, and only the first call counts.
        func finish(_ host: String = "", _ text: [String: String] = [:]) {
            guard let a = answer else { return }
            answer = nil
            if let ref { DNSServiceRefDeallocate(ref) }
            ref = nil
            a.resume(returning: (host, text))
        }
    }

    static func read(_ name: String, _ type: String, _ domain: String) async -> Answer {
        let box = Box()
        return await withCheckedContinuation { c in
            DispatchQueue.main.async {
                box.answer = c
                let context = Unmanaged.passUnretained(box).toOpaque()
                let error = DNSServiceResolve(&box.ref, 0, 0, name, type, domain, { _, _, _, error, _, host, _, length, bytes, context in
                    let box = Unmanaged<Box>.fromOpaque(context!).takeUnretainedValue()
                    guard error == kDNSServiceErr_NoError, let bytes, let host else { return box.finish() }
                    let name = String(cString: host).lowercased().trimmingCharacters(in: ["."])
                    box.finish(name, Announced.parse(Array(UnsafeBufferPointer(start: bytes, count: Int(length)))))
                }, context)
                guard error == kDNSServiceErr_NoError, let ref = box.ref else { return box.finish() }
                DNSServiceSetDispatchQueue(ref, .main)
                // Also keeps the box alive until there is an answer.
                DispatchQueue.main.asyncAfter(deadline: .now() + 5) { box.finish() }
            }
        }
    }

    /// Pieces of text, each with its length in front.
    private static func parse(_ d: [UInt8]) -> [String: String] {
        var out: [String: String] = [:], i = 0
        while i < d.count {
            let end = min(d.count, i + 1 + Int(d[i]))
            let parts = String(decoding: d[(i + 1)..<end], as: UTF8.self).split(separator: "=", maxSplits: 1, omittingEmptySubsequences: false)
            if parts.count == 2 { out[parts[0].lowercased()] = String(parts[1]) }
            i = end
        }
        return out
    }
}
