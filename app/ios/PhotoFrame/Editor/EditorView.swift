import FrameKit
import SwiftUI

struct EditorView: View {
    @State var model: EditorModel
    let finish: (Recipe?) -> Void
    @Environment(\.dynamicTypeSize) private var textSize

    var body: some View {
        NavigationStack {
            GeometryReader { geo in
                let side = geo.size.width > geo.size.height
                let layout = side ? AnyLayout(HStackLayout(spacing: 0)) : AnyLayout(VStackLayout(spacing: 0))
                layout {
                    Wall(model: model)
                        .frame(minHeight: side ? nil : geo.size.height * 0.3)
                    controls(side: side, height: geo.size.height)
                        .frame(width: side ? min(380, geo.size.width * 0.5) : nil)
                }
            }
            .navigationTitle("Edit photo")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { finish(nil) } }
                ToolbarItem(placement: .confirmationAction) { Button("Done") { finish(model.live) } }
            }
        }
        .interactiveDismissDisabled()
        // Never smaller than 17 points, however small the phone is set.
        .dynamicTypeSize(.large...)
    }

    @ViewBuilder private func controls(side: Bool, height: CGFloat) -> some View {
        let large = textSize.isAccessibilitySize
        VStack(spacing: 0) {
            let parts = VStack(spacing: 10) {
                // With very large text not all of it fits, so the chosen tool comes first.
                if !large { WayAndUndo(model: model) }
                ToolControls(model: model)
                    .frame(minHeight: large || side ? nil : 148, alignment: .center)
                if large { WayAndUndo(model: model).dynamicTypeSize(...DynamicTypeSize.accessibility1) }
            }
            .padding(.horizontal, 16)
            .padding(.vertical, 10)
            if large || side {
                ScrollView { parts }
                    .scrollIndicatorsFlash(onAppear: true)
                    .scrollIndicatorsFlash(trigger: model.tool)
            } else {
                parts
            }
            Divider()
            // It stops growing at some point, or the photo would have no room.
            ToolBar(model: model).dynamicTypeSize(...DynamicTypeSize.accessibility2).padding(.horizontal, 16).padding(.vertical, 8)
        }
        .background(Color(.systemBackground))
        .frame(maxHeight: large && !side ? height * 0.62 : nil)
    }
}

// MARK: The picture

/// The upper part: the frame on the wall, or the photo with the crop box.
private struct Wall: View {
    let model: EditorModel

    var body: some View {
        VStack(spacing: 8) {
            if model.showsCropBox {
                cropBox
            } else {
                FramePreview(model: model).gestures(model)
            }
            if let warning = model.warning {
                Label(warning, systemImage: "info.circle")
                    .font(.body)
                    .fixedSize(horizontal: false, vertical: true)
                    .accessibilityAddTraits(.updatesFrequently)
            }
        }
        .padding(16)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .clipped()
        .background(Color.wall, ignoresSafeAreaEdges: [.top, .horizontal])
    }

    /// The photo with its box, and the small frame where it takes the least room away.
    private var cropBox: some View {
        GeometryReader { geo in
            let t = Geometry.turned(model.photo, model.live.turns)
            let small = min(130, min(geo.size.width, geo.size.height) * 0.36), gap: CGFloat = 8
            let w = CGFloat(t.width), h = CGFloat(t.height), frame = FrameLook.current.outside(model.live.way)
            let below = min(geo.size.width / w, (geo.size.height - small - gap) / h)
            let beside = min((geo.size.width - small - gap) / w, geo.size.height / h)
            let layout = below >= beside ? AnyLayout(VStackLayout(alignment: .trailing, spacing: gap)) : AnyLayout(HStackLayout(alignment: .bottom, spacing: gap))
            layout {
                CropBoxView(model: model)
                FramePreview(model: model)
                    .frame(width: small, height: small * (below >= beside ? min(1, frame.height / frame.width) : 1))
                    .allowsHitTesting(false)
            }
        }
    }
}

/// The frame with the picture exactly as it will be, drawn from a small copy.
struct FramePreview: View {
    let model: EditorModel
    @Environment(\.displayScale) private var displayScale

