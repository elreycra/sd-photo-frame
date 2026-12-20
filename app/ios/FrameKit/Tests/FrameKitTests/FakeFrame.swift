#if os(macOS)
import Foundation
@testable import FrameKit

/// Starts app/fake-frame on a free port with an empty card of its own.
final class FakeFrame {
    static let code = "123456"
    let address: FrameAddress
    private let process = Process(), folder: URL

    init() throws {
        var script = URL(fileURLWithPath: #filePath)
        for _ in 0..<5 { script.deleteLastPathComponent() } // up to app/
        script.append(path: "fake-frame/fake_frame.py")
        folder = FileManager.default.temporaryDirectory.appending(path: "fake-frame-\(UUID())")
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let out = Pipe()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/env")
        process.arguments = ["python3", script.path, "--port", "0", "--no-announce", "--code", Self.code, "--card", folder.appending(path: "card").path]
        process.standardOutput = out
        try process.run()
        // "Fake frame ready at http://127.0.0.1:<port>"
        var text = ""
        while !text.contains("\n") {
            let more = out.fileHandleForReading.availableData
            if more.isEmpty { break }
            text += String(decoding: more, as: UTF8.self)
        }
        guard let link = text.split(separator: "\n").first?.split(separator: " ").last, let a = FrameAddress(typed: String(link)) else {
            throw CocoaError(.executableLoad)
        }
        address = a
        // Keep reading, or the frame would stop once the pipe is full.
        out.fileHandleForReading.readabilityHandler = { _ = $0.availableData }
    }

    deinit {
        process.terminate()
        process.waitUntilExit()
        try? FileManager.default.removeItem(at: folder)
    }

    func set(_ trouble: [String: Any]) async throws {
        var r = URLRequest(url: address.base!.appending(path: "fake/set"))
        r.httpMethod = "POST"
        r.httpBody = try JSONSerialization.data(withJSONObject: trouble)
        _ = try await URLSession.shared.data(for: r)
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
