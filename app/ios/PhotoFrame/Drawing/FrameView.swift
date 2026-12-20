import FrameKit
import SwiftUI

/// The frame on the wall, as large as it fits. The picture is whatever is put in it, given
/// the size of the screen's picture area. The mat hides its outer edge, like the real one.
struct FrameView<Picture: View>: View {
    let way: FrameWay
    var shadow = true
    @ViewBuilder let picture: (CGSize) -> Picture

    var body: some View {
        GeometryReader { geo in
            let l = FrameLook.layout(in: CGRect(origin: .zero, size: geo.size), way: way)
            ZStack(alignment: .topLeading) {
                Moulding(outside: l.outside, mat: l.mat)
                    .compositingGroup()
                    .shadow(color: .black.opacity(shadow ? 0.28 : 0), radius: 5 * l.scale, y: 4 * l.scale)
                Mat(layout: l)
                picture(l.picture.size)
                    .frame(width: l.picture.width, height: l.picture.height)
                    .offset(x: l.picture.minX, y: l.picture.minY)
                    .frame(width: geo.size.width, height: geo.size.height, alignment: .topLeading)
                    .mask(alignment: .topLeading) {
                        Rectangle().frame(width: l.window.width, height: l.window.height).offset(x: l.window.minX, y: l.window.minY)
                    }
            }
        }
    }
}

/// Four pieces of wood, each catching the light a little differently.
private struct Moulding: View {
    let outside: CGRect, mat: CGRect

    var body: some View {
        Canvas { c, _ in
            let o = [CGPoint(x: outside.minX, y: outside.minY), CGPoint(x: outside.maxX, y: outside.minY),
                     CGPoint(x: outside.maxX, y: outside.maxY), CGPoint(x: outside.minX, y: outside.maxY)]
            let m = [CGPoint(x: mat.minX, y: mat.minY), CGPoint(x: mat.maxX, y: mat.minY),
                     CGPoint(x: mat.maxX, y: mat.maxY), CGPoint(x: mat.minX, y: mat.maxY)]
            c.fill(Path(outside), with: .color(.moulding))
            let tones: [Color] = [.white.opacity(0.10), .black.opacity(0.10), .black.opacity(0.22), .white.opacity(0.04)]
            for (i, tone) in tones.enumerated() {
                var side = Path()
                side.addLines([o[i], o[(i + 1) % 4], m[(i + 1) % 4], m[i]])
                side.closeSubpath()
                c.fill(side, with: .color(tone))
            }
            c.stroke(Path(outside.insetBy(dx: 0.5, dy: 0.5)), with: .color(.mouldingEdge), lineWidth: 1)
        }
    }
}

private struct Mat: View {
    let layout: FrameLook.Layout

    var body: some View {
        Canvas { c, _ in
            let l = layout
            c.fill(Path(l.mat), with: .color(.mat))
            // The wood throws a soft shadow on the mat.
            let shadows: [(width: CGFloat, dark: Double)] = [(3, 0.05), (1.6, 0.06), (0.7, 0.08)]
            for s in shadows {
                let w = s.width * l.scale
                c.fill(Path(CGRect(x: l.mat.minX, y: l.mat.minY, width: l.mat.width, height: w)), with: .color(.black.opacity(s.dark)))
                c.fill(Path(CGRect(x: l.mat.minX, y: l.mat.minY, width: w, height: l.mat.height)), with: .color(.black.opacity(s.dark * 0.6)))
            }
            // The sloping cut around the window. It lies on the mat, never on the picture.
            let cut = l.window.insetBy(dx: -1.3 * l.scale, dy: -1.3 * l.scale)
            c.fill(Path(cut), with: .color(.white))
            var dark = Path()
            dark.addLines([CGPoint(x: cut.minX, y: cut.maxY), CGPoint(x: cut.minX, y: cut.minY), CGPoint(x: cut.maxX, y: cut.minY),
                           CGPoint(x: l.window.maxX, y: l.window.minY), CGPoint(x: l.window.minX, y: l.window.minY),
                           CGPoint(x: l.window.minX, y: l.window.maxY)])
            dark.closeSubpath()
            c.fill(dark, with: .color(.black.opacity(0.22)))
            c.fill(Path(l.window), with: .color(.black))
        }
    }
}
