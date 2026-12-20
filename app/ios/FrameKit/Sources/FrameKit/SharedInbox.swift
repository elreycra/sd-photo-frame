import Foundation

/// The folder between the phone's Share button and the app. The Share button puts copies of
/// photos here, and the app takes them onto its list the next time it is open. No photo is
/// ever opened here, because the Share button gets very little memory.
public struct SharedInbox: Sendable {
    private let folder: URL

    public init(folder: URL) { self.folder = folder }

    /// The folder both can reach. Its name is in the Info.plist of each, as `AppGroup`.
    public init?(_ bundle: Bundle = .main) {
        guard let group = bundle.object(forInfoDictionaryKey: "AppGroup") as? String,
              let shared = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: group) else { return nil }
        self.init(folder: shared.appending(path: "Shared"))
    }

    /// Copies a file in. It gets its name last, so the app never sees half a photo.
    public func put(_ file: URL) throws {
        let files = FileManager.default, half = folder.appending(path: ".\(UUID().uuidString)")
        try files.createDirectory(at: folder, withIntermediateDirectories: true)
        try files.copyItem(at: file, to: half)
        // The names keep the order in which the photos were shared.
        let name = String(format: "%015.0f-%@", Date.now.timeIntervalSince1970 * 1000, UUID().uuidString)
        try files.moveItem(at: half, to: folder.appending(path: name))
    }

    /// The oldest first.
    public var photos: [URL] {
        let names = (try? FileManager.default.contentsOfDirectory(atPath: folder.path)) ?? []
        return names.filter { !$0.hasPrefix(".") }.sorted().map { folder.appending(path: $0) }
    }

    public func remove(_ photo: URL) { try? FileManager.default.removeItem(at: photo) }
    public func clear() { try? FileManager.default.removeItem(at: folder) }
}
