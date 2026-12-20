import FrameKit
import SwiftUI

struct SettingsView: View {
    @Environment(AppModel.self) private var app
    /// What the frame has, and what is on the screen.
    @State private var saved: FrameSettings?
    @State private var now: FrameSettings?
    @State private var failed = false
    /// The frame has never heard of this phone's time zone.
    @State private var strangeZone = false
    @State private var leaving = false

    var body: some View {
        Form {
            if !app.link.atHome {
                Section { Label("Your frame is out of reach. Settings can only be changed at home.", systemImage: "wifi.slash") }
            } else if failed {
                Section { Label("That was not saved. Please try again.", systemImage: "exclamationmark.triangle") }
            }
            if let binding = Binding($now) {
                fields(binding).disabled(!app.link.atHome)
            } else if app.link.atHome {
                ProgressView().frame(maxWidth: .infinity)
            }
            Section {
                Button("Disconnect this phone", role: .destructive) { leaving = true }.frame(minHeight: Size.touch)
            } footer: {
                Text("The photos on the frame stay there.").font(.body)
            }
        }
        .navigationTitle("Settings")
        .navigationBarTitleDisplayMode(.inline)
        .task(id: app.link.atHome) { await load() }
        // A moment after the last change, so a moving slider is one change.
        .task(id: now) {
            guard let now, now != saved, (try? await Task.sleep(for: .milliseconds(500))) != nil else { return }
            await save(now)
        }
        .onDisappear { // a change made just before leaving
            guard let now, now != saved else { return }
            Task { await save(now) }
        }
        .confirmationDialog("Disconnect this phone from the frame?", isPresented: $leaving, titleVisibility: .visible) {
            Button("Disconnect", role: .destructive) {
                app.leave()
            }
            Button("Cancel", role: .cancel) {}
        } message: {
            Text("To send photos again you will need the 6 digits on the frame.")
        }
    }

    @ViewBuilder private func fields(_ s: Binding<FrameSettings>) -> some View {
        Section("Frame") {
            LabeledContent("Name") {
                TextField("Name", text: s.name).multilineTextAlignment(.trailing).submitLabel(.done).accessibilityIdentifier("frameName")
            }
            .frame(minHeight: Size.touch)
            Picker("Hangs in", selection: s.hangs) {
                Text("Landscape").tag(FrameWay.landscape)
                Text("Portrait").tag(FrameWay.portrait)
            }
            .frame(minHeight: Size.touch)
            VStack(alignment: .leading) {
                Text("Brightness")
                Slider(value: Binding(get: { Double(s.wrappedValue.brightness) }, set: { s.wrappedValue.brightness = Int($0.rounded()) }), in: 1...100) { Text("Brightness") }
                    .frame(minHeight: Size.touch)
            }
        }
        Section("Slideshow") {
            Picker("Show each photo for", selection: s.slideshow.seconds) {
                ForEach(times(s.wrappedValue.slideshow.seconds), id: \.self) { Text(words($0)).tag($0) }
            }
            .frame(minHeight: Size.touch)
            Picker("Order", selection: s.slideshow.order) {
                Text("Shuffled").tag(FrameSettings.Order.shuffled)
                Text("In order").tag(FrameSettings.Order.inOrder)
            }
            .frame(minHeight: Size.touch)
        }
        Section("Night") {
            Toggle("Switch the screen off at night", isOn: s.schedule.enabled).frame(minHeight: Size.touch)
            if s.wrappedValue.schedule.enabled {
                DatePicker("Off at", selection: clock(s.schedule.off), displayedComponents: .hourAndMinute).frame(minHeight: Size.touch)
                DatePicker("On at", selection: clock(s.schedule.on), displayedComponents: .hourAndMinute).frame(minHeight: Size.touch)
            }
            if strangeZone {
                Label("Your frame does not know the time zone of this phone. The hours are saved, so please check tonight that the screen goes off at the right time.",
                      systemImage: "exclamationmark.triangle")
            }
        }
    }

    // MARK: Values

    private func times(_ current: Int) -> [Int] {
        Array(Set([10, 30, 60, 300, 900, 3600, 86400, current])).sorted()
    }

    private func words(_ seconds: Int) -> String {
        Duration.seconds(seconds).formatted(.units(allowed: [.days, .hours, .minutes, .seconds], width: .wide, maximumUnitCount: 2))
    }

    /// "07:00" as a time of today, and back.
    private func clock(_ text: Binding<String>) -> Binding<Date> {
        Binding {
            let p = text.wrappedValue.split(separator: ":").compactMap { Int($0) }
            return Calendar.current.date(bySettingHour: p.first ?? 0, minute: p.last ?? 0, second: 0, of: .now) ?? .now
        } set: { date in
            let c = Calendar.current.dateComponents([.hour, .minute], from: date)
            text.wrappedValue = String(format: "%02d:%02d", c.hour ?? 0, c.minute ?? 0)
        }
    }

    // MARK: Talking to the frame

    private func load() async {
        guard now == nil, let client = app.link.client, let s = try? await client.settings() else { return }
        saved = s
        now = s
    }

    private func save(_ wanted: FrameSettings) async {
        guard let client = app.link.client, let old = saved else { return }
        var new = wanted
        new.name = new.name.trimmingCharacters(in: .whitespacesAndNewlines)
        if new.name.isEmpty { return } // still typing
        do {
            let answer: FrameSettings
            if new.schedule != old.schedule {
                let known: Bool
                (answer, known) = try await client.change(old, to: new, zone: TimeZone.current.identifier)
                strangeZone = !known
            } else {
                answer = try await client.change(old, to: new)
            }
            saved = answer
            if now == wanted { now = answer }
            failed = false
            await app.link.check()
        } catch is CancellationError {
        } catch {
            failed = true
            if now == wanted { now = old }
        }
    }
}
