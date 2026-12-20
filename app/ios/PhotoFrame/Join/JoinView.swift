import FrameKit
import SwiftUI

/// Finds the frame and swaps the 6 digits it shows for a token, or takes an invite. Made for
/// people who do not know what an address is, so it looks by itself and every problem says
/// what to do next.
struct JoinView: View {
    /// In a window over the app, and not the first screen.
    private let over: Bool
    @Environment(AppModel.self) private var app
    @State private var steps: [Step]
    /// Goes straight on to the only frame there is, but only once. Back must stay possible.
    @State private var goesOn = true
    /// The frame this phone had before, when it joins again.
    @State private var before: String?

    enum Step: Hashable {
        case why, look, digits(FrameAddress, name: String?), scan, turn, connected
        case invite, scanInvite, ask(Invite), broken, connectedAway
    }

    init(over: Bool = false, first: Step = .why) {
        self.over = over
        _steps = State(initialValue: [first])
    }

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(spacing: 20) {
                    switch steps.last ?? .why {
                    case .why: Why(next: { steps.append(.look) }, invited: { steps.append(.invite) })
                    case .look:
                        Look(goesOn: $goesOn, scan: { steps.append(.scan) }) { address, name in
                            // The person may have opened the camera in the meantime.
                            if steps.last == .look { steps.append(.digits(address, name: name)) }
                        }
                    case .digits(let address, let name):
                        Digits(address: address, name: name, scan: { steps.append(.scan) }, joined: joined)
                    case .scan: Scan(what: .frame, back: back, joined: joined, invited: ask)
                    case .turn: Turn { steps = [.connected] }
                    case .connected: Connected(again: over) { finish() }
                    case .invite: InviteWays(scan: { steps.append(.scanInvite) }, found: ask)
                    case .scanInvite: Scan(what: .invite, back: back, joined: joined, invited: ask)
                    case .ask(let invite): InviteQuestion(invite: invite, yes: { steps = [.connectedAway] }, no: no)
                    case .broken: BadInvite { steps = [.invite] }
                    case .connectedAway: ConnectedAway(choose: !app.started) { finish() }
                    }
                }
                .padding(20)
                .frame(maxWidth: 560)
                .frame(maxWidth: .infinity)
            }
            .id(steps.last) // each step starts at its top
            .background(Color.wall)
            .toolbar {
                if steps.count > 1, !isJoined { ToolbarItem(placement: .topBarLeading) { Button("Back", action: back) } }
                if over, !isJoined { ToolbarItem(placement: .topBarTrailing) { Button("Cancel") { app.sheet = nil } } }
            }
            .navigationBarTitleDisplayMode(.inline)
        }
        .interactiveDismissDisabled(isJoined)
        .onAppear { before = app.link.joined?.id }
    }

    private var isJoined: Bool { [.turn, .connected, .connectedAway].contains(steps.last) }

    private func back() { if steps.count > 1 { steps.removeLast() } }

    private func joined() {
        // Asked once for each frame, and only when the frame has told how it is turned now.
        steps = app.link.joined?.id != before && app.link.atHome ? [.turn] : [.connected]
        app.queue.wake()
    }

    private func ask(_ invite: Invite) { steps.append(.ask(invite)) }

    /// Back to what was there before the invite.
    private func no() { if over { app.sheet = nil } else { steps = [.why] } }

    private func finish() { if over { app.closeSheet() } else { app.start() } }
}

// MARK: Why

private struct Why: View {
    let next: () -> Void, invited: () -> Void

    var body: some View {
        FrameView(way: .landscape) { _ in
            Image(systemName: "photo").resizable().scaledToFit().padding(24).foregroundStyle(.white.opacity(0.35))
        }
        .frame(height: 220)
        .accessibilityHidden(true)
        Text("Find your photo frame").font(.title.bold()).multilineTextAlignment(.center)
        Text("The app sends photos to your frame over your home Wi-Fi, so your phone will ask if it may use the local network. Please choose Allow.")
            .multilineTextAlignment(.center)
        Button("Look for my frame", action: next).buttonStyle(.largeMain)
        Button("I have an invite", action: invited).buttonStyle(.large)
    }
}

