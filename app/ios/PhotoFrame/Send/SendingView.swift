import FrameKit
import SwiftUI

/// One row per photo, with a clear end.
struct SendingView: View {
    @Environment(AppModel.self) private var app

    private var photos: [QueuedPhoto] { app.queue.sent }
    private var finished: Bool { photos.allSatisfy(\.isGone) }

    var body: some View {
        ScrollView {
            VStack(spacing: 12) {
                if SendNotices.any(app) {
                    SendNotices()
                } else if app.queue.outOfReach, !app.queue.waiting.isEmpty {
                    if app.invites.good == nil {
                        Notice(text: "Your frame is out of reach. The photos wait here. Open the app at home and they go by themselves.", icon: "wifi.slash")
                    }
                } else if !app.queue.waiting.isEmpty {
                    Text("If you leave the app, it goes on for about half a minute. The rest goes out when you open it again.").foregroundStyle(.secondary).multilineTextAlignment(.center)
                }
                if photos.isEmpty { Text("Nothing is being sent").foregroundStyle(.secondary).padding(.top, 60) }
                ForEach(photos) { Row(photo: $0) }
                if photos.contains(where: { $0.state == .onItsWay }) {
                    Text("The frame collects these by itself, usually within a few minutes. If it stays off for 30 days, they are deleted from the mailbox. Your own photos stay on your phone.")
                        .fixedSize(horizontal: false, vertical: true)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(.horizontal, 4)
                }
            }
            .padding(16)
        }
        .background(Color.wall)
        .safeAreaInset(edge: .bottom, spacing: 0) {
            if finished {
                Button("Done") {
                    app.queue.clearDone()
                    app.path = []
                }
                .buttonStyle(.largeMain).padding(16).background(.bar)
            }
        }
        .navigationTitle("Sending")
        .navigationBarTitleDisplayMode(.inline)
    }
}

private struct Row: View {
    @Environment(AppModel.self) private var app
    @Environment(\.dynamicTypeSize) private var textSize
    let photo: QueuedPhoto

    var body: some View {
        let layout = textSize.isAccessibilitySize ? AnyLayout(VStackLayout(alignment: .leading, spacing: 10)) : AnyLayout(HStackLayout(alignment: .top, spacing: 14))
        layout {
            QueuedPicture(photo: photo, file: app.queue.store.photo(photo.id), screen: app.queue.screen)
                .frame(width: 96, height: 84)
                .accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 8) {
                Label(words.text, systemImage: words.icon)
                    .fixedSize(horizontal: false, vertical: true)
                if let part = app.queue.progress[photo.id] { ProgressView(value: part) }
                if photo.isGone, photo.reduced {
                    Text("It was made a little smaller, because this phone could not manage the full size.").foregroundStyle(.secondary)
                }
                buttons
            }
            .frame(maxWidth: .infinity, minHeight: 84, alignment: .leading)
        }
        .padding(12)
        .background(Color(.systemBackground).opacity(0.8), in: .rect(cornerRadius: 14))
    }

    @ViewBuilder private var buttons: some View {
        switch photo.state {
        case .failed(let problem):
            if problem == .tooLarge, photo.fullSize {
                Button("Send it smaller") { app.queue.tryAgain(photo.id, smaller: true) }.buttonStyle(.large)
            } else if problem != .tooLarge {
                Button("Try again") { app.queue.tryAgain(photo.id) }.buttonStyle(.large)
            }
            Button("Do not send") { app.queue.remove(photo.id) }.frame(minHeight: Size.touch)
        case .waiting where app.queue.progress[photo.id] == nil:
            if waitsForHome { Button("Send a smaller one now") { app.queue.tryAgain(photo.id, smaller: true) }.buttonStyle(.large) }
            Button("Do not send") { app.queue.remove(photo.id) }.frame(minHeight: Size.touch)
        default:
            EmptyView()
        }
    }

    /// It keeps its full size, and the mailbox could take a smaller one at once.
    private var waitsForHome: Bool { photo.fullSize && !app.link.atHome && app.invites.good != nil }

    private var waiting: String {
        if waitsForHome { return "Waiting until you are home, because it keeps its full size" }
        if app.queue.outOfReach {
            if app.invites.good != nil { return "Waiting for the internet" }
            if app.link.joined != nil { return "Waiting for the frame. It goes out when you are home." }
        }
        return "Waiting"
    }

    private var words: (text: String, icon: String) {
        switch photo.state {
        case .done: return ("On the frame", "checkmark.circle.fill")
        case .onItsWay: return ("On its way", "paperplane.circle.fill")
        case .choosing, .waiting:
            guard let part = app.queue.progress[photo.id] else { return (waiting, "clock") }
            if part == 0 { return ("Getting it ready", "wand.and.rays") }
            return part < 1 ? ("Sending", "paperplane") : ("Almost done", "photo.artframe")
        case .failed(let problem):
            let icon = "exclamationmark.triangle"
            switch problem {
            case .cardFull: return ("The card in the frame is full. Delete photos there or put in a larger card.", icon)
            case .cardMissing: return ("The frame has no card it can use. Look at the frame's screen, it shows what to do.", icon)
            case .tooLarge: return ("This photo is too large for the frame.", icon)
            case .refused: return ("The frame cannot show this picture.", icon)
            case .unreadable: return ("This photo could not be read on this phone.", icon)
            }
        }
    }
}
