import Accelerate
import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers

public enum PictureError: Error, Equatable {
    case notAPhoto
    case outOfMemory
    case tooLarge
}

/// A photo file on the phone. It is only ever read.
public struct PhotoSource: Sendable, Equatable {
    public let url: URL
    /// Size once it is the right way up.
    public let size: PixelSize
    public let takenAt: Date?

    public init(url: URL) throws {
        guard let source = CGImageSourceCreateWithURL(url as CFURL, [kCGImageSourceShouldCache: false] as CFDictionary),
              let info = CGImageSourceCopyPropertiesAtIndex(source, 0, nil) as? [CFString: Any],
              let w = info[kCGImagePropertyPixelWidth] as? Int, let h = info[kCGImagePropertyPixelHeight] as? Int,
              w > 0, h > 0
        else { throw PictureError.notAPhoto }
        let sideways = (info[kCGImagePropertyOrientation] as? Int ?? 1) >= 5
        self.url = url
        size = sideways ? PixelSize(h, w) : PixelSize(w, h)
        let exif = info[kCGImagePropertyExifDictionary] as? [CFString: Any]
        takenAt = (exif?[kCGImagePropertyExifDateTimeOriginal] as? String).flatMap(Self.parse)
    }

    /// Camera dates have no time zone, so the phone's own is used.
    static func parse(_ text: String) -> Date? {
        let f = DateFormatter()
        f.locale = Locale(identifier: "en_US_POSIX")
        f.dateFormat = "yyyy:MM:dd HH:mm:ss"
        return f.date(from: text)
    }

    /// Reads the photo the right way up, no larger than asked. The shrinking happens while
    /// reading, so a 48 megapixel photo never has to fit in memory for a normal picture.
    public func load(longest: Int) throws -> CGImage {
        guard let source = CGImageSourceCreateWithURL(url as CFURL, [kCGImageSourceShouldCache: false] as CFDictionary)
        else { throw PictureError.notAPhoto }
        let options: [CFString: Any] = [
            kCGImageSourceCreateThumbnailFromImageAlways: true,
            kCGImageSourceCreateThumbnailWithTransform: true,
            kCGImageSourceShouldCacheImmediately: true,
            kCGImageSourceThumbnailMaxPixelSize: min(longest, size.longest),
        ]
        guard let image = CGImageSourceCreateThumbnailAtIndex(source, 0, options as CFDictionary)
        else { throw PictureError.notAPhoto }
        return image
    }
}

/// Turns a photo and a recipe into pixels. The preview calls `draw` with a small copy of
/// the photo and the finished picture calls it with a large one. Nothing else differs.
public enum PictureMaker {
    public static let sRGB = CGColorSpace(name: CGColorSpace.sRGB)!

    static func canvas(_ size: PixelSize) throws -> CGContext {
        guard let c = CGContext(data: nil, width: size.width, height: size.height, bitsPerComponent: 8, bytesPerRow: 0,
                                space: sRGB, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)
        else { throw PictureError.outOfMemory }
        return c
    }

    /// - Parameters:
    ///   - image: the upright photo at any size
    ///   - photo: the real size of the photo, which the maths is based on
    public static func draw(_ image: CGImage, photo: PixelSize, recipe: Recipe, size: PixelSize) throws -> CGImage {
        let c = try canvas(size)
        c.interpolationQuality = .high
        // From here on the top left is zero, as in the rules.
        c.translateBy(x: 0, y: CGFloat(size.height))
        c.scaleBy(x: 1, y: -1)
        c.concatenate(Geometry.transform(photo, recipe, picture: CGSize(width: size.width, height: size.height)))
        c.translateBy(x: 0, y: photo.h)
        c.scaleBy(x: 1, y: -1)
        c.draw(image, in: CGRect(x: 0, y: 0, width: photo.width, height: photo.height))
        if !recipe.light.isNeutral { colour(c, ColourMatrix(recipe.light)) }
        guard let out = c.makeImage() else { throw PictureError.outOfMemory }
        return out
    }