// MARK: Look

private struct Look: View {
    @Binding var goesOn: Bool
    let scan: () -> Void
    let chosen: (FrameAddress, String?) -> Void
    @Environment(AppModel.self) private var app
    @State private var asking: String?
    @State private var problem: String?
    @State private var slow = false
    @State private var typing = false

    private var finder: FrameFinder { app.link.finder }
    private var missing: Bool { finder.found.isEmpty && (slow || finder.refused) }

    var body: some View {
        Group {
            Text(title).font(.title.bold()).multilineTextAlignment(.center)
            if finder.found.isEmpty || goesOn || asking != nil { ProgressView().controlSize(.large).padding(8) }
            if !goesOn || finder.found.count > 1 {
                ForEach(finder.found) { frame in
                    Button { choose(frame) } label: { Label(frame.name, systemImage: "photo.artframe").frame(maxWidth: .infinity, alignment: .leading) }
                        .buttonStyle(.large)
                        .disabled(asking != nil)
                }
            }
            if let problem { Notice(text: problem, icon: "exclamationmark.triangle") }
            if missing { Checks(refused: finder.refused) }
            ScanButton(instead: "The app keeps looking for your frame. Then you type the 6 digits it shows.", scan: scan)
            if missing || typing {
                if typing {
                    TypeAddress { chosen($0, nil) }
                } else {
                    Button("Type an address") { typing = true }.frame(minHeight: Size.touch)
                }
            }
        }
        .task {
            finder.start()
            try? await Task.sleep(for: .seconds(8))
            slow = true
        }
        .task(id: finder.found) {
            guard goesOn, finder.found.count == 1 else { return }
            // A second frame gets a moment to show up too.
            guard (try? await Task.sleep(for: .seconds(1))) != nil else { return }
            if typing { goesOn = false } else { choose(finder.found[0]) }
        }
    }

    private var title: String {
        if missing { return "We can't see your frame yet" }
        if finder.found.count > 1 { return "Which one is your frame?" }
        return finder.found.isEmpty || goesOn ? "Looking for your frame" : "Tap your frame"
    }

    private func choose(_ frame: FrameFinder.Found) {
        guard asking == nil else { return }
        problem = nil
        asking = frame.id
        Task {
            let address = await finder.address(of: frame)
            asking = nil
            goesOn = false
            if let address { chosen(address, frame.name) } else { problem = "Your frame does not answer. Wait a moment, then tap its name." }
        }
    }
}

/// What to look at when nothing was found, the most likely thing first.
private struct Checks: View {
    let refused: Bool
    @Environment(\.openURL) private var openURL

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            check("power", "Is the frame on, and does it show 6 digits?")
            check("wifi", "Is this phone on the same Wi-Fi as the frame? A guest Wi-Fi does not work.")
            if refused {
                check("lock", "The app may not use your home network yet. Switch on Local Network in the phone's Settings.")
                Button("Open Settings") {
                    if let url = URL(string: UIApplication.openSettingsURLString) { openURL(url) }
                }
                .buttonStyle(.large)
            }
        }
        .padding(14)
        .background(Color(.systemBackground).opacity(0.8), in: .rect(cornerRadius: 14))
    }

    private func check(_ icon: String, _ text: String) -> some View {
        Label(text, systemImage: icon).fixedSize(horizontal: false, vertical: true).frame(maxWidth: .infinity, alignment: .leading)
    }
}

/// The last resort, for a home network that hides the frame.
private struct TypeAddress: View {
    let chosen: (FrameAddress) -> Void
    @State private var typed = ""
    @State private var wrong = false
    @FocusState private var focused: Bool

