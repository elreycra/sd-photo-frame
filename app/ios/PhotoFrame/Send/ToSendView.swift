import FrameKit
import PhotosUI
import SwiftUI

/// Each photo as it will look on the frame, the suggested crop already applied.
struct ToSendView: View {
    @Environment(AppModel.self) private var app
    @Environment(\.dynamicTypeSize) private var textSize
    @State private var picked: [PhotosPickerItem] = []
    @State private var editing: QueuedPhoto?
    @State private var fullSize = false

    private var photos: [QueuedPhoto] { app.queue.choosing }

    var body: some View {
        ScrollView {
            VStack(spacing: 16) {
                if app.link.refused { JoinAgainNotice() }
                if let c = app.copying {
                    ProgressView(value: Double(c.done), total: Double(c.total)) { Text("Getting photo \(min(c.done + 1, c.total)) of \(c.total)") }
                        .font(.body)
                }
                if app.unreadable > 0 {
                    Notice(text: app.unreadable == 1 ? "One photo could not be read, so it is not here." : "\(app.unreadable) photos could not be read, so they are not here.",
                           icon: "exclamationmark.triangle", button: "OK") { app.unreadable = 0 }
                }
                if photos.isEmpty, app.copying == nil {
                    Text("No photos chosen yet").foregroundStyle(.secondary).padding(.top, 60)
                } else if !photos.isEmpty {
                    Text("Tap a photo to change it").foregroundStyle(.secondary)
                }
                LazyVGrid(columns: [GridItem(.adaptive(minimum: textSize.isAccessibilitySize ? 280 : 150), spacing: 16)], spacing: 16) {
                    ForEach(Array(photos.enumerated()), id: \.element.id) { i, photo in
                        Cell(photo: photo, number: i + 1) { editing = photo } remove: { app.queue.remove(photo.id) }
                    }
                }
                // With very large text it would cover the photos at the bottom.
                if textSize.isAccessibilitySize, !photos.isEmpty { sizeChoice }
            }
            .padding(16)
        }
        .background(Color.wall)
        .safeAreaInset(edge: .bottom, spacing: 0) { bottom }
        .navigationTitle("Photos to send")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar {
            ToolbarItem(placement: .primaryAction) {
                PhotosPicker("Add", selection: $picked, matching: .images, preferredItemEncoding: .current).disabled(app.copying != nil)
            }
        }
        .onChange(of: picked) { _, items in
            guard !items.isEmpty else { return }
            picked = []
            Task { await app.add(items) }
        }
        .fullScreenCover(item: $editing) { photo in
            EditorLoader(photo: photo) { recipe in
                if let recipe { app.queue.edit(photo.id, recipe) }
                editing = nil
            }
        }
    }

    /// Only offered at home, where large files can go straight to the frame.
    @ViewBuilder private var sizeChoice: some View {
        if app.link.atHome {
            Toggle(isOn: $fullSize) {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Keep full size")
                    Text("Larger files that look the same on the frame").foregroundStyle(.secondary)
                }
            }
            .frame(minHeight: Size.touch)
            .accessibilityIdentifier("keepFullSize")
        } else if fullSize {
            Label("These photos keep their full size. They wait until your frame is in reach.", systemImage: "info.circle")
                .fixedSize(horizontal: false, vertical: true)
        }
    }

    private var bottom: some View {
        VStack(spacing: 10) {
            if !textSize.isAccessibilitySize { sizeChoice }
            Button {
                app.queue.sendChosen(fullSize: fullSize)
                fullSize = false
                app.path = [.sending]
            } label: {
                Label(photos.count > 1 ? "Send \(photos.count) photos" : "Send", systemImage: "paperplane.fill")
            }
            .buttonStyle(.largeMain)
            .disabled(photos.isEmpty || app.copying != nil)
        }
        .padding(16)
        .background(.bar)
    }
}

private struct Cell: View {
    @Environment(AppModel.self) private var app
    let photo: QueuedPhoto, number: Int
    let edit: () -> Void, remove: () -> Void

    var body: some View {
        VStack(spacing: 0) {
            Button(action: edit) {
                QueuedPicture(photo: photo, file: app.queue.store.photo(photo.id), screen: app.queue.screen)
                    .aspectRatio(1.1, contentMode: .fit)
                    .contentShape(.rect)
            }
            .buttonStyle(.plain)
            .accessibilityLabel("Change photo \(number)")
            HStack(spacing: 0) {
                Button("Change", action: edit).frame(maxWidth: .infinity, minHeight: Size.touch).accessibilityHidden(true)
                Button("Remove", action: remove).frame(maxWidth: .infinity, minHeight: Size.touch).accessibilityLabel("Remove photo \(number)")
            }
            .lineLimit(1)
            .minimumScaleFactor(0.8)
        }
    }
}

/// Reads the small copy the editor draws from.
private struct EditorLoader: View {
    @Environment(AppModel.self) private var app
    let photo: QueuedPhoto
    let finish: (Recipe?) -> Void
    @State private var model: EditorModel?
    @State private var failed = false

    var body: some View {
        if let model {
            EditorView(model: model, finish: finish)
        } else {
            VStack(spacing: 16) {
                if failed {
                    Text("This photo could not be read.")
                    Button("Back") { finish(nil) }.buttonStyle(.large)
                } else {
                    ProgressView().controlSize(.large)
                }
            }
            .padding(24)
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .background(Color.wall)
            .task {
                let file = app.queue.store.photo(photo.id)
                let small = await Task.detached(priority: .userInitiated) { try? PhotoSource(url: file).load(longest: 2048) }.value
                guard let small else { return failed = true }
                model = EditorModel(photo: photo.size, small: small, screen: app.queue.screen, hangs: app.link.joined?.hangs,
                                    start: photo.suggested, current: photo.recipe)
            }
        }
    }
}
