import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers
@testable import FrameKit

struct Vectors: Decodable {
    struct Point: Decodable { var picture: [Double]; var photo: [Double] }
    struct Recipe: Decodable { var turns: Int; var tilt: Double; var shape: CropShape; var way: FrameWay; var box: [Double] }
    struct Crop: Decodable {
        var name: String, photo: [Int], recipe: Recipe, box: [Double], points: [Point]
        var size: [Int], fullSize: [Int], placed: [Double]
    }
    struct Suggestion: Decodable { var photo: [Int]; var way: FrameWay; var shape: CropShape; var box: [Double] }
    struct Sample: Decodable { var `in`: [Int]; var out: [Int] }
    struct Colour: Decodable { var light: Light; var matrix: [[Double]]; var samples: [Sample] }
    struct Placing: Decodable { var size: [Int]; var screen: [Int]; var placed: [Double] }
    var screen: [Int], limit: Int
    var geometry: [Crop], suggestions: [Suggestion], colours: [Colour], placing: [Placing]

    static let shared = sharedFile(Vectors.self, "vectors.json")
}

/// The frame's look, as app/shared has it.
struct SharedLook: Decodable {
    struct Layer: Decodable { var name: String, size: [Double], corner: Double, light: String, dark: String }
    struct Window: Decodable { var size: [Double], corner: Double }
    var layers: [Layer], window: Window, picture: [Double]
}

/// What may be in a scanned code.
struct SharedLinks: Decodable {
    struct Good: Decodable { var link: String, host: String, port: Int, code: String }
    struct Bad: Decodable { var link: String, why: String }
    var good: [Good], bad: [Bad]
}

/// What people may type, scan or open to use a mailbox.
struct SharedInvites: Decodable {
    struct Address: Decodable { var typed: String, url: String, debugOnly: Bool? }
    struct Password: Decodable { var typed: String, password: String }
    struct Link: Decodable { var link: String, mailbox: String, box: String, token: String, key: String, hangs: FrameWay, debugOnly: Bool? }
    struct BadText: Decodable { var typed: String, why: String }
    struct BadLink: Decodable { var link: String, why: String }
    struct List<Good: Decodable, Bad: Decodable>: Decodable { var good: [Good], bad: [Bad] }
    var addresses: List<Address, BadText>, passwords: List<Password, BadText>, invites: List<Link, BadLink>
}

/// Section 5 of the interfaces. All bytes are base64url.
struct SealedExamples: Decodable {
    struct Case: Decodable { var name: String, expect: String, key: String?, iv: String?, json: String?, item: String? }
    var photo: String, cases: [Case]
}

/// A file of app/shared, which both apps are tested against.
func sharedFile<T: Decodable>(_ type: T.Type, _ name: String) -> T { projectFile(type, "app/shared/" + name) }

