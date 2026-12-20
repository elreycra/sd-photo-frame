import FrameKit
import SwiftUI
import UniformTypeIdentifiers

/// "Photo Frame" in the phone's share window. It copies the photos for the app and nothing
/// else. Apple does not let it open the app, so it says what to do next.
final class ShareController: UIViewController {
    private let state = ShareState()

    override func viewDidLoad() {
        super.viewDidLoad()
        let window = UIHostingController(rootView: ShareWindow(state: state) { [weak self] in
            self?.extensionContext?.completeRequest(returningItems: nil)
        })
        addChild(window)
        window.view.frame = view.bounds
        window.view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        view.addSubview(window.view)
        window.didMove(toParent: self)
        let things = (extensionContext?.inputItems as? [NSExtensionItem] ?? []).flatMap { $0.attachments ?? [] }
        Task { await copy(things) }
    }

    /// One at a time, so that little memory is needed.
    private func copy(_ things: [NSItemProvider]) async {
        let inbox = SharedInbox()
        state.total = things.count
        for thing in things {
            if !thing.hasItemConformingToTypeIdentifier(UTType.image.identifier) {
                state.others += 1
            } else if let inbox, await Self.copy(thing, to: inbox) {
                state.ready += 1
            } else {
                state.unreadable += 1
            }
        }
        state.done = true
    }

    private nonisolated static func copy(_ thing: NSItemProvider, to inbox: SharedInbox) async -> Bool {
        await withCheckedContinuation { next in
            // The file is gone when this block ends, so it is copied inside it.
            _ = thing.loadFileRepresentation(forTypeIdentifier: UTType.image.identifier) { file, _ in
                next.resume(returning: file.map { (try? inbox.put($0)) != nil } ?? false)
            }
        }
    }
}

@Observable final class ShareState {
    var total = 0
    var ready = 0
    var others = 0
    var unreadable = 0
    var done = false
}

private struct ShareWindow: View {
    let state: ShareState
    let close: () -> Void

    var body: some View {
        ScrollView {
            VStack(spacing: 20) {
                Image(systemName: state.done && state.ready > 0 ? "checkmark.circle.fill" : "photo.artframe")
                    .font(.system(size: 64)).foregroundStyle(accent).accessibilityHidden(true)
                if state.done {
                    Text(result).font(.title2.bold())
                    if state.others > 0 { Text(state.others == 1 ? "1 thing is not a photo, so it was left out." : "\(state.others) things are not photos, so they were left out.") }
                    if state.unreadable > 0 { Text(state.unreadable == 1 ? "1 photo could not be read." : "\(state.unreadable) photos could not be read.") }
                    Button(action: close) {
                        Text("Done").fontWeight(.semibold).frame(maxWidth: .infinity, minHeight: 54)
                            .foregroundStyle(Color(.systemBackground)).background(accent, in: .rect(cornerRadius: 14))
                    }
                } else {
                    ProgressView(value: Double(state.ready + state.others + state.unreadable), total: Double(max(1, state.total))) { Text("Copying your photos") }
                }
            }
            .font(.body)
            .multilineTextAlignment(.center)
            .padding(32)
        }
        .dynamicTypeSize(.large...)
    }

    private var result: String {
        switch state.ready {
        case 0: "There is no photo to send here."
        case 1: "1 photo is ready. Open Photo Frame to send it."
        default: "\(state.ready) photos are ready. Open Photo Frame to send them."
        }
    }

    /// The accent of app/shared/app-design.md.
    private var accent: Color {
        Color(uiColor: UIColor {
            $0.userInterfaceStyle == .dark ? UIColor(red: 0x7F / 255, green: 0xC4 / 255, blue: 0xBD / 255, alpha: 1)
                : UIColor(red: 0x1F / 255, green: 0x5F / 255, blue: 0x5B / 255, alpha: 1)
        })
    }
}
