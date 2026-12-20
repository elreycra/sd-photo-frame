import FrameKit
import SwiftUI

/// Turning the picture on the frame. Nothing counts as done before the frame has said so.
@Observable final class Turning {
    enum Note: Equatable {
        case turned(FrameWay, photosStay: Bool)
        case failed(FrameWay, answered: Bool)
    }

    /// The way that was tapped, until there is an answer.
    private(set) var waiting: FrameWay?
    private(set) var note: Note?

    func turn(_ way: FrameWay, _ link: FrameLink) async {
        guard waiting == nil, way != link.joined?.hangs else { return }
        waiting = way
        note = nil
        do {
            try await link.turn(way)
            waiting = nil
            done(way, link)
        } catch {
            waiting = nil
            say(.failed(way, answered: error as? FrameError != .noAnswer))
            // The answer may have been lost after the frame turned. The next status tells.
            try? await Task.sleep(for: .seconds(3))
            await link.check()
        }
    }

    /// The frame told which way it is turned. Another phone may have done that.
    func follow(_ way: FrameWay, _ link: FrameLink) {
        switch note {
        case .failed(way, _): done(way, link)
        case .turned(let last, _) where last != way: note = nil
        default: break
        }
    }

    private func done(_ way: FrameWay, _ link: FrameLink) {
        // Said once on this phone, and only when there are photos it is about.
        let stay = (link.status?.card.photos ?? 0) > 0 && !UserDefaults.standard.bool(forKey: Self.told)
        if stay { UserDefaults.standard.set(true, forKey: Self.told) }
        say(.turned(way, photosStay: stay))
    }

    static let told = "toldThatPhotosStay"

    private func say(_ new: Note) {
        note = new
        AccessibilityNotification.Announcement(Self.text(new)).post()
    }

    static func text(_ note: Note) -> String {
        switch note {
        case .turned(let way, let stay):
            (way == .portrait ? "The picture has turned. Now turn your frame upright, with the cable at the bottom."
                              : "The picture has turned. Now turn your frame onto its long side.")
                + (stay ? "\n\nPhotos already on your frame stay whole. Some may now have black around them." : "")
        case .failed(_, answered: false): "Your frame did not answer. Try again in a moment."
        case .failed(_, answered: true): "That did not work. Try again in a moment."
        }
    }
}

/// Two small frames to tap, one lying and one upright. They follow the look of the frame,
/// because they are drawn like every other frame in the app.
struct TurnChoice: View {
    let turning: Turning
    @Environment(AppModel.self) private var app
    @Environment(\.dynamicTypeSize) private var textSize

    var body: some View {
        // The longest word does not fit in half a small screen when the text is very large.
        let layout = textSize.isAccessibilitySize ? AnyLayout(VStackLayout(spacing: 12)) : AnyLayout(HStackLayout(spacing: 12))
        VStack(spacing: 14) {
            layout {
                choice(.landscape, "Landscape")
                choice(.portrait, "Portrait")
            }
            if let note = turning.note {
                if case .turned = note {
                    Notice(text: Turning.text(note), icon: "checkmark.circle")
                } else {
                    Notice(text: Turning.text(note), icon: "exclamationmark.triangle")
                }
            }
        }
        .onChange(of: app.hangs) { _, way in turning.follow(way, app.link) }
    }

    private func choice(_ way: FrameWay, _ name: String) -> some View {
        let chosen = app.hangs == way, waits = turning.waiting == way
        return Button { Task { await turning.turn(way, app.link) } } label: {
            VStack(spacing: 8) {
                FrameView(way: way) { _ in
                    if waits {
                        ProgressView().tint(.white)
                    } else {
                        Image(systemName: "photo").resizable().scaledToFit().padding(8).foregroundStyle(.white.opacity(0.35))
                    }
                }
                .frame(width: 104, height: 104) // square, so that both are drawn equally large
                HStack(spacing: 6) {
                    if chosen { Image(systemName: "checkmark.circle.fill").foregroundStyle(Color.onAccent, Color.accentColor) }
                    Text(name).fontWeight(chosen ? .semibold : .regular).lineLimit(1).minimumScaleFactor(0.5) // never broken in two
                }
            }
            .padding(12)
            .frame(maxWidth: .infinity)
            .background(Color(.systemBackground).opacity(0.8), in: .rect(cornerRadius: 14))
            .overlay { if chosen { RoundedRectangle(cornerRadius: 14).strokeBorder(Color.accentColor, lineWidth: 4) } }
            .contentShape(.rect)
        }
        .buttonStyle(.plain)
        .disabled(turning.waiting != nil)
        .accessibilityLabel(waits ? "\(name), waiting for your frame" : chosen ? "\(name), chosen" : name)
    }
}