    var body: some View {
        // The drawing and the frame around it change at the same moment.
        let way = model.drawer.shown?.recipe.way ?? model.live.way
        GeometryReader { geo in
            FrameView(way: way) { area in
                PlacedPicture(shown: model.drawer.shown, screen: model.screen, area: area)
                    .overlay { if model.straightening { Lines() } }
            }
            .onChange(of: wish(geo.size), initial: true) { _, wish in model.drawer.draw(wish) }
        }
        .accessibilityElement()
        .accessibilityLabel("Your photo in the frame")
        .accessibilityIdentifier("framePreview")
    }

    private func wish(_ size: CGSize) -> PreviewDrawer.Wish {
        let l = FrameLook.current.layout(in: CGRect(origin: .zero, size: size), way: model.live.way)
        let pixels = model.screen.size(model.live.way).width
        return .init(recipe: model.live, scale: min(1, l.picture.width * displayScale / CGFloat(pixels)))
    }
}

/// Straight lines to compare a horizon or a door with.
private struct Lines: View {
    var body: some View {
        Canvas { c, size in
            let step = min(size.width, size.height) / 5
            var p = Path()
            var x = size.width / 2
            while x < size.width { for s in [x, size.width - x] { p.move(to: .init(x: s, y: 0)); p.addLine(to: .init(x: s, y: size.height)) }; x += step }
            var y = size.height / 2
            while y < size.height { for s in [y, size.height - y] { p.move(to: .init(x: 0, y: s)); p.addLine(to: .init(x: size.width, y: s)) }; y += step }
            c.stroke(p, with: .color(.black.opacity(0.35)), lineWidth: 2)
            c.stroke(p, with: .color(.white.opacity(0.85)), lineWidth: 0.8)
        }
        .allowsHitTesting(false)
    }
}

/// Drag to move and pinch to zoom, when the picture fills the screen.
private struct FrameGestures: ViewModifier {
    let model: EditorModel
    @State private var moved = CGSize.zero
    @State private var pinched = 1.0
    @GestureState private var dragging = false
    @GestureState private var pinching = false

    func body(content: Content) -> some View {
        GeometryReader { geo in
            let area = FrameLook.current.layout(in: CGRect(origin: .zero, size: geo.size), way: model.live.way).picture
            content
                .contentShape(.rect)
                .gesture(
                    DragGesture(minimumDistance: 2)
                        .updating($dragging) { _, on, _ in on = true }
                        .onChanged { v in
                            let dx = v.translation.width - moved.width, dy = v.translation.height - moved.height
                            moved = v.translation
                            model.change { Geometry.pan(model.photo, $0, dx: dx / area.width, dy: dy / area.height) }
                        }
                        .simultaneously(with: MagnifyGesture()
                            .updating($pinching) { _, on, _ in on = true }
                            .onChanged { v in
                                let step = v.magnification / pinched
                                pinched = v.magnification
                                model.setZoom(model.zoom * step)
                            }),
                    isEnabled: model.live.shape == .fill
                )
                .onChange(of: dragging || pinching) { _, on in
                    // Both fingers up, or the system took the gesture away: one change to undo.
                    if !on { model.commit() }
                }
                .onChange(of: dragging) { moved = .zero }
                .onChange(of: pinching) { pinched = 1 }
        }
    }
}

private extension View {
    func gestures(_ model: EditorModel) -> some View { modifier(FrameGestures(model: model)) }
}

// MARK: The controls

private struct WayAndUndo: View {
    let model: EditorModel

    var body: some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 6) { ways; undo }.fixedSize(horizontal: false, vertical: true)
            VStack(spacing: 8) {
                HStack(spacing: 8) { ways }
                HStack(spacing: 8) { undo }
            }
            VStack(spacing: 8) { ways; undo }
        }
    }

    @ViewBuilder private var ways: some View {
        ForEach([FrameWay.landscape, .portrait], id: \.self) { way in
            ChoiceButton(title: way == .landscape ? "Landscape" : "Portrait", icon: way == .landscape ? "rectangle" : "rectangle.portrait",
                         chosen: model.live.way == way, oneLine: true) { model.set(way) }
        }
    }

    @ViewBuilder private var undo: some View {
        SmallButton(title: "Undo", icon: "arrow.uturn.backward", action: model.undo).disabled(!model.canUndo)
        SmallButton(title: "Start again", icon: "arrow.counterclockwise", action: model.startAgain).disabled(!model.canReset)
    }
}

