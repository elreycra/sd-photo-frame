import FrameKit
import SwiftUI

/// One line on the Frame screen, with the way to all of it. The buttons have a page of their
/// own, because they would push the photos off the screen.
struct AwayRow: View {
    let state: MailboxInfo.State?

    var body: some View {
        NavigationLink(value: AppModel.Place.away) {
            HStack(spacing: 12) {
                VStack(alignment: .leading, spacing: 4) {
                    Text("Sending from away").font(.body.bold())
                    Label(words.text, systemImage: words.icon).foregroundStyle(.secondary)
                }
                Spacer(minLength: 0)
                Image(systemName: "chevron.right").foregroundStyle(.secondary).accessibilityHidden(true)
            }
            .multilineTextAlignment(.leading)
            .padding(14)
            .frame(minHeight: Size.touch)
            .background(Color(.systemBackground).opacity(0.8), in: .rect(cornerRadius: 14))
            .contentShape(.rect)
        }
        .buttonStyle(.plain)
    }

    private var words: (text: String, icon: String) {
        switch state {
        case .ok: ("On", "checkmark.circle")
        case .unreachable: ("The frame cannot reach the mailbox", "exclamationmark.triangle")
        case .wrongPassword: ("The mailbox needs its password again", "exclamationmark.triangle")
        case .off, nil: ("Off", "paperplane")
        }
    }
}

/// Setting up the owner's mailbox, and the invite. Only works at home. What each state shows
/// and every word is from app/shared/sending-from-away.md.
struct AwayScreen: View {
    @Environment(AppModel.self) private var app
    @Environment(\.openURL) private var openURL
    @State private var info: MailboxInfo?
    /// The frame has never heard of a mailbox.
    @State private var tooOld = false
    @State private var sheet: Sheet?
    @State private var asking: Question?
    @State private var busy = false
    @State private var good: String?
    @State private var problem: String?

    /// Whether this phone has read that an invite is like a key.
    static let told = "toldAboutInvites"
    private static let guide = URL(string: "https://github.com/elreycra/sd-photo-frame/blob/main/mailbox/README.md")!

