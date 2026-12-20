import FrameKit
import SwiftUI

/// The frame on the wall, as large as it fits. The picture is whatever is put in it, given
/// the size of the screen's picture area. How the frame looks is in `FrameLook` only.
struct FrameView<Picture: View>: View {
    let way: FrameWay
    var look = FrameLook.current
    @ViewBuilder let picture: (CGSize) -> Picture

    var body: some View {
        GeometryReader { geo in
            let l = look.layout(in: CGRect(origin: .zero, size: geo.size), way: way)
            ZStack(alignment: .topLeading) {
                ZStack(alignment: .topLeading) {
                    ForEach(Array(zip(look.layers, l.layers).enumerated()), id: \.offset) { _, layer in
                        shape(layer.1).fill(Color(light: layer.0.light, dark: layer.0.dark))
                    }
                    shape(l.window).fill(.black)
                }
                .compositingGroup()
                .shadow(color: .black.opacity(0.28), radius: 5 * l.scale, y: 4 * l.scale) // on the wall
                picture(l.picture.size)
                    .frame(width: l.picture.width, height: l.picture.height)
                    .offset(x: l.picture.minX, y: l.picture.minY)
                    .frame(width: geo.size.width, height: geo.size.height, alignment: .topLeading)
                    .mask { shape(l.window) }
            }
        }
    }

    private func shape(_ p: FrameLook.Placed) -> Path {
        Path(roundedRect: p.rect, cornerRadius: p.corner, style: .circular)
    }
}
