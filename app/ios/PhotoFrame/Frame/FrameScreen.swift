import FrameKit
import SwiftUI

/// The photos on the frame, loaded a hundred at a time.
@Observable final class FrameLibrary {
    private(set) var photos: [FramePhoto] = []
    private(set) var next: String?
    private(set) var loaded = false
    private(set) var busy = false
    @ObservationIgnored private let small = NSCache<NSString, UIImage>()

    func reload(_ client: FrameClient) async {
        guard !busy else { return }
        busy = true
        defer { busy = false }
        guard let page = try? await client.photos() else { return }
        photos = page.photos
        next = page.next
        loaded = true
    }

    func more(_ client: FrameClient, after last: FramePhoto) async {
        guard let from = next, last.id == photos.last?.id, !busy else { return }
        busy = true
        do {
            let page = try await client.photos(after: from)
            let known = Set(photos.map(\.id))
            photos += page.photos.filter { !known.contains($0.id) }
            next = page.next
            busy = false
        } catch FrameError.notFound { // the photo it should go on from was deleted
            busy = false
            await reload(client)
        } catch {
            busy = false
        }
    }

    func picture(_ photo: FramePhoto, _ client: FrameClient) async -> UIImage? {
        if let kept = small.object(forKey: photo.id as NSString) { return kept }
        guard let data = try? await client.picture(photo.id, small: true), let image = UIImage(data: data) else { return nil }
        small.setObject(image, forKey: photo.id as NSString)
        return image
    }

    func delete(_ photo: FramePhoto, _ client: FrameClient) async throws {
        try await client.delete(photo.id)
        photos.removeAll { $0.id == photo.id }
        // The list goes on from the last photo that is still there.
        if next == photo.id { next = photos.last?.id }
    }
}

/// What is on the frame. Only works at home.
struct FrameScreen: View {
    @Environment(AppModel.self) private var app
    @State private var library = FrameLibrary()
    @State private var open: FramePhoto?
    @State private var turning = Turning()

    var body: some View {
        Group {
            if app.link.joined == nil {
                InviteOnly()
            } else if app.link.refused {
                ScrollView { JoinAgainNotice().padding(16) }
            } else if let client = app.link.client, let status = app.link.status {
                content(client, status)
            } else {
                away
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Color.wall)
        .navigationTitle(app.link.joined?.name ?? "The frame")
        .navigationBarTitleDisplayMode(.inline)
        .task { await app.link.check() } // the last answer can be from before the last photo
        .toolbar {
            if app.link.joined != nil { ToolbarItem(placement: .primaryAction) { NavigationLink("Settings") { SettingsView() } } }
        }
    }

    private var away: some View {
        VStack(spacing: 16) {
            Image(systemName: "wifi.slash").font(.largeTitle)
            Text("Your frame is out of reach").font(.title2.bold())
            Text("This screen only works at home. Check that the frame is switched on and that this phone is on the same Wi-Fi.")
            ProgressView()
        }
        .multilineTextAlignment(.center)
        .padding(24)
    }

    private func content(_ client: FrameClient, _ status: FrameStatus) -> some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 16) {
                let broken = status.card.condition != .ok
                if broken { CardView(status: status) } // what needs attention comes first
                Text("Which way is your frame turned?").font(.title3.bold())
                TurnChoice(turning: turning)
                if !broken { CardView(status: status) }
                AwayRow(state: status.mailbox?.state)
                if library.photos.isEmpty {
                    Group {
                        if library.loaded || status.card.condition != .ok {
                            if status.card.condition == .ok { Text("There are no photos on the frame yet.") }
                        } else {
                            ProgressView()
                        }
                    }
                    .frame(maxWidth: .infinity)
                    .padding(.top, 40)
                }
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 104), spacing: 6)], spacing: 6) {
                    ForEach(Array(library.photos.enumerated()), id: \.element.id) { i, photo in
                        Button { open = photo } label: { Small(photo: photo, library: library, client: client) }
                            .buttonStyle(.plain)
                            .accessibilityLabel("Photo \(i + 1)")
                            .task { await library.more(client, after: photo) }
                    }
                }
                if library.busy, !library.photos.isEmpty { ProgressView().frame(maxWidth: .infinity) }
            }
            .padding(16)
        }
        .refreshable {
            await app.link.check()
            await library.reload(client)
        }
        .task(id: status.card) { await library.reload(client) }
        .sheet(item: $open) { photo in PhotoDetail(photo: photo, library: library, client: client) }
    }
}

