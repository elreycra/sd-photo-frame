import CoreGraphics
import Foundation

/// The maths of app/shared/editor-rules.md. The preview and the finished picture both
/// come from here, which is why they agree.
public enum Geometry {
    public static let longestSide = 2560
    /// The smallest side of a crop box, as a part of the photo's shortest side.
    public static let smallestBox = 0.08

    static func round(_ x: Double) -> Int { Int((x + 0.5).rounded(.down)) }

    /// The photo's size after its quarter turns.
    public static func turned(_ photo: PixelSize, _ turns: Int) -> PixelSize {
        turns % 2 == 0 ? photo : PixelSize(photo.height, photo.width)
    }

    // MARK: Crop boxes

    /// The largest box with the frame's shape. As a fraction of the turned photo.
    public static func fillBox(_ photo: PixelSize, turns: Int, way: FrameWay, screen: Screen) -> Box {
        let t = turned(photo, turns), s = screen.size(way)
        let k = min(t.w / s.w, t.h / s.h)
        let w = s.w * k / t.w, h = s.h * k / t.h
        return Box(cx: 0.5, cy: h / 2 + (1 - h) / 3, w: w, h: h)
    }

    /// What the app offers before anyone touches the photo.
    public static func suggest(_ photo: PixelSize, way: FrameWay, screen: Screen) -> Recipe {
        let box = fillBox(photo, turns: 0, way: way, screen: screen)
        if box.w * box.h >= 0.7 { return Recipe(shape: .fill, way: way, box: box) }
        return Recipe(shape: .whole, way: way, box: .whole)
    }

    /// The box that is really used: kept inside the photo, in pixels of the turned photo.
    public static func fitBox(_ photo: PixelSize, _ r: Recipe) -> Box {
        let t = turned(photo, r.turns)
        var w = r.box.w * t.w, h = r.box.h * t.h
        let c = abs(cos(r.tilt * .pi / 180)), s = abs(sin(r.tilt * .pi / 180))
        var ex = (w * c + h * s) / 2, ey = (w * s + h * c) / 2
        let f = min(1, t.w / (2 * ex), t.h / (2 * ey))
        w *= f; h *= f; ex *= f; ey *= f
        return Box(cx: min(max(r.box.cx * t.w, ex), t.w - ex), cy: min(max(r.box.cy * t.h, ey), t.h - ey), w: w, h: h)
    }

    /// Pixels of the turned photo back to fractions.
    static func fraction(_ b: Box, of t: PixelSize) -> Box {
        Box(cx: b.cx / t.w, cy: b.cy / t.h, w: b.w / t.w, h: b.h / t.h)
    }

    // MARK: Changes made in the editor

    /// The same zoom and middle, in the shape of a frame that may hang another way.
    static func refill(_ photo: PixelSize, _ r: Recipe, zoom: Double, way: FrameWay, screen: Screen) -> Recipe {
        var out = r
        let full = fillBox(photo, turns: r.turns, way: way, screen: screen)
        out.shape = .fill
        out.way = way
        out.box = zoom <= 1.0001 ? full : Box(cx: r.box.cx, cy: r.box.cy, w: full.w / zoom, h: full.h / zoom)
        return out
    }

    /// 1 when the box is as large as it can be.
    public static func zoom(_ photo: PixelSize, _ r: Recipe, screen: Screen) -> Double {
        switch r.shape {
        case .fill: return max(1, fillBox(photo, turns: r.turns, way: r.way, screen: screen).w / r.box.w)
        case .whole, .free: return max(1, 1 / max(r.box.w, r.box.h))
        }
    }

    public static func maxZoom(_ photo: PixelSize) -> Double { max(1.5, min(8, Double(min(photo.width, photo.height)) / 200)) }

    public static func setZoom(_ photo: PixelSize, _ r: Recipe, to zoom: Double, screen: Screen) -> Recipe {
        let z = min(max(zoom, 1), maxZoom(photo))
        let full = fillBox(photo, turns: r.turns, way: r.way, screen: screen)
        var out = r
        guard r.shape == .fill else { return r }
        let now = fraction(fitBox(photo, r), of: turned(photo, r.turns))
        out.box = Box(cx: now.cx, cy: now.cy, w: full.w / z, h: full.h / z)
        return out
    }

    public static func setShape(_ photo: PixelSize, _ r: Recipe, _ shape: CropShape, screen: Screen) -> Recipe {
        var out = r
        out.shape = shape
        switch shape {
        case .fill: out.box = fillBox(photo, turns: r.turns, way: r.way, screen: screen)
        case .whole: out.box = .whole
        case .free: out.box = fraction(fitBox(photo, r), of: turned(photo, r.turns)) // start from what is shown now
        }
        return out
    }

