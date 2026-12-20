import FrameKit
import PhotosUI
import SwiftUI

/// The first screen once a frame is joined: choose photos, or look at the frame.
struct HomeView: View {
    @Environment(AppModel.self) private var app
    @State private var newest: UIImage?

    var body: some View {
        @Bindable var app = app
        NavigationStack(path: $app.path) {
            ScrollView {
                VStack(spacing: 16) {
                    FrameView(way: app.hangs) { _ in
                        ZStack {
                            Color.black
                            if let newest { Image(uiImage: newest).resizable().scaledToFit() }
                        }
                    }
                    .frame(height: 260)
                    .accessibilityHidden(true)
                    .padding(.bottom, 4)

                    if SendNotices.any(app) { SendNotices() } else { reach }

                    Button { app.choosePhotos() } label: { Label("Choose photos", systemImage: "photo.on.rectangle.angled") }
                    .buttonStyle(.largeMain)
                    .disabled(app.copying != nil)

                    if !app.queue.choosing.isEmpty {
                        NavigationLink(value: AppModel.Place.toSend) {
                            Label("Photos to send (\(app.queue.choosing.count))", systemImage: "square.and.arrow.up.on.square")
                        }
                        .buttonStyle(.large)
                    }
                    if !app.queue.sent.isEmpty {
                        NavigationLink(value: AppModel.Place.sending) { Label(sendingTitle, systemImage: "paperplane") }.buttonStyle(.large)
                    }
                    NavigationLink(value: AppModel.Place.frame) { Label(app.link.joined == nil ? "About the frame" : "Photos on the frame", systemImage: "photo.artframe") }.buttonStyle(.large)
                }
                .padding(20)
                .frame(maxWidth: 560)
                .frame(maxWidth: .infinity)
            }
            .background(Color.wall)
            .navigationTitle(app.link.joined?.name ?? "")
            .navigationBarTitleDisplayMode(.inline)
            .navigationDestination(for: AppModel.Place.self) { place in
                switch place {
                case .toSend: ToSendView()
                case .sending: SendingView()
                case .frame: FrameScreen()
                case .away: AwayScreen()
                }
            }
        }
        .background { PhotoChooser() }
        .task(id: Newest(count: app.link.status?.card.photos, home: app.path.isEmpty)) { await loadNewest() }
    }

    private struct Newest: Equatable { var count: Int?, home: Bool }

    private var reach: some View {
        let (text, icon) = if app.link.atHome { ("Your frame is ready", "checkmark.circle") }
            else if app.link.joined == nil { ("Photos you send go to the frame by themselves.", "paperplane") }
            else if app.invites.good != nil { ("You are not at home. Photos you send go to your frame by themselves.", "paperplane") }
            else { ("Your frame is out of reach. You can still choose photos. They go when you are home.", "wifi.slash") }
        return Label(text, systemImage: icon)
            .multilineTextAlignment(.leading)
            .accessibilityIdentifier("reach")
    }

    private var sendingTitle: String {
        let waiting = app.queue.waiting.count
        if waiting > 0 { return "Sending (\(waiting) to go)" }
        guard app.queue.sent.allSatisfy(\.isGone) else { return "Some photos were not sent" }
        return app.queue.sent.allSatisfy { $0.state == .done } ? "All photos are on the frame" : "All photos were sent"
    }

    private func loadNewest() async {
        guard app.path.isEmpty, let client = app.link.client, let n = app.link.status?.card.photos else { return }
        guard n > 0 else { return newest = nil }
        if let first = try? await client.photos(limit: 1).photos.first, let data = try? await client.picture(first.id, small: true) {
            newest = UIImage(data: data)
        }
    }
}

/// The phone's own photo picker, the only one in the app. `AppModel.choosePhotos` opens it.
///
/// It is a view of its own on purpose. On iOS 17.5 the picker forgets the chosen photos and
/// stays open when the view it belongs to is drawn again just before *Add* is tapped. The
/// start screen is drawn again every time the frame says how it is. This view is not.
private struct PhotoChooser: View {
    @Environment(AppModel.self) private var app

    var body: some View {
        @Bindable var app = app
        Color.clear
            .photosPicker(isPresented: $app.choosing, selection: $app.picked, matching: .images, preferredItemEncoding: .current)
            .onChange(of: app.picked) { _, items in
                if !items.isEmpty { Task { await app.add(items) } }
            }
    }
}