func projectFile<T: Decodable>(_ type: T.Type, _ path: String) -> T {
    var url = URL(fileURLWithPath: #filePath)
    for _ in 0..<6 { url.deleteLastPathComponent() } // up to the top of the project
    return try! JSONDecoder().decode(T.self, from: Data(contentsOf: url.appending(path: path)))
}

extension Box {
    init(_ b: [Double]) { self.init(cx: b[0], cy: b[1], w: b[2], h: b[3]) }
    func near(_ o: Box, _ slack: Double) -> Bool {
        abs(cx - o.cx) < slack && abs(cy - o.cy) < slack && abs(w - o.w) < slack && abs(h - o.h) < slack
    }
}

extension Recipe {
    init(_ r: Vectors.Recipe, light: Light = Light()) {
        self.init(turns: r.turns, tilt: r.tilt, shape: r.shape, way: r.way, box: Box(r.box), light: light)
    }
}

/// Plain pixels, so two pictures can be compared.
struct Pixels {
    let width: Int, height: Int
    var data: [UInt8]

    init(_ image: CGImage) {
        width = image.width
        height = image.height
        data = [UInt8](repeating: 0, count: width * height * 4)
        data.withUnsafeMutableBytes { p in
            let c = CGContext(data: p.baseAddress, width: image.width, height: image.height, bitsPerComponent: 8, bytesPerRow: image.width * 4,
                              space: PictureMaker.sRGB, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
            c.draw(image, in: CGRect(x: 0, y: 0, width: image.width, height: image.height))
        }
    }

    func at(_ x: Int, _ y: Int) -> [Int] { (0..<3).map { Int(data[(y * width + x) * 4 + $0]) } }
}

func decode(_ jpeg: Data) -> CGImage {
    CGImageSourceCreateImageAtIndex(CGImageSourceCreateWithData(jpeg as CFData, nil)!, 0, nil)!
}

/// What the frame does with a file: the placing rule, on a black screen.
func showOnFrame(_ image: CGImage, _ screen: PixelSize) -> Pixels {
    let c = try! PictureMaker.canvas(screen)
    c.interpolationQuality = .high
    let r = Geometry.place(PixelSize(image.width, image.height), on: screen)
    c.draw(image, in: CGRect(x: r.minX, y: CGFloat(screen.height) - r.maxY, width: r.width, height: r.height))
    return Pixels(c.makeImage()!)
}

enum TestPhoto {
    /// Strong colours that stay apart after JPEG, at known places.
    static let dots: [(colour: [Int], x: Double, y: Double)] = [
        ([230, 30, 30], 0.2, 0.25), ([30, 160, 40], 0.5, 0.3), ([40, 60, 230], 0.8, 0.25),
        ([230, 200, 20], 0.25, 0.7), ([200, 40, 200], 0.55, 0.6), ([20, 190, 200], 0.8, 0.7),
    ]

    static func image(_ size: PixelSize) -> CGImage {
        let c = try! PictureMaker.canvas(size)
        c.setFillColor(CGColor(srgbRed: 0.93, green: 0.93, blue: 0.93, alpha: 1))
        c.fill(CGRect(x: 0, y: 0, width: size.width, height: size.height))
        let r = Double(min(size.width, size.height)) * 0.06
        for d in dots {
            c.setFillColor(CGColor(srgbRed: Double(d.colour[0]) / 255, green: Double(d.colour[1]) / 255, blue: Double(d.colour[2]) / 255, alpha: 1))
            c.fillEllipse(in: CGRect(x: d.x * size.w - r, y: (1 - d.y) * size.h - r, width: 2 * r, height: 2 * r))
        }
        return c.makeImage()!
    }

    /// The EXIF standard says which side of the picture the first stored row and the first
    /// stored column are. Written out from there, so it does not lean on `Geometry.upright`.
    private static let firstRowAndColumn: [Int: (row: String, column: String)] = [
        1: ("top", "left"), 2: ("top", "right"), 3: ("bottom", "right"), 4: ("bottom", "left"),
        5: ("left", "top"), 6: ("right", "top"), 7: ("right", "bottom"), 8: ("left", "bottom"),
    ]

    /// The pixels as a file with this tag has to hold them, so that the photo looks right.
    static func sideways(_ image: CGImage, tag: Int) -> CGImage {
        let side = firstRowAndColumn[tag]!, w = image.width, h = image.height
        let from = Pixels(image), size = tag >= 5 ? PixelSize(h, w) : PixelSize(w, h)
        var out = [UInt8](repeating: 255, count: w * h * 4)
        for row in 0..<size.height {
            for column in 0..<size.width {
                var x = 0, y = 0
                for (side, steps) in [(side.row, row), (side.column, column)] {
                    switch side {
                    case "left": x = steps
                    case "right": x = w - 1 - steps
                    case "top": y = steps
                    default: y = h - 1 - steps
                    }
                }
                for k in 0..<3 { out[(row * size.width + column) * 4 + k] = from.data[(y * w + x) * 4 + k] }
            }
        }
        return out.withUnsafeMutableBytes { p in
            CGContext(data: p.baseAddress, width: size.width, height: size.height, bitsPerComponent: 8, bytesPerRow: size.width * 4,
                      space: PictureMaker.sRGB, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!.makeImage()!
        }
    }

    /// Writes a file like a phone does: stored sideways if asked, with a place and a camera in it.
    static func file(_ size: PixelSize, rotation: Int = 1, type: UTType = .jpeg) -> URL {
        let stored = rotation == 1 ? image(size) : sideways(image(size), tag: rotation)
        let url = FileManager.default.temporaryDirectory.appending(path: "\(UUID().uuidString).\(type.preferredFilenameExtension!)")
        let out = CGImageDestinationCreateWithURL(url as CFURL, type.identifier as CFString, 1, nil)!
        CGImageDestinationAddImage(out, stored, [
            kCGImagePropertyOrientation: rotation,
            kCGImageDestinationLossyCompressionQuality: 0.95,
            kCGImagePropertyGPSDictionary: [kCGImagePropertyGPSLatitude: 10.5, kCGImagePropertyGPSLatitudeRef: "N",
                                            kCGImagePropertyGPSLongitude: 60.1, kCGImagePropertyGPSLongitudeRef: "W"],
            kCGImagePropertyExifDictionary: [kCGImagePropertyExifDateTimeOriginal: "2026:07:04 18:05:09"],
        ] as CFDictionary)
        precondition(CGImageDestinationFinalize(out))
        return url
    }
}

extension Pixels {
    /// The middle of every dot that can be seen completely, found by its colour.
    func dots(_ colours: [[Int]]) -> [Int: CGPoint] {
        var sums = [Int: (x: Double, y: Double, n: Double)]()
        for y in 0..<height {
            for x in 0..<width {
                let i = (y * width + x) * 4
                let p = [Int(data[i]), Int(data[i + 1]), Int(data[i + 2])]
                for (k, c) in colours.enumerated() where abs(p[0] - c[0]) + abs(p[1] - c[1]) + abs(p[2] - c[2]) < 60 {
                    let s = sums[k] ?? (0, 0, 0)
                    sums[k] = (s.x + Double(x) + 0.5, s.y + Double(y) + 0.5, s.n + 1)
                }
            }
        }
        return sums.filter { $0.value.n > 200 }.mapValues { CGPoint(x: $0.x / $0.n, y: $0.y / $0.n) }
    }

    /// The smallest rectangle that holds everything that is not black.
    func content() -> CGRect {
        var left = width, top = height, right = -1, bottom = -1
        for y in 0..<height {
            for x in 0..<width where at(x, y).reduce(0, +) > 150 {
                left = min(left, x); right = max(right, x); top = min(top, y); bottom = max(bottom, y)
            }
        }
        return CGRect(x: left, y: top, width: right - left + 1, height: bottom - top + 1)
    }
}
