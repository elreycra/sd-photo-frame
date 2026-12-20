import FrameKit
import SwiftUI

/// Reads and draws one photo at a time, however many small pictures a screen shows.
actor Darkroom {
    static let shared = Darkroom()
    private let cache = NSCache<NSString, Kept>()

    private final class Kept: Sendable {
        let picture: StoredImage, place: CGRect
        init(_ p: StoredImage, _ r: CGRect) { picture = p; place = r }
    }

    private init() { cache.countLimit = 60 }

    func draw(_ photo: QueuedPhoto, at file: URL, screen: Screen, scale: Double) -> (StoredImage, CGRect)? {
        let key = "\(photo.id) \(photo.recipe) \(screen) \(scale)" as NSString
        if let k = cache.object(forKey: key) { return (k.picture, k.place) }
        guard !Task.isCancelled, let source = try? PhotoSource(url: file) else { return nil }
        let wanted = Double(screen.size(photo.recipe.way).longest) * scale
        // A zoomed photo needs more of its pixels.
        let zoom = min(4, 1 / max(0.05, min(photo.recipe.box.w, photo.recipe.box.h)))
        guard let small = try? source.load(longest: max(200, Int(wanted * zoom * 1.2))),
              let made = try? PreviewDrawer.make(.init(recipe: photo.recipe, scale: scale), photo.size, small, screen) else { return nil }
        cache.setObject(Kept(made.0, made.1), forKey: key)
        return made
    }
}

/// A photo of the waiting list in the frame, as it will look there.
struct QueuedPicture: View {
    let photo: QueuedPhoto
    let file: URL
    let screen: Screen
    @State private var shown: PreviewDrawer.Shown?
    @Environment(\.displayScale) private var displayScale

    private struct Wish: Equatable { var recipe: Recipe, screen: Screen, scale: Double }

    var body: some View {
        GeometryReader { geo in
            let l = FrameLook.current.layout(in: CGRect(origin: .zero, size: geo.size), way: photo.recipe.way)
            let scale = l.picture.width * displayScale / CGFloat(screen.size(photo.recipe.way).width)
            FrameView(way: photo.recipe.way) { area in
                PlacedPicture(shown: shown?.recipe == photo.recipe ? shown : nil, screen: screen, area: area)
            }
            .task(id: Wish(recipe: photo.recipe, screen: screen, scale: scale)) {
                guard scale > 0, let made = await Darkroom.shared.draw(photo, at: file, screen: screen, scale: scale), !Task.isCancelled else { return }
                shown = .init(image: made.0.image, recipe: photo.recipe, place: made.1)
            }
        }
    }
}
