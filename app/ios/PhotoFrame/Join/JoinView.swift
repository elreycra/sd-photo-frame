import FrameKit
import SwiftUI

/// Finds the frame and swaps the 6 digits it shows for a token.
struct JoinView: View {
    var again = false
    @Environment(AppModel.self) private var app
    @Environment(\.dismiss) private var dismiss
    @State private var step = Step.why

    private enum Step: Equatable {
        case why, look, code(FrameAddress, name: String?)
    }

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(spacing: 20) {
                    switch step {
                    case .why: Why { step = .look }
                    case .look: Look { address, name in step = .code(address, name: name) }
                    case .code(let address, let name): Digits(address: address, name: name) { if again { app.queue.wake(); dismiss() } }
                    }
                }
                .padding(20)
                .frame(maxWidth: 560)
                .frame(maxWidth: .infinity)
            }
            .background(Color.wall)
            .toolbar {
                if step != .why { ToolbarItem(placement: .topBarLeading) { Button("Back") { step = step == .look ? .why : .look } } }
                if again { ToolbarItem(placement: .topBarTrailing) { Button("Cancel") { dismiss() } } }
            }
            .navigationBarTitleDisplayMode(.inline)
        }
    }
}

private struct Why: View {
    let next: () -> Void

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
    }
}

private struct Look: View {
    let chosen: (FrameAddress, String?) -> Void
    @Environment(AppModel.self) private var app
    @Environment(\.openURL) private var openURL
    @State private var typing = false
    @State private var typed = ""
    @State private var problem: String?
    @State private var asking: String?
    @State private var slow = false
    @FocusState private var focused: Bool

    private var finder: FrameFinder { app.link.finder }

    var body: some View {
        Group {
            Text(finder.found.isEmpty ? "Looking for your frame" : "Choose your frame").font(.title.bold()).multilineTextAlignment(.center)
            if finder.found.isEmpty, !finder.refused { ProgressView().controlSize(.large).padding(8) }
            ForEach(finder.found) { frame in
                Button { choose(frame) } label: {
                    HStack {
                        Label(frame.name, systemImage: "photo.artframe")
                        Spacer()
                        if asking == frame.id { ProgressView() } else { Image(systemName: "chevron.right") }
                    }
                }
                .buttonStyle(.large)
                .disabled(asking != nil)
            }
            if finder.refused {
                Notice(text: "The app may not use your home network yet. Switch on Local Network for this app in the phone's Settings.",
                       icon: "wifi.exclamationmark", button: "Open Settings") {
                    if let url = URL(string: UIApplication.openSettingsURLString) { openURL(url) }
                }
            } else if slow, finder.found.isEmpty {
                Text("Is the frame switched on, and is this phone on the same Wi-Fi?").multilineTextAlignment(.center)
            }
            if let problem { Notice(text: problem, icon: "exclamationmark.triangle") }
            if typing {
                TextField("photoframe.local", text: $typed)
                    .textFieldStyle(.plain)
                    .keyboardType(.URL)
                    .textInputAutocapitalization(.never)
                    .autocorrectionDisabled()
                    .focused($focused)
                    .submitLabel(.continue)
                    .onSubmit(useTyped)
                    .padding(14)
                    .background(Color(.systemBackground), in: .rect(cornerRadius: 12))
                    .accessibilityLabel("Address of the frame")
                Button("Continue", action: useTyped).buttonStyle(.largeMain).disabled(typed.isEmpty)
            } else {
                Button("Type the address instead") {
                    typing = true
                    focused = true
                }
                .buttonStyle(.large)
            }
        }
        .task {
            finder.start()
            try? await Task.sleep(for: .seconds(6))
            slow = true
        }
    }

    private func choose(_ frame: FrameFinder.Found) {
        problem = nil
        asking = frame.id
        Task {
            if let address = await finder.address(of: frame) { chosen(address, frame.name) } else { problem = "That frame does not answer. Please try again." }
            asking = nil
        }
    }

    private func useTyped() {
        if let address = FrameAddress(typed: typed) {
            chosen(address, nil)
        } else {
            problem = "That is not an address in your home. It looks like photoframe.local or 192.168.1.20."
        }
    }
}

private struct Digits: View {
    let address: FrameAddress
    let name: String?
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
            Text("Type the 6 digits").font(.title.bold())
            Text("They are on the screen of \(name.map { "“\($0)”" } ?? "your frame").").multilineTextAlignment(.center)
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
                try await app.link.join(address, code: code)
                joined()
            } catch FrameError.wrongCode {
                fail("Those are not the digits on the frame. Please look again.")
            } catch FrameError.codeChanged {
                fail("That was wrong too often. The frame now shows new digits.")
            } catch FrameError.noAnswer {
                problem = "The frame does not answer. Is it switched on, and is this phone on the same Wi-Fi?"
            } catch {
                problem = "Something else answered at \(address). Is that the right address?"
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
