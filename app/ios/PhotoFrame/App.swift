import FrameKit
import PhotosUI
import SwiftUI

@main struct PhotoFrameApp: App {
    var body: some Scene { WindowGroup { FirstLook() } }
}

/// Only for trying the editor. Step 2 replaces it with the real screens.
private struct FirstLook: View {
    @State private var picked: PhotosPickerItem?
    @State private var editing: EditorModel?
    @State private var problem = false

    var body: some View {
        VStack(spacing: 16) {
            PhotosPicker(selection: $picked, matching: .images, preferredItemEncoding: .current) {
                Label("Choose a photo", systemImage: "photo.on.rectangle")
            }
            .buttonStyle(.largeMain)
            if problem { Text("This photo could not be read.") }
        }
        .padding(24)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Color.wall)
        .onChange(of: picked) { _, item in
            guard let item else { return }
            picked = nil
            Task {
                do {
                    guard let data = try await item.loadTransferable(type: Data.self) else { throw PictureError.notAPhoto }
                    let url = FileManager.default.temporaryDirectory.appending(path: UUID().uuidString)
                    try data.write(to: url)
                    let source = try PhotoSource(url: url)
                    let small = try await Task.detached { try source.load(longest: 2048) }.value
                    let start = Geometry.suggest(source.size, way: .landscape, screen: Screen())
                    editing = EditorModel(photo: source.size, small: small, screen: Screen(), hangs: .landscape, start: start, current: start)
                } catch { problem = true }
            }
        }
        .fullScreenCover(item: $editing) { model in EditorView(model: model) { _ in editing = nil } }
    }
}

extension EditorModel: Identifiable {}
