import Foundation

/// Reads the first part of a JPEG to check it against section 2 of the interfaces.
public struct JPEGInfo: Equatable, Sendable {
    public var size = PixelSize(0, 0)
    public var baseline = false
    /// 4:2:0, the only kind the frame promises to show.
    public var halfColour = false
    public var hasLocation = false
    /// The rotation tag. 1 means nothing left to turn.
    public var rotation = 1

    public init?(_ data: Data) {
        let d = [UInt8](data.prefix(1 << 20))
        guard d.count > 4, d[0] == 0xFF, d[1] == 0xD8 else { return nil }
        var i = 2
        while i + 4 <= d.count, d[i] == 0xFF {
            let marker = d[i + 1], length = Int(d[i + 2]) << 8 | Int(d[i + 3])
            let body = i + 4, end = i + 2 + length
            guard end <= d.count, length >= 2 else { return nil }
            switch marker {
            case 0xC0...0xC3, 0xC5...0xC7, 0xC9...0xCB, 0xCD...0xCF:
                guard length >= 8 else { return nil }
                baseline = marker == 0xC0
                size = PixelSize(Int(d[body + 3]) << 8 | Int(d[body + 4]), Int(d[body + 1]) << 8 | Int(d[body + 2]))
                let parts = Int(d[body + 5])
                guard end >= body + 6 + parts * 3 else { return nil }
                halfColour = parts == 3 && (0..<3).map { d[body + 7 + $0 * 3] } == [0x22, 0x11, 0x11]
                return
            case 0xE1:
                readExif(d[body..<end])
            default: break
            }
            i = end
        }
        return nil
    }

    private mutating func readExif(_ d: ArraySlice<UInt8>) {
        guard d.count > 14, Array(d.prefix(6)) == Array("Exif\0\0".utf8) else { return }
        let t = Array(d.dropFirst(6)), little = t[0] == 0x49
        func n(_ at: Int, _ count: Int) -> Int {
            guard at >= 0, at + count <= t.count else { return 0 }
            let bytes = t[at..<at + count]
            return (little ? bytes.reversed() : Array(bytes)).reduce(0) { $0 << 8 | Int($1) }
        }
        let table = n(4, 4)
        for k in 0..<n(table, 2) {
            let entry = table + 2 + k * 12
            if n(entry, 2) == 0x8825 { hasLocation = true }
            if n(entry, 2) == 0x0112 { rotation = n(entry + 8, 2) }
        }
    }
}
