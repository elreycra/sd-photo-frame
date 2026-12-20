import FrameKit
import SwiftUI

/// "My own crop": the photo with a box and handles. The photo is tilted under the box, so
/// the box is always straight on the phone.
struct CropBoxView: View {
    let model: EditorModel
    @State private var picture: CGImage?
    @State private var base: Recipe?
    @Environment(\.displayScale) private var displayScale

    private struct Drawing: Equatable {
        var turns: Int, light: Light, size: PixelSize
    }

    var body: some View {
        GeometryReader { geo in
            let m = Map(model: model, area: geo.size)
            let box = m.box
            ZStack(alignment: .topLeading) {
                Group {
                    if let picture { Image(decorative: picture, scale: 1).resizable().interpolation(.high) } else { Color.clear }
                }
                .frame(width: m.photo.width, height: m.photo.height)
                .rotationEffect(.degrees(model.live.tilt))
                .position(x: geo.size.width / 2, y: geo.size.height / 2)

                Path { p in
                    p.addRect(CGRect(origin: .zero, size: geo.size).insetBy(dx: -40, dy: -40))
                    p.addRect(box)
                }
                .fill(Color.wall.opacity(0.72), style: FillStyle(eoFill: true))
                .allowsHitTesting(false)

                // The inside of the box moves it.
                Color.clear.contentShape(.rect)
                    .frame(width: box.width, height: box.height)
                    .offset(x: box.minX, y: box.minY)
                    .gesture(drag { r, d in
                        let b = Geometry.fitBox(model.photo, r)
                        return Geometry.pan(model.photo, r, dx: -d.width / m.scale / b.w, dy: -d.height / m.scale / b.h)
                    })
                    .accessibilityLabel("The part of the photo you keep")

                Rectangle().strokeBorder(.white, lineWidth: 2)
                    .shadow(color: .black.opacity(0.6), radius: 1)
                    .frame(width: box.width, height: box.height)
                    .offset(x: box.minX, y: box.minY)
                    .allowsHitTesting(false)

                ForEach(Handle.all, id: \.self) { h in
                    HandleShape(handle: h)
                        .frame(width: Size.touch, height: Size.touch)
                        .contentShape(.rect)
                        .position(x: box.midX + CGFloat(h.x) * box.width / 2, y: box.midY + CGFloat(h.y) * box.height / 2)
                        .gesture(drag { r, d in
                            Geometry.resize(model.photo, r, sx: h.x, sy: h.y, dx: d.width / m.scale, dy: d.height / m.scale)
                        })
                        .accessibilityLabel(h.name)
                }
            }
            .coordinateSpace(.named("crop"))
            .task(id: Drawing(turns: model.live.turns, light: model.live.light, size: pixels(m.photo))) {
                let r = Recipe(turns: model.live.turns, shape: .whole, way: model.live.way, box: .whole, light: model.live.light)
                let small = model.drawer.small, photo = model.photo, size = pixels(m.photo)
                guard size.width > 1, size.height > 1 else { return }
                let made = await Task.detached(priority: .userInitiated) {
                    (try? PictureMaker.draw(small, photo: photo, recipe: r, size: size)).map { StoredImage($0) }
                }.value
                if !Task.isCancelled, let made { picture = made.image }
            }
        }
    }

    private func pixels(_ s: CGSize) -> PixelSize { PixelSize(Int(s.width * displayScale), Int(s.height * displayScale)) }

    private func drag(_ edit: @escaping (Recipe, CGSize) -> Recipe) -> some Gesture {
        DragGesture(minimumDistance: 0, coordinateSpace: .named("crop"))
            .onChanged { v in
                let from = base ?? model.live
                base = from
                model.change { _ in edit(from, v.translation) }
            }
            .onEnded { _ in
                base = nil
                model.commit()
            }
    }

    /// Where the photo and the box are on the phone.
    private struct Map {
        /// Points per pixel of the photo.
        let scale: CGFloat
        let photo: CGSize
        let box: CGRect

        init(model: EditorModel, area: CGSize) {
            let t = Geometry.turned(model.photo, model.live.turns)
            let w = CGFloat(t.width), h = CGFloat(t.height), a = model.live.tilt * .pi / 180
            let wide = w * abs(cos(a)) + h * abs(sin(a)), high = w * abs(sin(a)) + h * abs(cos(a))
            // Room for the handles.
            let k = max(0.0001, min((area.width - 28) / wide, (area.height - 28) / high))
            let b = Geometry.fitBox(model.photo, model.live)
            let x = (b.cx - w / 2) * k, y = (b.cy - h / 2) * k
            let middle = CGPoint(x: area.width / 2 + x * cos(a) - y * sin(a), y: area.height / 2 + x * sin(a) + y * cos(a))
            scale = k
            photo = CGSize(width: w * k, height: h * k)
            box = CGRect(x: middle.x - b.w * k / 2, y: middle.y - b.h * k / 2, width: b.w * k, height: b.h * k)
        }
    }
}

private struct Handle: Hashable {
    let x: Int, y: Int
    /// Corners last, so they win where they overlap the sides.
    static let all = [(0, -1), (0, 1), (-1, 0), (1, 0), (-1, -1), (1, -1), (-1, 1), (1, 1)].map { Handle(x: $0.0, y: $0.1) }

    var name: String {
        let up = ["Top", "", "Bottom"][y + 1], side = ["left", "", "right"][x + 1]
        if x == 0 { return up + " side" }
        if y == 0 { return side.capitalized + " side" }
        return up + " " + side + " corner"
    }
}

private struct HandleShape: View {
    let handle: Handle

    var body: some View {
        Group {
            if handle.x != 0, handle.y != 0 {
                Circle().fill(.white).frame(width: 22, height: 22)
            } else {
                Capsule().fill(.white).frame(width: handle.x == 0 ? 30 : 8, height: handle.x == 0 ? 8 : 30)
            }
        }
        .shadow(color: .black.opacity(0.5), radius: 2, y: 1)
    }
}