    public static func setWay(_ photo: PixelSize, _ r: Recipe, _ way: FrameWay, screen: Screen) -> Recipe {
        guard way != r.way else { return r }
        if r.shape == .fill { return refill(photo, r, zoom: zoom(photo, r, screen: screen), way: way, screen: screen) }
        var out = r
        out.way = way
        return out
    }

    public static func turn(_ photo: PixelSize, _ r: Recipe, screen: Screen) -> Recipe {
        let z = zoom(photo, r, screen: screen)
        var out = r
        out.turns = (r.turns + 1) % 4
        out.box = Box(cx: 1 - r.box.cy, cy: r.box.cx, w: r.box.h, h: r.box.w)
        return r.shape == .fill ? refill(photo, out, zoom: z, way: r.way, screen: screen) : out
    }

    /// Moves the photo under the box. `dx` and `dy` are fractions of the picture, and
    /// positive values push the photo to the right and down.
    public static func pan(_ photo: PixelSize, _ r: Recipe, dx: Double, dy: Double) -> Recipe {
        let t = turned(photo, r.turns), b = fitBox(photo, r), a = -r.tilt * .pi / 180
        let x = -dx * b.w, y = -dy * b.h
        var out = r
        out.box.cx = (b.cx + x * cos(a) - y * sin(a)) / t.w
        out.box.cy = (b.cy + x * sin(a) + y * cos(a)) / t.h
        // Keep the middle inside, so dragging back responds at once.
        let kept = fitBox(photo, out)
        out.box.cx = kept.cx / t.w
        out.box.cy = kept.cy / t.h
        return out
    }

    /// Drags an edge or corner of a free crop box. `sx` and `sy` say which one: -1 for
    /// left or top, 1 for right or bottom, 0 for not at all. `dx` and `dy` are pixels of
    /// the turned photo, measured along the box. The opposite side stays where it is.
    public static func resize(_ photo: PixelSize, _ r: Recipe, sx: Int, sy: Int, dx: Double, dy: Double) -> Recipe {
        let t = turned(photo, r.turns), start = fitBox(photo, r), a = -r.tilt * .pi / 180
        let least = smallestBox * min(t.w, t.h)
        let wantW = max(least, start.w + Double(sx) * dx) - start.w
        let wantH = max(least, start.h + Double(sy) * dy) - start.h

        func box(_ k: Double, _ l: Double) -> Box {
            let gw = wantW * k, gh = wantH * l
            let mx = Double(sx) * gw / 2, my = Double(sy) * gh / 2
            return Box(cx: start.cx + mx * cos(a) - my * sin(a), cy: start.cy + mx * sin(a) + my * cos(a),
                       w: start.w + gw, h: start.h + gh)
        }
        func inside(_ b: Box) -> Bool {
            let c = abs(cos(a)), s = abs(sin(a)), slack = 1e-6
            let ex = (b.w * c + b.h * s) / 2, ey = (b.w * s + b.h * c) / 2
            return b.cx - ex >= -slack && b.cy - ey >= -slack && b.cx + ex <= t.w + slack && b.cy + ey <= t.h + slack
        }
        /// The furthest an edge can go before a corner leaves the photo.
        func reach(_ make: (Double) -> Box) -> Double {
            if inside(make(1)) { return 1 }
            var lo = 0.0, hi = 1.0
            for _ in 0..<30 {
                let mid = (lo + hi) / 2
                if inside(make(mid)) { lo = mid } else { hi = mid }
            }
            return lo
        }
        // One direction after the other, so a corner slides along the edge of the photo.
        let k = reach { box($0, 0) }
        let l = reach { box(k, $0) }
        var out = r
        out.shape = .free
        out.box = fraction(box(k, l), of: t)
        return out
    }

    // MARK: Pixels

    /// From pixels as a file stores them to pixels of the upright photo, whose size is given.
    static func upright(_ photo: PixelSize, tag: Int) -> CGAffineTransform {
        let w = photo.w, h = photo.h
        switch tag {
        case 2: return CGAffineTransform(a: -1, b: 0, c: 0, d: 1, tx: w, ty: 0)
        case 3: return CGAffineTransform(a: -1, b: 0, c: 0, d: -1, tx: w, ty: h)
        case 4: return CGAffineTransform(a: 1, b: 0, c: 0, d: -1, tx: 0, ty: h)
        case 5: return CGAffineTransform(a: 0, b: 1, c: 1, d: 0, tx: 0, ty: 0)
        case 6: return CGAffineTransform(a: 0, b: 1, c: -1, d: 0, tx: w, ty: 0)
        case 7: return CGAffineTransform(a: 0, b: -1, c: -1, d: 0, tx: w, ty: h)
        case 8: return CGAffineTransform(a: 0, b: -1, c: 1, d: 0, tx: 0, ty: h)
        default: return .identity
        }
    }