    private enum Sheet: String, Identifiable { case form, code; var id: Self { self } }
    private enum Question { case trust(then: () -> Void), reset, off }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 16) { parts }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(20)
        }
        .background(Color.wall)
        .navigationTitle("Sending from away")
        .navigationBarTitleDisplayMode(.inline)
        .task(id: app.link.status?.mailbox?.state) {
            while !Task.isCancelled {
                await load()
                try? await Task.sleep(for: .seconds(30))
            }
        }
        .sheet(item: $sheet) { what in
            Group {
                switch what {
                case .form: FormSheet { worked($0) }
                case .code: CodeSheet(link: info?.invite ?? "")
                }
            }
            .dynamicTypeSize(.large...)
        }
        .alert(title, isPresented: Binding { asking != nil } set: { if !$0 { asking = nil } }, presenting: asking) { question in
            switch question {
            case .trust(let next):
                Button("Continue") {
                    UserDefaults.standard.set(true, forKey: Self.told)
                    next()
                }
            case .reset: Button("Make a new invite", role: .destructive, action: reset)
            case .off: Button("Turn off", role: .destructive, action: turnOff)
            }
            Button("Cancel", role: .cancel) {}
        } message: { question in
            switch question {
            case .trust: Text("Anyone with this invite can send photos to your frame. Give it only to people you trust.")
            case .reset: Text("Old invites stop working, and every phone has to join again. Photos already on the frame stay.")
            case .off: Text("Nobody can send from away any more. Photos that are still in the mailbox are deleted.")
            }
        }
    }

    @ViewBuilder private var parts: some View {
        Group {
            if !app.link.atHome { Label("Your frame is out of reach. This can only be changed at home.", systemImage: "wifi.slash") }
            if let good { Label(good, systemImage: "checkmark.circle") }
            if let problem { Label(problem, systemImage: "exclamationmark.triangle").fixedSize(horizontal: false, vertical: true) }
            if tooOld {
                Text("Your frame needs newer software for this.")
            } else if let info {
                content(info).disabled(busy || !app.link.atHome)
                if busy { ProgressView().frame(maxWidth: .infinity) }
            } else {
                ProgressView().frame(maxWidth: .infinity)
            }
        }
    }

    private var title: String {
        switch asking {
        case .reset: "Make a new invite?"
        case .off: "Turn off sending from away?"
        default: "An invite is like a key"
        }
    }

    @ViewBuilder private func content(_ info: MailboxInfo) -> some View {
        switch info.state {
        case .off:
            Text("Family can send photos from anywhere. You need a mailbox of your own for that. It is free, and you set it up once on a computer.")
                .fixedSize(horizontal: false, vertical: true)
            Button("How to get a mailbox") { openURL(Self.guide) }.buttonStyle(.large)
            Button("Connect my mailbox") { sheet = .form }.buttonStyle(.largeMain)
        case .ok:
            // Drawn again every half minute, so "2 minutes ago" stays true.
            TimelineView(.periodic(from: .now, by: 30)) { _ in
                Text(info.lastCheck.map { "On. Last checked \(Self.ago($0))." } ?? "On.")
            }
            buttons
        case .unreachable:
            Text("The frame cannot reach the mailbox. Photos from away wait there. Check that your home has internet.").fixedSize(horizontal: false, vertical: true)
            buttons
        case .wrongPassword:
            Text("The mailbox did not accept the frame. Type its address and password again.").fixedSize(horizontal: false, vertical: true)
            MailboxForm(address: info.url ?? "") { worked($0) }
        }
    }

    @ViewBuilder private var buttons: some View {
        Button { give(share) } label: { Label("Share the invite", systemImage: "square.and.arrow.up") }.buttonStyle(.largeMain)
        Button { give { sheet = .code } } label: { Label("Show a code to scan", systemImage: "qrcode") }.buttonStyle(.large)
        Button("Make a new invite") { asking = .reset }.buttonStyle(.large)
        Button("Turn off") { asking = .off }.buttonStyle(.largeDelete)
    }

    private static func ago(_ date: Date) -> String {
        Date.now.timeIntervalSince(date) < 60 ? "just now" : date.formatted(.relative(presentation: .numeric, unitsStyle: .wide))
    }

    /// The first time, the person reads that an invite is like a key.
    private func give(_ invite: @escaping () -> Void) {
        if UserDefaults.standard.bool(forKey: Self.told) { invite() } else { asking = .trust(then: invite) }
    }

    private func share() {
        ShareWindow.open("With this you can send photos to our picture frame. Install the SD Photo Frame app, then open this link: \(info?.invite ?? "")")
    }

    // MARK: Talking to the frame

    private func got(_ new: MailboxInfo) {
        info = new
        if let id = app.link.joined?.id { app.keep(new, from: id) }
    }

    private func load() async {
        guard !busy, let client = app.link.client else { return }
        do {
            let new = try await client.mailbox()
            if !busy { got(new) }
        } catch FrameError.notFound { tooOld = true } catch {}
    }

    private func worked(_ new: MailboxInfo) {
        sheet = nil
        problem = nil
        got(new)
        good = "Sending from away is on."
    }

    private func reset() {
        change {
            try await app.link.resetInvite()
            // The old token is gone, so from here only the new one works.
            guard let client = app.link.client else { return }
            got(try await client.mailbox())
            good = "There is a new invite. Share it with everyone who may send photos."
        } failed: { error in
            [.mailboxUnreachable, .mailboxPassword].contains(error as? FrameError)
                ? "Nothing has changed. The frame could not reach the mailbox, so old invites still work."
                : "Your frame did not answer. Try again in a moment."
        }
    }

    private func turnOff() {
        change {
            guard let client = app.link.client else { throw FrameError.noAnswer }
            try await client.disconnectMailbox()
            got(MailboxInfo(state: .off))
        } failed: { _ in "Your frame did not answer. Try again in a moment." }
    }

    private func change(_ work: @escaping () async throws -> Void, failed: @escaping (Error) -> String) {
        busy = true
        (good, problem) = (nil, nil)
        Task {
            do { try await work() } catch { problem = failed(error) }
            busy = false
            await app.link.check()
        }
    }
}