/// For a phone that was invited and never joined at home. It can only send.
private struct InviteOnly: View {
    @Environment(AppModel.self) private var app

    var body: some View {
        ScrollView {
            VStack(spacing: 16) {
                Image(systemName: "photo.artframe").font(.largeTitle).accessibilityHidden(true)
                Text("This phone can send photos to the frame. To see its photos and settings, join it at home with the 6 digits.")
                    .multilineTextAlignment(.center)
                if app.invites.refused { SendNotices() }
                Button("Join at home") { app.sheet = .atHome }.buttonStyle(.largeMain)
                LeaveButton(question: "Leave this frame?", yes: "Leave",
                            after: "This phone forgets its invite. To send photos again you will need a new one, or the 6 digits on the frame.") { ask in
                    Button("Leave this frame", action: ask).buttonStyle(.largeDelete)
                }
            }
            .padding(24)
        }
    }
}

/// Asks before this phone forgets its frame. Not while photos are waiting for it.
struct LeaveButton<Label: View>: View {
    let question: String, yes: String, after: String
    @ViewBuilder let label: (_ ask: @escaping () -> Void) -> Label
    @Environment(AppModel.self) private var app
    @State private var asking = false
    @State private var waiting: String?

    var body: some View {
        label {
            waiting = app.waitingPhotos
            asking = waiting == nil
        }
        .alert(question, isPresented: $asking) {
            Button(yes, role: .destructive) { app.leave() }
            Button("Cancel", role: .cancel) {}
        } message: { Text(after) }
        .alert("Not yet", isPresented: Binding { waiting != nil } set: { if !$0 { waiting = nil } }) {
            Button("OK", role: .cancel) {}
        } message: { Text(waiting ?? "") }
    }
}

private struct CardView: View {
    let status: FrameStatus

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            switch status.card.condition {
            case .ok:
                let used = max(0, status.card.totalBytes - status.card.freeBytes)
                Text(status.card.photos == 1 ? "1 photo" : "\(status.card.photos) photos").font(.title3.bold())
                ProgressView(value: Double(used), total: Double(max(1, status.card.totalBytes)))
                    .accessibilityLabel("How full the card is")
                Text("\(size(status.card.freeBytes)) of \(size(status.card.totalBytes)) free on the card")
            case .missing: problem("There is no card in the frame. Put one in to see and send photos.")
            case .wrongFormat: problem("The card in your frame has to be prepared. Look at the frame's screen, it shows what to do.")
            case .unreadable: problem("The frame cannot read its card. Try taking it out and putting it back in.")
            case .waitingForButton: problem("The frame asks on its screen whether it may erase the card.")
            case .erasing: problem("The frame is erasing its card.")
            }
            if let skipped = status.skipped, !skipped.isEmpty {
                let n = skipped.reduce(0) { $0 + $1.count }
                VStack(alignment: .leading, spacing: 4) {
                    Label(n == 1 ? "1 file on the card cannot be shown:" : "\(n) files on the card cannot be shown:", systemImage: "info.circle")
                    ForEach(skipped, id: \.why) { Text("\($0.count) \(reason($0.why))").padding(.leading, 30) }
                }
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(14)
        .background(Color(.systemBackground).opacity(0.8), in: .rect(cornerRadius: 14))
    }

