import SwiftUI

/// Something the person should know, in plain words, with a way to fix it if there is one.
struct Notice: View {
    let text: String
    var icon = "info.circle"
    var button: String?
    var action: () -> Void = {}

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label(text, systemImage: icon)
                .font(.body)
                .fixedSize(horizontal: false, vertical: true)
                .frame(maxWidth: .infinity, alignment: .leading)
            if let button { Button(button, action: action).buttonStyle(.large) }
        }
        .padding(14)
        .background(Color(.systemBackground).opacity(0.8), in: .rect(cornerRadius: 14))
    }
}

/// Asks to join again, when the frame does not know this phone any more.
struct JoinAgainNotice: View {
    @Environment(AppModel.self) private var app

    var body: some View {
        Notice(text: "Your frame does not know this phone any more. "
               + (app.invites.good == nil ? "Your photos are safe and will wait." : "Photos still go there from anywhere. Please join again the next time you are home."),
               icon: "exclamationmark.triangle", button: "Join again") { app.sheet = .atHome }
    }
}

/// Everything that stops photos and that the person should know about, on every screen that
/// is about sending. Nothing when all is well.
struct SendNotices: View {
    @Environment(AppModel.self) private var app

    static func any(_ app: AppModel) -> Bool {
        app.link.refused || app.queue.needsJoin || app.invites.refused || app.queue.mailboxFull
    }

    var body: some View {
        if app.link.refused || app.queue.needsJoin { JoinAgainNotice() }
        if app.invites.refused {
            if app.link.joined == nil {
                Notice(text: "This invite does not work any more. Ask the owner of the frame for a new one.", icon: "exclamationmark.triangle",
                       button: "I have a new invite") { app.sheet = .newInvite }
            } else {
                Notice(text: "Sending from away has stopped. Your photos go out the next time you are home.", icon: "exclamationmark.triangle")
            }
        } else if app.queue.mailboxFull {
            Notice(text: "The mailbox is full. We try again every 10 minutes. It empties when the frame is on.", icon: "tray.full")
        }
    }
}
