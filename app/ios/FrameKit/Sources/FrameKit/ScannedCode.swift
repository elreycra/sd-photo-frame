import Foundation

/// What the code on the frame's screen holds: `http://photoframe.local/#c=123456`. Rules in
/// app/shared/app-design.md, under Scanning. Anyone can print a code, so everything that is
/// not exactly this is refused.
public struct ScannedCode: Equatable, Sendable {
    public let address: FrameAddress
    /// The 6 digits.
    public let digits: String

    public init?(_ text: String) {
        guard let p = URLComponents(string: text), p.scheme?.lowercased() == "http", p.user == nil, p.password == nil,
              let host = p.host, FrameAddress.isName(host.lowercased()) || FrameAddress.isPrivate(host) == true,
              p.path.isEmpty || p.path == "/", p.query == nil,
              let code = p.fragment?.wholeMatch(of: #/c=([0-9]{6})/#),
              let address = FrameAddress(host: host, port: p.port ?? 80) else { return nil }
        self.address = address
        digits = String(code.1)
    }
}