    var body: some View {
        Text("Type the address of your frame").frame(maxWidth: .infinity, alignment: .leading)
        TextField("192.168.1.23", text: $typed)
            .textFieldStyle(.plain)
            .keyboardType(.URL)
            .textInputAutocapitalization(.never)
            .autocorrectionDisabled()
            .focused($focused)
            .submitLabel(.continue)
            .onSubmit(use)
            .padding(14)
            .background(Color(.systemBackground), in: .rect(cornerRadius: 12))
            .accessibilityLabel("Address of the frame")
            .onAppear { focused = true }
        if wrong { Notice(text: "That is not the address of a frame in your home. Please check what you typed.", icon: "exclamationmark.triangle") }
        Button("Continue", action: use).buttonStyle(.largeMain).disabled(typed.isEmpty)
    }

    private func use() {
        if let address = FrameAddress(typed: typed) { chosen(address) } else { wrong = true }
    }
}

// MARK: Digits

private struct Digits: View {
    let address: FrameAddress
    let name: String?
    let scan: () -> Void
    let joined: () -> Void
    @Environment(AppModel.self) private var app
    @State private var code = ""
    @State private var problem: String?
    @State private var busy = false
    /// The digits that were sent by themselves, so that happens once.
    @State private var tried: String?
    @FocusState private var focused: Bool

    var body: some View {
        Group {
            Text("Type the 6 digits on your frame").font(.title.bold()).multilineTextAlignment(.center)
            if let name { Text("They are on the screen of “\(name)”.").multilineTextAlignment(.center) }
            TextField("", text: $code)
                .font(.system(size: 44, weight: .semibold, design: .monospaced))
                .minimumScaleFactor(0.5)
                .multilineTextAlignment(.center)
                .keyboardType(.numberPad)
                .textContentType(.oneTimeCode)
                .focused($focused)
                .padding(.vertical, 12)
                .background(Color(.systemBackground), in: .rect(cornerRadius: 14))
                .accessibilityLabel("The 6 digits")
                .onChange(of: code) { _, new in
                    let digits = String(new.filter { ("0"..."9").contains($0) }.prefix(6))
                    if digits != new { code = digits }
                    if digits.count == 6, digits != tried { join() }
                    if digits.count < 6 { tried = nil }
                }
            if let problem { Notice(text: problem, icon: "exclamationmark.triangle") }
            if busy {
                ProgressView()
            } else if code.count == 6 {
                Button("Try again", action: join).buttonStyle(.largeMain)
            }
            ScanButton(instead: "Please type the 6 digits.", scan: scan)
        }
        .onAppear { focused = true }
    }

    private func join() {
        guard !busy else { return }
        busy = true
        problem = nil
        let code = String(code.prefix(6))
        tried = code
        Task {
            do {
                try await app.join(address, code: code)
                joined()
            } catch FrameError.wrongCode {
                fail("Those are not the digits on the frame. Please look again.")
            } catch FrameError.codeChanged {
                fail("That was wrong too often. The frame shows new digits now. Type those.")
            } catch {
                problem = JoinProblem.text(error)
            }
            busy = false
        }
    }

    private func fail(_ text: String) {
        problem = text
        code = ""
        focused = true
    }
}

/// What went wrong while joining, apart from the digits. Never with an address in it.
private enum JoinProblem {
    static func text(_ error: Error) -> String {
        if let waiting = error as? AppModel.PhotosWaiting { return waiting.text }
        if error as? FrameError == .noAnswer { return "Your frame does not answer. Is it on, and is this phone on the same Wi-Fi?" }
        return "Something went wrong. Switch the frame off and on, then try again."
    }
}

// MARK: Scan

/// Always there next to typing. When the camera cannot be used it says so once, and typing goes on.
struct ScanButton: View {
    var title = "Scan the code on the frame"
    /// What to do without a camera.
    let instead: String
    let scan: () -> Void
    @Environment(AppModel.self) private var app

    var body: some View {
        Button { if CodeCamera.access == .no { app.noCamera = true } else { scan() } } label: {
            Label(title, systemImage: "qrcode.viewfinder")
        }
        .buttonStyle(.large)
        if app.noCamera { Notice(text: "The app can't use the camera. \(instead)") }
    }
}

