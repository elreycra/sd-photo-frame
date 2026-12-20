import SwiftUI

@main struct PhotoFrameApp: App {
    @State private var app = AppModel()

    var body: some Scene {
        WindowGroup { RootView().environment(app) }
            .backgroundTask(.appRefresh(Background.name)) { await Background.later(app.queue) }
    }
}

/// Says only which screen is the first one. Everything that has to look at the frame or the
/// waiting list is in a view of its own below. If this view were drawn again with every answer
/// of the frame, the photo picker would stay open on iOS 17.5, see `PhotoChooser`.
private struct RootView: View {
    @Environment(AppModel.self) private var app

    var body: some View {
        // Not a Group: the windows would belong to the screen inside, which changes when this
        // phone joins.
        ZStack {
            if app.started { HomeView() } else { JoinView() }
        }
        .background { JoinWindow() }
        .background { Heartbeat() }
        // Never smaller than 17 points, however small the phone is set.
        .dynamicTypeSize(.large...)
        .onOpenURL { app.open($0) }
    }
}

/// The window over everything else, about joining.
private struct JoinWindow: View {
    @Environment(AppModel.self) private var app

    var body: some View {
        @Bindable var app = app
        Color.clear.sheet(item: $app.sheet, onDismiss: { app.sheetIsGone() }) { what in
            Group {
                switch what {
                case .atHome: JoinView(over: true)
                case .newInvite: JoinView(over: true, first: .invite)
                case .opened(let invite): JoinView(over: true, first: invite.map { .ask($0) } ?? .broken)
                }
            }
            .dynamicTypeSize(.large...)
        }
    }
}

/// What goes on for as long as the app is open, and what happens when it is left.
private struct Heartbeat: View {
    @Environment(AppModel.self) private var app
    @Environment(\.scenePhase) private var phase

    var body: some View {
        Color.clear
            .task(id: Watching(open: phase == .active, frame: app.link.joined?.id)) {
                guard phase == .active else { return }
                app.queue.wake()
                await app.link.watch()
            }
            .task(id: phase) { if phase == .active { await app.takeShared() } }
            .onChange(of: phase) { _, now in if now == .background { Background.goOn(app.queue) } }
            // Sending stops when the phone goes to sleep, so it stays awake until it is done.
            .onChange(of: app.queue.isSending) { _, on in UIApplication.shared.isIdleTimerDisabled = on }
    }

    private struct Watching: Equatable { var open: Bool, frame: String? }
}
