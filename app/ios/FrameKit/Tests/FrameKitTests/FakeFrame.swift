#if os(macOS)
import Foundation
@testable import FrameKit

/// Starts app/fake-frame on a free port with an empty card of its own.
final class FakeFrame {
    static let code = "123456", password = "only for this test"
    let address: FrameAddress
    /// The fake mailbox, when one was asked for.
    let mailbox: URL?
    private let process = Process(), folder: URL

    /// - Parameter mailbox: start one too. The frame then only looks into it when told to.
    init(mailbox wanted: Bool = false) throws {
        var script = URL(fileURLWithPath: #filePath)
        for _ in 0..<5 { script.deleteLastPathComponent() } // up to app/
        script.append(path: "fake-frame/fake_frame.py")
        folder = FileManager.default.temporaryDirectory.appending(path: "fake-frame-\(UUID())")
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let out = Pipe()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/env")
        process.arguments = ["python3", script.path, "--port", "0", "--no-announce", "--code", Self.code, "--card", folder.appending(path: "card").path]
            + (wanted ? ["--mailbox", "0", "--mailbox-password", Self.password, "--check-every", "3600"] : [])
        process.standardOutput = out
        try process.run()
        // "Fake frame ready at http://127.0.0.1:<port>"
        var text = ""
        while !text.contains(wanted ? "Its password" : "\n") {
            let more = out.fileHandleForReading.availableData
            if more.isEmpty { break }
            text += String(decoding: more, as: UTF8.self)
        }
        guard let link = text.split(separator: "\n").first?.split(separator: " ").last, let a = FrameAddress(typed: String(link)) else {
            throw CocoaError(.executableLoad)
        }
        address = a
        mailbox = text.firstMatch(of: #/mailbox ready at (http:[0-9.\/:]+)/#).flatMap { URL(string: String($0.1)) }
        // Keep reading, or the frame would stop once the pipe is full.
        out.fileHandleForReading.readabilityHandler = { _ = $0.availableData }
    }

    deinit {
        process.terminate()
        process.waitUntilExit()
        try? FileManager.default.removeItem(at: folder)
    }

    func set(_ trouble: [String: Any]) async throws { try await post(address.base!, "fake/set", trouble) }
    func setMailbox(_ trouble: [String: Any]) async throws { try await post(mailbox!, "fake/set", trouble) }
    /// The frame looks into the mailbox now.
    func collect() async throws { try await post(address.base!, "fake/check", [:]) }

    private func post(_ to: URL, _ path: String, _ body: [String: Any]) async throws {
        var r = URLRequest(url: to.appending(path: path))
        r.httpMethod = "POST"
        // /fake/check does not read a body, and then takes it for the start of the next call.
        if !body.isEmpty { r.httpBody = try JSONSerialization.data(withJSONObject: body) }
        guard try await (URLSession.shared.data(for: r).1 as? HTTPURLResponse)?.statusCode == 200 else { throw CocoaError(.featureUnsupported) }
    }

    struct State: Decodable { var log: [String], waiting: Int? }
    func state(of server: URL) async throws -> State {
        try await JSONDecoder().decode(State.self, from: URLSession.shared.data(from: server.appending(path: "fake/state")).0)
    }

    /// Mistakes that a real frame or mailbox would not notice.
    func problems() async throws -> [String] {
        var all = try await state(of: address.base!).log
        if let mailbox { all += try await state(of: mailbox).log }
        return all.filter { $0.contains("PROBLEM") }
    }

    var card: URL { folder.appending(path: "card") }

    /// The photos that really are on the card.
    var files: [URL] {
        let all = FileManager.default.enumerator(at: card.appending(path: "photos"), includingPropertiesForKeys: nil)?.allObjects as? [URL] ?? []
        return all.filter { $0.pathExtension == "jpg" }
    }

    func join() async throws -> FrameClient {
        FrameClient(address, token: try await FrameClient(address).pair(code: Self.code, device: "Test").token)
    }
}
#endif
