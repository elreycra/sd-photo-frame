import CoreTransferable
import FrameKit
import PhotosUI
import SwiftUI

/// Everything the screens share.
@Observable final class AppModel {
    enum Place: Hashable { case toSend, sending, frame }

    let link: FrameLink
    let queue: SendQueue
    var path: [Place] = []
    /// The first time, "You're connected" stays until the person goes on.
    private(set) var started: Bool
    /// Whether the phone's photo picker is open, and what was picked in it the last time.
    var choosing = false
    var picked: [PhotosPickerItem] = []
    /// Whether a frame that forgot this phone is being joined again.
    var joiningAgain = false
    /// The person wanted to scan, but the camera is missing or not allowed.
    var noCamera = false
    /// Photos being copied from the phone's library: how many, and how many are done.
    private(set) var copying: (done: Int, total: Int)?
    /// How many could not be read the last time.
    var unreadable = 0

    init() {
        #if DEBUG
        if Trial.fresh { Self.forgetEverything() }
        #endif
        let link = FrameLink()
        let folder = URL.applicationSupportDirectory.appending(path: "Waiting")
        // Without its folder the list still works until the app is closed.
        let store = (try? QueueStore(folder: folder)) ?? (try! QueueStore(folder: .temporaryDirectory.appending(path: "Waiting")))
        self.link = link
        started = link.joined != nil
        queue = SendQueue(store: store, routes: [HomeRoute { await link.client }], screen: link.joined?.screen ?? Screen())
        link.back = { [queue] in queue.wake() }
        link.told = { [queue] in queue.frameIs($0.screen, hangs: $0.hangs) }
        queue.wake()
    }

    #if DEBUG
    /// For the screen tests.
    private static func forgetEverything() {
        for key in ["frame", Turning.told] { UserDefaults.standard.removeObject(forKey: key) }
        try? FileManager.default.removeItem(at: URL.applicationSupportDirectory.appending(path: "Waiting"))
    }
    #endif

    /// From "You're connected" straight to the phone's photos.
    func start() {
        started = true
        choosePhotos()
    }

    /// Opens the phone's photo picker. The old choice is cleared here and nowhere else:
    /// changing it while the picker closes can keep the picker open.
    func choosePhotos() {
        picked = []
        choosing = true
    }

    func leave() {
        path = []
        link.leave()
        started = false
    }

    /// Which way the frame is turned, as far as we know.
    var hangs: FrameWay { link.joined?.hangs ?? .landscape }

    /// Copies the picked photos one by one. A photo may have to come from iCloud first.
    func add(_ items: [PhotosPickerItem]) async {
        guard !items.isEmpty, copying == nil else { return }
        copying = (0, items.count)
        unreadable = 0
        path = [.toSend]
        for item in items {
            do {
                guard let picked = try await item.loadTransferable(type: PickedPhoto.self) else { throw PictureError.notAPhoto }
                defer { try? FileManager.default.removeItem(at: picked.url) }
                try await queue.add(picked.url, way: hangs)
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
