import Foundation

/// Which way a frame is turned, on a wall or on a shelf.
public enum FrameWay: String, Codable, Sendable, CaseIterable {
    case landscape, portrait
}

/// The screen as it is built, always given in landscape.
public struct Screen: Codable, Equatable, Sendable {
    public var width: Int
    public var height: Int
    public init(width: Int = 1280, height: Int = 800) {
        self.width = width
        self.height = height
    }

    /// Width and height the way it is turned.
    public func size(_ way: FrameWay) -> PixelSize {
        let long = max(width, height), short = min(width, height)
        return way == .landscape ? PixelSize(long, short) : PixelSize(short, long)
    }
}

public struct PixelSize: Codable, Equatable, Hashable, Sendable {
    public var width: Int
    public var height: Int
    public init(_ width: Int, _ height: Int) {
        self.width = width
        self.height = height
    }
    public var longest: Int { max(width, height) }
    public var pixels: Int { width * height }
    var w: Double { Double(width) }
    var h: Double { Double(height) }
}

/// A box given by its centre and size. In a recipe these are fractions of the turned
/// photo, elsewhere they are pixels.
public struct Box: Codable, Equatable, Sendable {
    public var cx, cy, w, h: Double
    public init(cx: Double, cy: Double, w: Double, h: Double) {
        self.cx = cx
        self.cy = cy
        self.w = w
        self.h = h
    }
    public static let whole = Box(cx: 0.5, cy: 0.5, w: 1, h: 1)
}

public enum CropShape: String, Codable, Sendable {
    /// The frame's own shape, so the picture fills the screen.
    case fill
    /// The whole photo, with black where it does not reach.
    case whole
    /// Any shape the person likes.
    case free
}

public struct Light: Codable, Equatable, Sendable {
    public var brightness, contrast, colour: Double
    public init(brightness: Double = 0, contrast: Double = 0, colour: Double = 0) {
        self.brightness = brightness
        self.contrast = contrast
        self.colour = colour
    }
    public var isNeutral: Bool { self == Light() }
}

/// Everything the editor knows about one photo. The rules are in app/shared/editor-rules.md.
public struct Recipe: Codable, Equatable, Sendable {
    public var turns: Int
    public var tilt: Double
    public var shape: CropShape
    public var way: FrameWay
    /// The box the person chose. The one that is used comes from `Geometry.fitBox`.
    public var box: Box
    public var light: Light

    public static let tiltRange = -20.0...20.0

    public init(turns: Int = 0, tilt: Double = 0, shape: CropShape, way: FrameWay, box: Box, light: Light = Light()) {
        self.turns = turns
        self.tilt = tilt
        self.shape = shape
        self.way = way
        self.box = box
        self.light = light
    }
}

/// Undo, and back to the start.
public struct History: Sendable {
    public private(set) var current: Recipe
    private var past: [Recipe] = []
    private let start: Recipe

    public init(start: Recipe, current: Recipe? = nil) {
        self.start = start
        self.current = current ?? start
    }

    public var canUndo: Bool { !past.isEmpty }
    public var canReset: Bool { current != start }

    /// Remembers one finished change. Dragging a slider counts as one change.
    public mutating func commit(_ recipe: Recipe) {
        guard recipe != current else { return }
        past.append(current)
        current = recipe
    }

    public mutating func undo() {
        guard let last = past.popLast() else { return }
        current = last
    }

    /// Back to the start. This can be undone too, in case it was pressed by accident.
    public mutating func reset() { commit(start) }
}
