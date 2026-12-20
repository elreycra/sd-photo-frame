import Foundation

/// One way to get a picture to the frame. Version 1 has one, `HomeRoute`. Another way can be
/// added without changing the waiting list or the screens.
public protocol SendRoute: Sendable {
    /// Whether pictures sent with "keep full size" may go this way.
    var takesFullSize: Bool { get }
    func reach() async -> Reach
    /// Returns once the picture is safe on the frame. Throws a `SendError`.
    func send(_ picture: OutgoingPicture, progress: @escaping @Sendable (Double) -> Void) async throws
}

public enum Reach: Sendable, Equatable {
    case ready, notNow
    /// The frame does not know this phone any more.
    case joinAgain
}

public struct OutgoingPicture: Sendable, Equatable {
    /// The finished JPEG. The same file is used for every try, so the frame can tell that
    /// it already has it.
    public let file: URL
    public let takenAt: Date?
}

public enum SendError: Error, Equatable, Sendable {
    /// No answer. Waiting can fix it.
    case later
    case joinAgain
    /// Waiting will not fix it.
    case stop(SendProblem)
}

/// Why a photo was not sent. The app has its own words for each.
public enum SendProblem: String, Codable, Sendable, CaseIterable {
    case cardFull, cardMissing, tooLarge, refused, unreadable

    /// These are about the frame, so the photos behind it would fail in the same way.
    var stopsEverything: Bool { self == .cardFull || self == .cardMissing }
}
