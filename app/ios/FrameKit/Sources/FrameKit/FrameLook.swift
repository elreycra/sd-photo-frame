import CoreGraphics

/// How the frame around the picture is drawn: the Classic look, which the owner chose. **It can
/// still change, and this file is the only one to change then.** It is a copy of
/// app/shared/frame-look.json, and a test compares the two.
public struct FrameLook: Equatable, Sendable {
    public static let current = FrameLook(
        layers: [
            Layer("rail", 282.58, 201.36, corner: 0.75, light: 0x7E4E30, dark: 0x7E4E30),
            Layer("inner slope", 264.58, 183.36, light: 0x6B4128, dark: 0x6B4128),
            Layer("liner", 242.58, 161.36, light: 0xF0EADC, dark: 0xF0EADC),
        ],
        window: Shape(214.58, 133.36),
        picture: CGSize(width: 216.58, height: 135.36))

    /// Sizes in millimetres, for a frame in landscape.
    public struct Shape: Equatable, Sendable {
        public var size: CGSize
        /// Radius of the corners.
        public var corner: CGFloat

        public init(_ width: CGFloat, _ height: CGFloat, corner: CGFloat = 0) {
            size = CGSize(width: width, height: height)
            self.corner = corner
        }
    }

    public struct Layer: Equatable, Sendable {
        public var name: String
        public var shape: Shape
        /// The colour when the phone is in light and in dark mode, like 0x2E2824.
        public var light: UInt32, dark: UInt32

        public init(_ name: String, _ width: CGFloat, _ height: CGFloat, corner: CGFloat = 0, light: UInt32, dark: UInt32) {
            self.name = name
            shape = Shape(width, height, corner: corner)
            self.light = light
            self.dark = dark
        }
    }

    /// From the wall towards the picture. Any number of them, also none.
    public var layers: [Layer]
    /// What can be seen of the screen.
    public var window: Shape
    /// The part of the screen that lights up. Its edge is behind the window.
    public var picture: CGSize

    public init(layers: [Layer], window: Shape, picture: CGSize) {
        self.layers = layers
        self.window = window
        self.picture = picture
    }

    // MARK: On the phone's screen

    /// A shape in points.
    public struct Placed: Equatable, Sendable {
        public var rect: CGRect
        public var corner: CGFloat
    }

    public struct Layout: Equatable, Sendable {
        /// In the order of `layers`.
        public var layers: [Placed]
        public var window: Placed
        public var picture: CGRect
        /// Points per millimetre.
        public var scale: CGFloat
    }

    /// The whole frame in millimetres, the way it is turned.
    public func outside(_ way: FrameWay) -> CGSize { turned((layers.first?.shape ?? window).size, way) }

    /// The frame as large as it fits, in the middle of `area`.
    public func layout(in area: CGRect, way: FrameWay) -> Layout {
        let o = outside(way), k = min(area.width / o.width, area.height / o.height)
        func place(_ size: CGSize) -> CGRect {
            let s = turned(size, way)
            return CGRect(x: area.midX - s.width * k / 2, y: area.midY - s.height * k / 2, width: s.width * k, height: s.height * k)
        }
        return Layout(layers: layers.map { Placed(rect: place($0.shape.size), corner: $0.shape.corner * k) },
                      window: Placed(rect: place(window.size), corner: window.corner * k), picture: place(picture), scale: k)
    }

    private func turned(_ s: CGSize, _ way: FrameWay) -> CGSize { way == .landscape ? s : CGSize(width: s.height, height: s.width) }
}
