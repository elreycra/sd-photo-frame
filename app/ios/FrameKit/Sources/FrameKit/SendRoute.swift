import Foundation

public enum SendWay: Sendable, Equatable {
    /// Straight to the frame, over the home network.
    case home
    /// Through the owner's mailbox, from anywhere.
    case mailbox
}

/// One way to get a picture to the frame: `HomeRoute` or `MailboxRoute`. The waiting list
/// picks, home first. The person never does.
public protocol SendRoute: Sendable {
    var way: SendWay { get }
    func reach() async -> Reach
    /// Returns once the picture is safe on the frame, or in the mailbox. Throws a `SendError`.
    func send(_ picture: OutgoingPicture, progress: @escaping @Sendable (Double) -> Void) async throws
}

extension SendRoute {
    /// Whether pictures sent with "keep full size" may go this way. The mailbox takes 5 MB.
    var takesFullSize: Bool { way == .home }
}

public enum Reach: Sendable, Equatable {
    case ready, notNow
    /// The frame does not know this phone any more.
    case joinAgain
    /// This phone does not have this way.
    case none
}

public struct OutgoingPicture: Sendable, Equatable {
    /// The finished JPEG. The same file is used for every try and for both ways, so the frame
    /// can tell that it already has it.
    public let file: URL
    public let takenAt: Date?
}

public enum SendError: Error, Equatable, Sendable {
    /// No answer, or one that means nothing. Waiting can fix it.
    case later
    /// The frame does not know this phone any more, or the mailbox does not take the invite.
    case refused
    /// The mailbox is full until the frame collects.
    case full
    /// Waiting will not fix it.
    case stop(SendProblem)
}

/// Why a photo was not sent. The app has its own words for each.
public enum SendProblem: String, Codable, Sendable, CaseIterable {
    case cardFull, cardMissing, tooLarge, refused, unreadable

    /// These are about the frame, so the photos behind it would fail in the same way.
    var stopsEverything: Bool { self == .cardFull || self == .cardMissing }
}