    /// From pixels of the upright photo to pixels of a picture of the given size.
    public static func transform(_ photo: PixelSize, _ r: Recipe, picture: CGSize) -> CGAffineTransform {
        let b = fitBox(photo, r)
        let turn: CGAffineTransform // upright photo to turned photo
        switch r.turns {
        case 1: turn = CGAffineTransform(a: 0, b: 1, c: -1, d: 0, tx: photo.h, ty: 0)
        case 2: turn = CGAffineTransform(a: -1, b: 0, c: 0, d: -1, tx: photo.w, ty: photo.h)
        case 3: turn = CGAffineTransform(a: 0, b: -1, c: 1, d: 0, tx: 0, ty: photo.w)
        default: turn = .identity
        }
        return turn
            .concatenating(CGAffineTransform(translationX: -b.cx, y: -b.cy))
            .concatenating(CGAffineTransform(rotationAngle: r.tilt * .pi / 180))
            .concatenating(CGAffineTransform(scaleX: picture.width / b.w, y: picture.height / b.h))
            .concatenating(CGAffineTransform(translationX: picture.width / 2, y: picture.height / 2))
    }

    /// The size of the finished picture. No limit means "keep full size".
    public static func pictureSize(_ photo: PixelSize, _ r: Recipe, screen: Screen, limit: Int?) -> PixelSize {
        let b = fitBox(photo, r)
        if r.shape == .fill {
            let s = screen.size(r.way), g = gcd(s.width, s.height)
            let a = s.width / g, c = s.height / g
            var k = Int((min(b.w / Double(a), b.h / Double(c)) + 1e-6).rounded(.down))
            if let limit { k = min(k, limit / max(a, c)) }
            k = max(2, k - k % 2)
            return PixelSize(a * k, c * k)
        }
        let s = limit.map { min(1, Double($0) / max(b.w, b.h)) } ?? 1
        return PixelSize(max(1, round(b.w * s)), max(1, round(b.h * s)))
    }

    /// Where the frame puts a picture on its screen. Section 3 of the interfaces.
    public static func place(_ picture: PixelSize, on screen: PixelSize) -> CGRect {
        if picture.width * screen.height == picture.height * screen.width {
            return CGRect(x: 0, y: 0, width: screen.width, height: screen.height)
        }
        let s = min(screen.w / picture.w, screen.h / picture.h)
        let w = round(picture.w * s), h = round(picture.h * s)
        return CGRect(x: (screen.width - w) / 2, y: (screen.height - h) / 2, width: w, height: h)
    }

    static func gcd(_ a: Int, _ b: Int) -> Int { b == 0 ? a : gcd(b, a % b) }
}

/// The sizes of the drawn frame in millimetres, landscape. Sources in editor-rules.md.
public enum FrameLook {
    public static let outside = CGSize(width: 284, height: 233)
    public static let mat = CGSize(width: 241.3, height: 190.3)
    public static let window = CGSize(width: 214.58, height: 133.36)
    public static let picture = CGSize(width: 216.58, height: 135.36)

    public struct Layout: Equatable, Sendable {
        public var outside, mat, window, picture: CGRect
        /// Points per millimetre.
        public var scale: CGFloat
    }

    /// Draws the frame as large as it fits, in the middle of `area`.
    public static func layout(in area: CGRect, way: FrameWay) -> Layout {
        func hang(_ s: CGSize) -> CGSize { way == .landscape ? s : CGSize(width: s.height, height: s.width) }
        let o = hang(outside)
        let k = min(area.width / o.width, area.height / o.height)
        func centred(_ s: CGSize) -> CGRect {
            let h = hang(s)
            return CGRect(x: area.midX - h.width * k / 2, y: area.midY - h.height * k / 2, width: h.width * k, height: h.height * k)
        }
        return Layout(outside: centred(outside), mat: centred(mat), window: centred(window), picture: centred(picture), scale: k)
    }
}

extension Geometry {
    /// Where the finished picture of a recipe ends up on a frame that hangs this way.
    public static func placeOnFrame(_ photo: PixelSize, _ r: Recipe, hangs: FrameWay, screen: Screen) -> CGRect {
        place(pictureSize(photo, r, screen: screen, limit: longestSide), on: screen.size(hangs))
    }

    /// Whether black will show next to or above the picture on the real frame.
    public static func blackOnFrame(_ photo: PixelSize, _ r: Recipe, hangs: FrameWay, screen: Screen) -> (sides: Bool, aboveAndBelow: Bool) {
        let p = placeOnFrame(photo, r, hangs: hangs, screen: screen), s = screen.size(hangs)
        return (p.width < s.w - 1, p.height < s.h - 1)
    }
}