/// Asks for the address and password of the owner's mailbox. The password goes to the frame
/// and is not kept here.
private struct MailboxForm: View {
    @Environment(AppModel.self) private var app
    @State var address = ""
    let done: (MailboxInfo) -> Void
    @State private var password = ""
    @State private var shown = false
    @State private var busy = false
    @State private var problem: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("Address")
            field { TextField("photo-mailbox.ana.workers.dev", text: $address).keyboardType(.URL).accessibilityLabel("Address of the mailbox") }
            Text("Password")
            field {
                HStack {
                    // Both stay in place. If the hidden one went away, the phone would offer to
                    // save the password as soon as somebody presses Show, right or wrong.
                    ZStack {
                        SecureField("", text: $password).opacity(shown ? 0 : 1).allowsHitTesting(!shown).accessibilityHidden(shown)
                        TextField("", text: $password).opacity(shown ? 1 : 0).allowsHitTesting(shown).accessibilityHidden(!shown)
                    }
                    .accessibilityLabel("Password of the mailbox")
                    Button(shown ? "Hide" : "Show") { shown.toggle() }.frame(minHeight: Size.touch).accessibilityLabel(shown ? "Hide the password" : "Show the password")
                }
            }
            if let problem { Notice(text: problem, icon: "exclamationmark.triangle") }
            if busy {
                ProgressView("Connecting. This can take half a minute.").frame(maxWidth: .infinity)
            } else {
                Button("Connect", action: connect).buttonStyle(.largeMain).disabled(address.isEmpty || password.isEmpty)
            }
        }
        .disabled(busy)
    }

    private func field(_ inside: () -> some View) -> some View {
        inside()
            .textInputAutocapitalization(.never)
            .autocorrectionDisabled()
            .submitLabel(.done)
            .padding(.horizontal, 14)
            .frame(minHeight: 54)
            .background(Color(.systemBackground), in: .rect(cornerRadius: 12))
            .overlay { RoundedRectangle(cornerRadius: 12).strokeBorder(Color.primary.opacity(0.2)) }
    }

    private func connect() {
        guard let mailbox = MailboxAddress(typed: address) else { return problem = Self.badAddress }
        guard let client = app.link.client else { return }
        let word: String
        switch MailboxPassword.read(password) {
        case .success(let p): word = p
        case .failure(.short): return problem = "The password has at least 16 characters."
        case .failure(.long): return problem = "The password has at most 200 characters."
        case .failure(.strange): return problem = "Use only letters without accents, digits and normal signs."
        }
        busy = true
        problem = nil
        Task {
            do {
                let info = try await client.connect(mailbox, password: word)
                password = ""
                done(info)
            } catch {
                problem = switch error as? FrameError {
                case .badRequest: Self.badAddress
                case .mailboxUnreachable: "The mailbox did not answer. Check the address, and that your home has internet. After several wrong passwords, wait a minute."
                case .mailboxPassword: "The mailbox says that this is not its password."
                case .notFound: "Your frame needs newer software for this."
                default: "Your frame did not answer. Try again in a moment."
                }
            }
            busy = false
        }
    }

    private static let badAddress = "That does not look like a mailbox address. It looks like https://photo-mailbox.ana.workers.dev"
}

private struct FormSheet: View {
    let done: (MailboxInfo) -> Void
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            ScrollView { MailboxForm(done: done).padding(20) }
                .background(Color.wall)
                .navigationTitle("Connect my mailbox")
                .navigationBarTitleDisplayMode(.inline)
                .toolbar { ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } } }
        }
    }
}

/// The invite as a code, as large as it fits. Black on white, also in dark mode.
private struct CodeSheet: View {
    let link: String
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        VStack(spacing: 20) {
            Text("Scan this with the SD Photo Frame app on the other phone.").font(.title3.bold()).multilineTextAlignment(.center)
                .fixedSize(horizontal: false, vertical: true)
            if let code = CodeImage.make(link) {
                Image(decorative: code, scale: 1).interpolation(.none).resizable().scaledToFit()
                    .accessibilityElement().accessibilityLabel("The code to scan").accessibilityAddTraits(.isImage)
            }
            Button("Done") { dismiss() }.buttonStyle(.largeMain)
        }
        .padding(24)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.white)
        .environment(\.colorScheme, .light)
    }
}

/// The phone's own window for sharing. It opens by itself and not inside a window of ours,
/// because there its cross does nothing.
@MainActor private enum ShareWindow {
    static func open(_ text: String) {
        let windows = UIApplication.shared.connectedScenes.compactMap { ($0 as? UIWindowScene)?.keyWindow }
        guard let root = windows.first?.rootViewController else { return }
        Task {
            // The question before it may still be closing.
            for _ in 0..<40 where root.presentedViewController != nil { try? await Task.sleep(for: .milliseconds(50)) }
            root.present(UIActivityViewController(activityItems: [text], applicationActivities: nil), animated: true)
        }
    }
}