/// Takes the code on a frame as well as an invite, so nobody has to know which is which.
private struct Scan: View {
    enum What { case frame, invite }
    /// What the person went looking for. Only the words depend on it.
    let what: What
    let back: () -> Void
    let joined: () -> Void
    let invited: (Invite) -> Void
    @Environment(AppModel.self) private var app
    @State private var on = CodeCamera.access == .yes
    @State private var problem: String?
    @State private var busy = false
    /// The last text that was read. The camera reads the same code many times a second.
    @State private var last: String?
    /// A good code that got no answer, to try once more.
    @State private var unanswered: ScannedCode?

    var body: some View {
        Group {
            Text(what == .frame ? "Scan the code on your frame" : "Scan the code").font(.title.bold()).multilineTextAlignment(.center)
            if on {
                camera
                    .frame(height: 320)
                    .clipShape(.rect(cornerRadius: 14))
                    .overlay { if busy { ProgressView().controlSize(.large).tint(.white) } }
                    .accessibilityLabel("Camera")
                if let problem { Notice(text: problem, icon: "exclamationmark.triangle") } else { Text(what == .frame ? "Hold the phone in front of your frame." : "Hold the phone in front of the code.").multilineTextAlignment(.center) }
                if let unanswered, !busy { Button("Try again") { join(unanswered) }.buttonStyle(.largeMain) }
                Button(what == .frame ? "Type the digits instead" : "Paste the link instead", action: back).buttonStyle(.large)
            } else {
                Text(what == .frame ? "The camera is used only to scan the code on your frame." : "The camera is used only to scan the code of your invite.").multilineTextAlignment(.center)
                Button("Continue") { Task { if await CodeCamera.ask() { on = true } else { giveUp() } } }.buttonStyle(.largeMain)
            }
        }
    }

    @ViewBuilder private var camera: some View {
        if let texts = Trial.scanned {
            Color.black.task {
                for text in texts {
                    try? await Task.sleep(for: .seconds(3))
                    if !Task.isCancelled { read(text) }
                }
            }
        } else {
            CodeCamera(read: read, lost: giveUp)
        }
    }

    private func giveUp() {
        app.noCamera = true
        back()
    }

    private func read(_ text: String) {
        guard !busy, text != last else { return }
        last = text
        unanswered = nil
        if let invite = Invite(text) { return invited(invite) }
        guard let code = ScannedCode(text) else { return problem = what == .frame ? "That is not the code on the frame." : InviteWords.notForScan }
        join(code)
    }

    private func join(_ code: ScannedCode) {
        busy = true
        problem = nil
        Task {
            do {
                try await app.join(await app.link.finder.address(for: code.address), code: code.digits)
                joined()
            } catch FrameError.wrongCode, FrameError.codeChanged {
                problem = "The frame shows a new code now. Scan it again."
            } catch {
                problem = JoinProblem.text(error)
                unanswered = code
            }
            busy = false
        }
    }
}

// MARK: Landscape or portrait

/// The way the frame is turned already is chosen, so a guest does not turn it by accident.
private struct Turn: View {
    let next: () -> Void
    @State private var turning = Turning()

    var body: some View {
        Text("Which way is your frame turned?").font(.title.bold()).multilineTextAlignment(.center)
        TurnChoice(turning: turning)
        Button("Continue", action: next).buttonStyle(.largeMain).disabled(turning.waiting != nil)
    }
}

// MARK: Connected

private struct Connected: View {
    let again: Bool
    let next: () -> Void
    @Environment(AppModel.self) private var app

    var body: some View {
        Image(systemName: "checkmark.circle.fill").font(.system(size: 72)).foregroundStyle(Color.accentColor).padding(.top, 40).accessibilityHidden(true)
        Text("You're connected to \(app.link.joined?.name ?? "your frame")").font(.title.bold()).multilineTextAlignment(.center)
        if again, !app.queue.waiting.isEmpty { Text("The photos that were waiting go to the frame now.").multilineTextAlignment(.center) }
        Button(again ? "Done" : app.sharedPhotos > 0 ? "Show my photos" : "Choose photos", action: next).buttonStyle(.largeMain)
    }
}