private struct SmallButton: View {
    let title: String, icon: String
    let action: () -> Void
    @Environment(\.isEnabled) private var enabled
    @ScaledMetric(relativeTo: .title3) private var iconHeight = 24.0

    var body: some View {
        Button(action: action) {
            VStack(spacing: 4) {
                Image(systemName: icon).font(.title3).frame(height: iconHeight)
                Text(title).fixedSize()
            }
            .font(.body)
            .padding(.horizontal, 2)
            .frame(maxWidth: .infinity, minHeight: Size.touch)
            .contentShape(.rect)
        }
        .buttonStyle(.plain)
        .foregroundStyle(enabled ? Color.accentColor : Color.secondary.opacity(0.6))
    }
}

private struct ToolBar: View {
    @Bindable var model: EditorModel

    var body: some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 8) { buttons }.fixedSize(horizontal: false, vertical: true)
            VStack(spacing: 8) { buttons }
        }
    }

    @ViewBuilder private var buttons: some View {
        tool(.crop, "Crop", "crop")
        tool(.turn, "Turn", "rotate.right")
        tool(.light, "Light", "sun.max")
    }

    private func tool(_ tool: EditorModel.Tool, _ title: String, _ icon: String) -> some View {
        ChoiceButton(title: title, icon: icon, chosen: model.tool == tool) { model.tool = tool }
    }
}

private struct ToolControls: View {
    let model: EditorModel
    @Environment(\.dynamicTypeSize) private var textSize

    var body: some View {
        switch model.tool {
        case .crop: crop
        case .turn: turn
        case .light: light
        }
    }

    @ViewBuilder private var crop: some View {
        let large = textSize.isAccessibilitySize
        let layout = large ? AnyLayout(VStackLayout(spacing: 8)) : AnyLayout(HStackLayout(spacing: 8))
        VStack(spacing: 8) {
            layout {
                shape(.fill, "Fill the screen", "rectangle.fill", large)
                shape(.whole, "Whole photo", "rectangle.center.inset.filled", large)
                shape(.free, "My own crop", "crop", large)
            }
            .fixedSize(horizontal: false, vertical: true)
            switch model.live.shape {
            case .fill:
                SliderRow(title: "Zoom", value: Binding(get: { log2(model.zoom) }, set: { model.setZoom(pow(2, $0)) }),
                          range: 0...log2(model.maxZoom), text: { String(format: "%.1f×", pow(2, $0)) }, done: model.commit)
            case .whole:
                hint("The whole photo shows. The rest of the screen stays black.")
            case .free:
                hint("Drag the corners to choose the part you keep.")
            }
        }
    }

    private func shape(_ s: CropShape, _ title: String, _ icon: String, _ large: Bool) -> some View {
        ChoiceButton(title: title, icon: icon, chosen: model.live.shape == s, sideBySide: large) { model.set(s) }
    }

    private func hint(_ text: String) -> some View {
        Text(text).foregroundStyle(.secondary).multilineTextAlignment(.center)
            .frame(maxWidth: .infinity, minHeight: Size.touch).fixedSize(horizontal: false, vertical: true)
    }

    private var turn: some View {
        VStack(spacing: 8) {
            Button(action: model.turn) { Label("Turn", systemImage: "rotate.right") }.buttonStyle(.large)
                .accessibilityLabel("Turn a quarter to the right")
            SliderRow(title: "Straighten", value: Binding(get: { model.live.tilt }, set: { new in model.change { var r = $0; r.tilt = new; return r } }),
                      range: Recipe.tiltRange, sticky: 0.4, text: { String(format: "%.0f°", $0 == 0 ? 0 : $0) },
                      moving: { model.straightening = $0 }, done: model.commit)
        }
    }

    private var light: some View {
        VStack(spacing: 2) {
            lightRow("Brightness", \.brightness)
            lightRow("Contrast", \.contrast)
            lightRow("Colour", \.colour)
        }
    }

    private func lightRow(_ title: String, _ part: WritableKeyPath<Light, Double>) -> some View {
        SliderRow(title: title, value: Binding(get: { model.live.light[keyPath: part] }, set: { new in
            model.change { var r = $0; r.light[keyPath: part] = new.rounded(); return r }
        }), range: -100...100, sticky: 4, text: { $0 == 0 ? "0" : String(format: "%+.0f", $0) }, done: model.commit)
    }
}
