import CoreTransferable
import FrameKit
import PhotosUI
import SwiftUI

/// Everything the screens share.
@Observable final class AppModel {
    enum Place: Hashable { case toSend, sending, frame, away }

    /// A window over everything else, about joining.
    enum Sheet: Hashable, Identifiable {
        /// Join at home with the digits: a frame that forgot this phone, or one known by its invite only.
        case atHome
        case newInvite
        /// Someone opened a link. Nil when there was no good invite in it.
        case opened(Invite?)
        var id: Self { self }
    }

    let link: FrameLink
    let invites: InviteKeeper
    let queue: SendQueue
    var path: [Place] = []
    /// The first time, "You're connected" stays until the person goes on.
    private(set) var started: Bool
    /// Whether the phone's photo picker is open, and what was picked in it the last time.
    var choosing = false
    var picked: [PhotosPickerItem] = []
    var sheet: Sheet?
    /// Go on to the phone's photos as soon as the window about the invite is gone.
    private var startsNext = false
    /// The person wanted to scan, but the camera is missing or not allowed.
    var noCamera = false
    /// Photos being copied from the phone's library or the Share button: how many, and how many are done.
    private(set) var copying: (done: Int, total: Int)?
    private let inbox = SharedInbox()
    /// Photos from the Share button that are not on the list yet, because there is no frame.
    private(set) var sharedPhotos = 0
    /// How many could not be read the last time.
    var unreadable = 0

    init() {
        #if DEBUG
        if Trial.fresh { Self.forgetEverything() }
        #endif
        let link = FrameLink(), invites = InviteKeeper()
        let folder = URL.applicationSupportDirectory.appending(path: "Waiting")
        // Without its folder the list still works until the app is closed.
        let store = (try? QueueStore(folder: folder)) ?? (try! QueueStore(folder: .temporaryDirectory.appending(path: "Waiting")))
        self.link = link
        self.invites = invites
        started = link.joined != nil || invites.invite != nil
        let version = Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? "0"
        queue = SendQueue(store: store, routes: [
            HomeRoute { await link.home },
            MailboxRoute(version: version, invite: { await invites.good }, refused: { await invites.refuse($0) }),
        ], screen: link.joined?.screen ?? Screen())
        link.back = { [queue] in queue.wake() }
        link.told = { [queue] in queue.frameIs($0.screen, hangs: $0.hangs) }
        link.heard = { [weak self] status, first in Task { await self?.learnInvite(status, first) } }
        queue.wake()
    }

    #if DEBUG
    /// For the screen tests.
    private static func forgetEverything() {
        SharedInbox()?.clear()
        for key in ["frame", Turning.told, InviteKeeper.mark, AwayScreen.told] { UserDefaults.standard.removeObject(forKey: key) }
        try? FileManager.default.removeItem(at: URL.applicationSupportDirectory.appending(path: "Waiting"))
    }
    #endif

    /// From "You're connected" straight to the phone's photos, or to those that were shared before.
    func start() {
        started = true
        if sharedPhotos > 0 { Task { await takeShared() } } else { choosePhotos() }
    }

    /// Opens the phone's photo picker. The old choice is cleared here and nowhere else:
    /// changing it while the picker closes can keep the picker open.
    func choosePhotos() {
        picked = []
        choosing = true
    }

    /// Only once nothing is waiting any more, see `waitingPhotos`.
    func leave() {
        path = []
        link.leave()
        invites.forget()
        started = false
    }

    /// Which way the frame is turned. An invite says how it was when it was made.
    var knownHangs: FrameWay? { link.joined?.hangs ?? invites.invite?.hangs }
    var hangs: FrameWay { knownHangs ?? .landscape }

    // MARK: One frame

    /// Photos that were chosen for this frame and are not there yet. They must never go to
    /// another one, so they have to be sent or taken off the list first.
    var waitingPhotos: String? {
        let n = queue.unsent.count
        guard n > 0 else { return nil }
        return "\(n == 1 ? "1 photo is" : "\(n) photos are") still waiting for \(link.joined?.name ?? "the frame"). Send them or take them off the list first."
    }

    struct PhotosWaiting: Error { var text: String }

