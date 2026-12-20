import SwiftUI

@main struct PhotoFrameApp: App {
    @State private var app = AppModel()

    var body: some Scene {
        WindowGroup { RootView().environment(app) }
    }
}

private struct RootView: View {
    @Environment(AppModel.self) private var app
    @Environment(\.scenePhase) private var phase

    var body: some View {
        @Bindable var app = app
        Group {
            if app.started { HomeView() } else { JoinView() }
        }
        .sheet(isPresented: $app.joiningAgain) { JoinView(again: true).dynamicTypeSize(.large...) }
        // Never smaller than 17 points, however small the phone is set.
        .dynamicTypeSize(.large...)
        .task(id: Watching(open: phase == .active, frame: app.link.joined?.id)) {
            guard phase == .active else { return }
            app.queue.wake()
            await app.link.watch()
        }
        // Sending stops when the phone goes to sleep, so it stays awake until it is done.
        .onChange(of: app.queue.isSending) { _, on in UIApplication.shared.isIdleTimerDisabled = on }
    }

    private struct Watching: Equatable { var open: Bool, frame: String? }
}
