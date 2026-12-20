import Foundation

/// Where a frame answers. Only addresses inside the home are possible, because the frame
/// talks plain HTTP and the token must never leave the house unprotected.
public struct FrameAddress: Codable, Hashable, Sendable, CustomStringConvertible {
    public let host: String
    public let port: Int

    public init?(host: String, port: Int = 80) {
        // "fe80::1%en0" is an address with the network it belongs to.
        let h = host.trimmingCharacters(in: CharacterSet(charactersIn: "[] .")).lowercased()
        guard Self.isLocal(h), (1...65535).contains(port) else { return nil }
        self.host = h
        self.port = port
    }

    /// What a person types: "photoframe.local", "192.168.1.20:8080" or a whole link.
    public init?(typed: String) {
        var text = typed.trimmingCharacters(in: .whitespacesAndNewlines)
        if !text.contains("://") { text = "http://" + text }
        guard let parts = URLComponents(string: text), parts.scheme?.lowercased() == "http", let host = parts.host, parts.user == nil else { return nil }
        self.init(host: host, port: parts.port ?? 80)
    }

    public var description: String { port == 80 ? host : "\(host):\(port)" }

    var base: URL? {
        var parts = URLComponents()
        parts.scheme = "http"
        parts.host = host.contains(":") ? "[\(host)]" : host
        parts.port = port == 80 ? nil : port
        return parts.url
    }

    static func isLocal(_ host: String) -> Bool {
        if host == "localhost" || host.hasSuffix(".local") && host.count > 6 { return true }
        let numbers = host.split(separator: ".", omittingEmptySubsequences: false).map { UInt8($0) }
        if numbers.count == 4, !numbers.contains(nil) {
            switch (numbers[0]!, numbers[1]!) {
            case (10, _), (127, _), (192, 168), (169, 254), (172, 16...31): return true
            default: return false
            }
        }
        guard host.contains(":") else { return false }
        if host == "::1" { return true }
        guard let first = UInt16(host.prefix { $0 != ":" }, radix: 16) else { return false }
        return first & 0xFFC0 == 0xFE80 || first & 0xFE00 == 0xFC00
    }
}
