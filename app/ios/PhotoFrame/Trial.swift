import Foundation

/// Launch arguments for the screen tests. They do nothing in the app people get.
enum Trial {
    /// `-fresh`: start as if the app was just installed.
    static let fresh = has("-fresh")
    /// `-findNothing`: do not look for frames, so a test never meets someone else's fake frame.
    static let findNothing = has("-findNothing")
    /// `-restless`: the frame is asked five times a second, and every answer counts as news. The
    /// phone's photo picker must cope with screens that are drawn again all the time.
    static let restless = has("-restless")
    /// `-scanned <text> <text>…` at the end: what the camera reads, because a simulator has none.
    static let scanned: [String]? = {
        #if DEBUG
        let all = CommandLine.arguments
        return all.firstIndex(of: "-scanned").map { Array(all[($0 + 1)...]) }
        #else
        return nil
        #endif
    }()

    private static func has(_ name: String) -> Bool {
        #if DEBUG
        CommandLine.arguments.contains(name)
        #else
        false
        #endif
    }
}
