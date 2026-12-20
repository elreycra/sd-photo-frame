import FrameKit
import SwiftUI

// Joining with an invite, for someone who is not where the frame is. The words are from
// app/shared/sending-from-away.md.

/// Scan or paste. Both are safer than the button on the mailbox's page, so both are always here.
struct InviteWays: View {
    let scan: () -> Void
    let found: (Invite) -> Void
    @Environment(AppModel.self) private var app
    @State private var wrong = false

    var body: some View {
        Image(systemName: "envelope.open").font(.system(size: 56)).foregroundStyle(Color.accentColor).padding(.top, 24).accessibilityHidden(true)
        Text("Use your invite").font(.title.bold()).multilineTextAlignment(.center)
        Text("The owner of the frame can show you a code, or send you a link.").multilineTextAlignment(.center)
        ScanButton(title: "Scan the code", instead: "Please paste the link.", scan: scan)
        VStack(spacing: 12) {
            Text("Or paste the link").font(.headline)
            Text("Copy the link from the message you got. Then tap Paste.").multilineTextAlignment(.center)
            // The system's own button, so the phone does not ask for permission.
            PasteButton(payloadType: String.self) { texts in
                let invite = texts.lazy.compactMap { Self.find(in: $0) }.first
                Task { @MainActor in
                    wrong = invite == nil
                    if let invite { found(invite) }
                }
            }
            .controlSize(.large)
            .buttonBorderShape(.roundedRectangle)
            if wrong { Notice(text: InviteWords.bad, icon: "exclamationmark.triangle") }
        }
        .padding(16)
        .frame(maxWidth: .infinity)
        .background(Color(.systemBackground).opacity(0.8), in: .rect(cornerRadius: 14))
    }

    /// People copy the whole message as often as only the link.
    nonisolated static func find(in text: String) -> Invite? {
        Invite(text) ?? text.split(whereSeparator: \.isWhitespace).lazy.compactMap { Invite(String($0)) }.first
    }
}

enum InviteWords {
    static let bad = "That is not a complete invite. Copy the whole link from the message and try again."
    static let notForScan = "That is not an invite."
}

/// Always asks first, because any web page or message can open such a link.
struct InviteQuestion: View {
    let invite: Invite
    let yes: () -> Void, no: () -> Void
    @Environment(AppModel.self) private var app
    /// Looked at once, so the question does not change while it is being answered.
    @State private var offer: AppModel.Offer?

    var body: some View {
        Group {
            switch offer {
            case nil: ProgressView()
            case .ask:
                title("Send photos to this frame?")
                Button("Yes, connect", action: accept).buttonStyle(.largeMain)
                Button("No", action: no).buttonStyle(.large)
            case .another:
                let name = app.link.joined?.name
                title(name.map { "This phone sends to \($0). Send to the other frame instead?" } ?? "This phone already sends to a frame. Send to the other frame instead?")
                Button("Use the other frame", action: accept).buttonStyle(.largeMain)
                Button("Keep this one", action: no).buttonStyle(.large)
            case .upToDate:
                tick
                Text("Your invite is up to date.").font(.title.bold()).multilineTextAlignment(.center)
                Button("Done", action: no).buttonStyle(.largeMain)
            case .photosWaiting(let text):
                title(text)
                Button("OK", action: no).buttonStyle(.largeMain)
            }
        }
        .onAppear {
            guard offer == nil else { return }
            offer = app.weigh(invite)
            if offer == .upToDate { app.use(invite) }
        }
    }

    private func accept() {
        app.use(invite)
        yes()
    }

    @ViewBuilder private func title(_ text: String) -> some View {
        FrameView(way: invite.hangs) { _ in
            Image(systemName: "photo").resizable().scaledToFit().padding(24).foregroundStyle(.white.opacity(0.35))
        }
        .frame(height: 200)
        .accessibilityHidden(true)
        Text(text).font(.title2.bold()).multilineTextAlignment(.center)
        Text(invite.mailbox.name).font(.footnote).foregroundStyle(.secondary).multilineTextAlignment(.center)
    }
}

struct BadInvite: View {
    let next: () -> Void

    var body: some View {
        Image(systemName: "exclamationmark.triangle").font(.system(size: 56)).padding(.top, 24).accessibilityHidden(true)
        Text(InviteWords.bad).font(.title3).multilineTextAlignment(.center)
        Button("Continue", action: next).buttonStyle(.largeMain)
    }
}

struct ConnectedAway: View {
    /// This phone is new, so its photos come next.
    let choose: Bool
    let next: () -> Void
    @Environment(AppModel.self) private var app

    var body: some View {
        tick
        Text("You're connected").font(.title.bold()).multilineTextAlignment(.center)
        Text("Photos you send go to the frame by themselves.").multilineTextAlignment(.center)
        Button(!choose ? "Done" : app.sharedPhotos > 0 ? "Show my photos" : "Choose photos", action: next).buttonStyle(.largeMain)
    }
}

@MainActor private var tick: some View {
    Image(systemName: "checkmark.circle.fill").font(.system(size: 72)).foregroundStyle(Color.accentColor).padding(.top, 40).accessibilityHidden(true)
}
