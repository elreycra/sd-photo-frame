import Foundation

/// A photo the person picked, with its edit.
public struct QueuedPhoto: Codable, Identifiable, Equatable, Sendable {
    public enum State: Codable, Equatable, Sendable {
        /// Picked, and not sent yet. The person can still edit it.
        case choosing
        case waiting
        /// Safe on the frame.
        case done
        /// Safe in the mailbox. When the frame collects it, nobody tells us.
        case onItsWay
        case failed(SendProblem)
    }

    public let id: UUID
    public var size: PixelSize
    public var takenAt: Date?
    /// What the app suggested, for "start again".
    public var suggested: Recipe
    public var recipe: Recipe
    public var fullSize = false
    public var state = State.choosing
    /// "Keep full size" was asked for, but the phone or the 30 MB limit did not allow it.
    public var reduced = false
    /// How often the finished picture was started and never came out, for example because
    /// the app ran out of memory and was closed.
    var tries = 0

    public var edited: Bool { recipe != suggested }
    /// It went out, one way or the other.
    public var isGone: Bool { state == .done || state == .onItsWay }
}

/// The waiting list on disk: one folder with a list, a copy of each photo, and the finished
/// picture until the frame has confirmed it.
public struct QueueStore: Sendable {
    public let folder: URL

    public init(folder: URL) throws {
        self.folder = folder
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        // The photos are on the phone already, so they need not be in its backup twice.
        var f = folder, v = URLResourceValues()
        v.isExcludedFromBackup = true
        try? f.setResourceValues(v)
    }

    var list: URL { folder.appending(path: "list.json") }
    public func photo(_ id: UUID) -> URL { folder.appending(path: "\(id.uuidString).photo") }
    public func finished(_ id: UUID) -> URL { folder.appending(path: "\(id.uuidString).jpg") }

    func save(_ photos: [QueuedPhoto]) throws {
        try JSONEncoder().encode(photos).write(to: list, options: .atomic)
    }

    /// Reads the list and clears away files that belong to nothing on it.
    func load() -> [QueuedPhoto] {
        let files = FileManager.default
        let saved = (try? Data(contentsOf: list)).flatMap { try? JSONDecoder().decode([QueuedPhoto].self, from: $0) } ?? []
        let photos = saved.filter { !$0.isGone && files.fileExists(atPath: photo($0.id).path) }
        let keep = Set([list.lastPathComponent] + photos.flatMap { [photo($0.id).lastPathComponent, finished($0.id).lastPathComponent] })
        for name in (try? files.contentsOfDirectory(atPath: folder.path)) ?? [] where !keep.contains(name) {
            try? files.removeItem(at: folder.appending(path: name))
        }
        return photos
    }

    func forget(_ id: UUID) {
        try? FileManager.default.removeItem(at: photo(id))
        try? FileManager.default.removeItem(at: finished(id))
    }
}
