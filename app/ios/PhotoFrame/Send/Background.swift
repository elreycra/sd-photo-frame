import BackgroundTasks
import FrameKit
import UIKit

/// Goes on sending after the person has left the app, for as long as iOS allows: about half
/// a minute at once, and a little more now and then when the phone has time. What is not
/// done by then waits safely and goes out when the app is opened.
enum Background {
    static let name = "sending"

    /// Call it when the app goes to the background.
    static func goOn(_ queue: SendQueue) {
        askForMore(queue)
        guard queue.isWorking else { return }
        var task = UIBackgroundTaskIdentifier.invalid
        func end() {
            UIApplication.shared.endBackgroundTask(task)
            task = .invalid
        }
        // When the time is over the phone stops the app, and a broken upload is tried again.
        task = UIApplication.shared.beginBackgroundTask(withName: name) { end() }
        Task {
            while queue.isWorking, task != .invalid { try? await Task.sleep(for: .milliseconds(200)) }
            end()
        }
    }

    /// The phone gave some time, perhaps hours later.
    static func later(_ queue: SendQueue) async {
        askForMore(queue)
        queue.wake()
        while queue.isWorking, !Task.isCancelled { try? await Task.sleep(for: .milliseconds(200)) }
    }

    /// iOS decides when, and whether at all.
    private static func askForMore(_ queue: SendQueue) {
        guard !queue.waiting.isEmpty else { return BGTaskScheduler.shared.cancelAllTaskRequests() }
        let request = BGAppRefreshTaskRequest(identifier: name)
        request.earliestBeginDate = .now + 15 * 60
        try? BGTaskScheduler.shared.submit(request) // not possible in a simulator
    }
}
