import Foundation

/// Brightness, contrast and colour as one matrix on sRGB values from 0 to 1.
public struct ColourMatrix: Equatable, Sendable {
    /// Three rows of red, green, blue and a fixed part.
    public let rows: [[Double]]

    public init(_ light: Light) {
        let b = light.brightness / 100, c = light.contrast / 100, s = light.colour / 100
        let sat = s < 0 ? 1 + s : 1 + 0.8 * s
        let con = c < 0 ? 1 + 0.5 * c : 1 + 0.6 * c
        let grey = [0.2126, 0.7152, 0.0722]
        rows = (0..<3).map { i in
            (0..<3).map { j in con * ((1 - sat) * grey[j] + (i == j ? sat : 0)) } + [0.5 * (1 - con) + 0.25 * b]
        }
    }

    public func apply(_ rgb: [Int]) -> [Int] {
        rows.map { row in
            let x = (0..<3).reduce(row[3]) { $0 + row[$1] * Double(rgb[$1]) / 255 }
            return Geometry.round(min(max(x, 0), 1) * 255)
        }
    }
}