    private func problem(_ text: String) -> some View {
        Label(text, systemImage: "exclamationmark.triangle").fixedSize(horizontal: false, vertical: true)
    }

    private func size(_ bytes: Int64) -> String { bytes.formatted(.byteCount(style: .file)) }

    private func reason(_ why: String) -> String {
        switch why {
        case "heic": "in the HEIC format. Send them with this app instead"
        case "png": "in the PNG format. Send them with this app instead"
        case "other_type": "not a photo"
        case "damaged": "damaged"
        case "unsupported_jpeg": "a kind of JPEG the frame does not know"
        case "too_large": "too large"
        case "name_too_long": "with a name that is too long"
        case "unreadable": "could not be read"
        default: "other"
        }
    }
}

private struct Small: View {
    let photo: FramePhoto, library: FrameLibrary, client: FrameClient
    @State private var image: UIImage?

    var body: some View {
        Color.primary.opacity(0.08)
            .aspectRatio(1, contentMode: .fit)
            .overlay { if let image { Image(uiImage: image).resizable().scaledToFill() } }
            .clipShape(.rect(cornerRadius: 6))
            .contentShape(.rect)
            .task(id: photo.id) { image = await library.picture(photo, client) }
    }
}

private struct PhotoDetail: View {
    let photo: FramePhoto, library: FrameLibrary, client: FrameClient
    @Environment(AppModel.self) private var app
    @Environment(\.dismiss) private var dismiss
    @State private var image: UIImage?
    @State private var asking = false
    @State private var busy = false
    @State private var problem: String?

    var body: some View {
        NavigationStack {
            VStack(spacing: 16) {
                FrameView(way: app.hangs) { area in
                    ZStack {
                        Color.black
                        if let image { Image(uiImage: image).resizable().scaledToFit() } else { ProgressView().tint(.white) }
                    }
                }
                .accessibilityLabel("The photo on the frame")
                if let date = [photo.takenAt, photo.receivedAt].compactMap({ $0 }).first(where: { $0 > .init(timeIntervalSince1970: 0) }) {
                    Text(date.formatted(date: .long, time: .omitted))
                }
                if let problem { Notice(text: problem, icon: "exclamationmark.triangle") }
                Button { asking = true } label: { Label("Delete from the frame", systemImage: "trash") }
                    .buttonStyle(.largeDelete).disabled(busy)
            }
            .padding(16)
            .frame(maxHeight: .infinity)
            .background(Color.wall)
            .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Close") { dismiss() } } }
            .alert("Delete this photo from the frame?", isPresented: $asking) {
                Button("Delete", role: .destructive, action: delete)
                Button("Keep it", role: .cancel) {}
            } message: {
                Text("It is deleted from the card too. This cannot be undone.")
            }
        }
        .task {
            image = await library.picture(photo, client)
            // Shrunk while reading, because a photo at full size can be very large.
            if let data = try? await client.picture(photo.id, small: false) {
                let sharp = await Task.detached { () -> StoredImage? in
                    let file = URL.temporaryDirectory.appending(path: UUID().uuidString)
                    defer { try? FileManager.default.removeItem(at: file) }
                    guard (try? data.write(to: file)) != nil, let s = try? PhotoSource(url: file), let i = try? s.load(longest: 1600) else { return nil }
                    let r = Recipe(shape: .whole, way: .landscape, box: .whole)
                    let size = Geometry.pictureSize(s.size, r, screen: Screen(), limit: 1600)
                    return (try? PictureMaker.draw(i, photo: s.size, recipe: r, size: size)).map { StoredImage($0) }
                }.value
                if let sharp { image = UIImage(cgImage: sharp.image) }
            }
        }
    }

    private func delete() {
        busy = true
        problem = nil
        Task {
            do {
                try await library.delete(photo, client)
                dismiss()
                await app.link.check()
            } catch {
                problem = "The photo was not deleted. Please try again."
                busy = false
            }
        }
    }
}
