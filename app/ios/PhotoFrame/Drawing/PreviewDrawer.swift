import FrameKit
import SwiftUI

/// Draws the preview away from the main thread. While one drawing is being made only the
/// newest wish is kept, so it never falls behind the finger.
@Observable final class PreviewDrawer {
    struct Wish: Equatable, Sendable {
        var recipe: Recipe
        /// Pixels of the phone for one pixel of the frame's screen.
        var scale: Double
    }

    struct Shown {
        var image: CGImage
        var recipe: Recipe
        /// Where the frame puts the picture, in pixels of its own screen.
        var place: CGRect
    }

    private(set) var shown: Shown?
    let photo: PixelSize, small: StoredImage, screen: Screen
    @ObservationIgnored private var next: Wish?
    @ObservationIgnored private var last: Wish?
    @ObservationIgnored private var busy = false

    init(photo: PixelSize, small: StoredImage, screen: Screen) {
        self.photo = photo
        self.small = small
        self.screen = screen
    }

    func draw(_ wish: Wish) {
        guard wish != last, wish.scale > 0 else { return }
        last = wish
        next = wish
        guard !busy else { return }
        busy = true
        Task {
            while let wish = next {
                next = nil
                let photo = photo, small = small, screen = screen
                let made = await Task.detached(priority: .userInitiated) { try? Self.make(wish, photo, small, screen) }.value
                if let made { shown = Shown(image: made.0.image, recipe: wish.recipe, place: made.1) }
            }
            busy = false
        }
    }

    nonisolated static func make(_ wish: Wish, _ photo: PixelSize, _ small: StoredImage, _ screen: Screen) throws -> (StoredImage, CGRect) {
        let r = wish.recipe
        let place = Geometry.placeOnFrame(photo, r, hangs: r.way, screen: screen)
        let size = PixelSize(max(1, Int((place.width * wish.scale).rounded())), max(1, Int((place.height * wish.scale).rounded())))
        return (StoredImage(try PictureMaker.draw(small, photo: photo, recipe: r, size: size)), place)
    }
}

/// A drawn picture at its place on the black screen.
struct PlacedPicture: View {
    let shown: PreviewDrawer.Shown?
    let screen: Screen
    /// Size of the picture area in points.
    let area: CGSize

    var body: some View {
        ZStack(alignment: .topLeading) {
            Color.black
            if let shown {
                let k = area.width / CGFloat(screen.size(shown.recipe.way).width)
                Image(decorative: shown.image, scale: 1)
                    .resizable()
                    .interpolation(.high)
                    .frame(width: shown.place.width * k, height: shown.place.height * k)
                    .offset(x: shown.place.minX * k, y: shown.place.minY * k)
            }
        }
    }
}