    /// Joins at home with the 6 digits.
    func join(_ address: FrameAddress, code: String) async throws {
        let new = try await link.pair(address, code: code)
        if link.joined?.id != new.frame.id {
            // The invite this phone has can be for this very frame. Its mailbox tells.
            var same = false, invite: Invite?
            if let mine = invites.invite {
                do { invite = try await FrameClient(address, token: new.token).mailbox().invite.flatMap { Invite($0) } } catch FrameError.notFound {}
                same = link.joined == nil && invite.map(mine.sameFrame) == true
            }
            if !same, let waitingPhotos { throw PhotosWaiting(text: waitingPhotos) }
            if let invite { invites.take(invite, from: new.frame.id) } else { invites.forget() }
        }
        await link.keep(new, at: address)
    }

    /// The frame we joined at home has a mailbox, so this phone can use it too. The owner
    /// never has to open an invite.
    private func learnInvite(_ status: FrameStatus, _ first: Bool) async {
        guard let state = status.mailbox?.state, let id = link.joined?.id else { return }
        if state == .off { return keep(MailboxInfo(state: .off), from: id) }
        guard first || invites.good == nil, let info = try? await link.client?.mailbox() else { return }
        keep(info, from: id)
    }

    func keep(_ info: MailboxInfo, from frame: String) {
        guard link.joined?.id == frame else { return }
        let had = invites.good
        if let invite = info.invite.flatMap({ Invite($0) }) {
            invites.take(invite, from: frame)
            if had != invites.good { queue.wake() }
        } else if invites.from == frame {
            invites.forget()
        }
    }

    // MARK: Invites from people

    enum Offer: Equatable { case ask, upToDate, another, photosWaiting(String) }

    func weigh(_ invite: Invite) -> Offer {
        if let mine = invites.invite, mine.sameFrame(as: invite) { return .upToDate }
        guard link.joined != nil || invites.invite != nil else { return .ask }
        return waitingPhotos.map { .photosWaiting($0) } ?? .another
    }

    /// The person said yes, or it is a newer one for the same frame.
    func use(_ invite: Invite) {
        if invites.invite?.sameFrame(as: invite) == true {
            invites.take(invite, from: invites.from)
        } else {
            link.leave()
            invites.take(invite, from: nil)
            queue.frameIs(Screen(), hangs: invite.hangs)
        }
        queue.wake()
    }

    /// A link was opened. It is read once and not kept.
    func open(_ url: URL) {
        let invite = Invite(url.absoluteString)
        sheet = nil // the same link again must show up again
        Task { sheet = .opened(invite) }
    }

    /// The window closes, and if this phone is new, its photos come next.
    func closeSheet() {
        startsNext = !started
        sheet = nil
    }

    func sheetIsGone() {
        if startsNext { start() }
        startsNext = false
    }

    /// Copies the picked photos one by one. A photo may have to come from iCloud first.
    func add(_ items: [PhotosPickerItem]) async {
        await add(items) { item in
            guard let picked = try await item.loadTransferable(type: PickedPhoto.self) else { throw PictureError.notAPhoto }
            return picked.url
        }
    }

    /// Photos that came through the phone's Share button. Call it whenever the app is opened.
    func takeShared() async {
        let files = inbox?.photos ?? []
        sharedPhotos = files.count
        // Without a frame they stay where they are until this phone has joined one.
        guard started else { return }
        await add(files) { $0 }
        sharedPhotos = inbox?.photos.count ?? 0
    }

    private func add<Item>(_ items: [Item], _ file: (Item) async throws -> URL) async {
        guard !items.isEmpty, copying == nil else { return }
        copying = (0, items.count)
        unreadable = 0
        path = [.toSend]
        for item in items {
            do {
                let url = try await file(item)
                defer { try? FileManager.default.removeItem(at: url) }
                try await queue.add(url, way: hangs)
            } catch {
                unreadable += 1
            }
            copying?.done += 1
        }
        copying = nil
    }
}

/// A copy of a photo from the phone's library, as it is stored there.
nonisolated struct PickedPhoto: Transferable {
    let url: URL

    static var transferRepresentation: some TransferRepresentation {
        FileRepresentation(importedContentType: .image) { received in
            let copy = URL.temporaryDirectory.appending(path: UUID().uuidString)
            try FileManager.default.copyItem(at: received.file, to: copy)
            return PickedPhoto(url: copy)
        }
    }
}