    private static func colour(_ c: CGContext, _ matrix: ColourMatrix) {
        guard let data = c.data else { return }
        var buffer = vImage_Buffer(data: data, height: vImagePixelCount(c.height), width: vImagePixelCount(c.width), rowBytes: c.bytesPerRow)
        // Whole numbers with 12 bits after the point. Columns are the colours put in.
        let one = 4096.0
        func n(_ x: Double) -> Int16 { Int16((x * one).rounded()) }
        let m = matrix.rows
        let table: [Int16] = [
            n(m[0][0]), n(m[1][0]), n(m[2][0]), 0,
            n(m[0][1]), n(m[1][1]), n(m[2][1]), 0,
            n(m[0][2]), n(m[1][2]), n(m[2][2]), 0,
            0, 0, 0, Int16(one),
        ]
        let post = (0..<3).map { Int32((m[$0][3] * 255 * one + one / 2).rounded()) } + [Int32(0)]
        vImageMatrixMultiply_ARGB8888(&buffer, &buffer, table, Int32(one), nil, post, vImage_Flags(kvImageNoFlags))
    }

    // MARK: The finished picture

    public struct Finished: Sendable, Equatable {
        public let jpeg: Data
        public let size: PixelSize
        /// True when "keep full size" was asked for but the phone or the 30 MB limit did not allow it.
        public let reduced: Bool
    }

    /// Limits from section 2 of the interfaces.
    public static let normalBytes = 4_000_000
    public static let fullBytes = 30_000_000

    /// Makes the JPEG that goes to the frame. Where, when and with what it was taken is left
    /// out, because the picture is drawn fresh.
    public static func finish(_ source: PhotoSource, recipe: Recipe, screen: Screen, fullSize: Bool,
                              memory: Int = freeMemory()) throws -> Finished {
        var size = Geometry.pictureSize(source.size, recipe, screen: screen, limit: fullSize ? nil : Geometry.longestSide)
        var reduced = false
        let box = Geometry.fitBox(source.size, recipe)
        if fullSize {
            // The photo and the picture are in memory together, at 4 bytes per pixel.
            let budget = max(memory / 2, 64_000_000), need = 4 * (source.size.pixels + size.pixels)
            if need > budget {
                let k = (Double(budget) / Double(need)).squareRoot()
                let limit = max(Geometry.longestSide, Int(Double(size.longest) * k))
                size = Geometry.pictureSize(source.size, recipe, screen: screen, limit: limit)
                reduced = true
            }
        }
        // Read it half as large again as needed, which keeps it sharp after straightening.
        let scale = min(1, 1.5 * max(Double(size.width) / box.w, Double(size.height) / box.h))
        let longest = fullSize && !reduced ? source.size.longest : Int((Double(source.size.longest) * scale).rounded(.up))
        let picture = try draw(try source.load(longest: longest), photo: source.size, recipe: recipe, size: size)
        let most = fullSize ? fullBytes : normalBytes
        for quality in fullSize ? [0.92, 0.85, 0.75, 0.6] : [0.88, 0.8, 0.7, 0.55] {
            let data = try jpeg(picture, quality: quality)
            if data.count <= most { return Finished(jpeg: data, size: size, reduced: reduced) }
        }
        throw PictureError.tooLarge
    }

    static func jpeg(_ image: CGImage, quality: Double) throws -> Data {
        let data = NSMutableData()
        guard let out = CGImageDestinationCreateWithData(data, UTType.jpeg.identifier as CFString, 1, nil) else { throw PictureError.outOfMemory }
        CGImageDestinationAddImage(out, image, [kCGImageDestinationLossyCompressionQuality: quality] as CFDictionary)
        guard CGImageDestinationFinalize(out) else { throw PictureError.outOfMemory }
        return data as Data
    }

    public static func freeMemory() -> Int {
        #if os(iOS)
        return Int(os_proc_available_memory())
        #else
        return Int(ProcessInfo.processInfo.physicalMemory / 2)
        #endif
    }
}
