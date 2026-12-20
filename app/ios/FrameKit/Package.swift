// swift-tools-version: 6.0
import PackageDescription

// Everything that does not need a screen: the maths, the picture maker and the talk
// with the frame. It also builds for macOS, so `swift test` runs without a simulator.
let package = Package(
    name: "FrameKit",
    platforms: [.iOS(.v17), .macOS(.v14)],
    products: [.library(name: "FrameKit", targets: ["FrameKit"])],
    targets: [
        .target(name: "FrameKit"),
        // The tests look at millions of pixels one by one. Without -O that takes minutes.
        .testTarget(name: "FrameKitTests", dependencies: ["FrameKit"], swiftSettings: [.unsafeFlags(["-O"])]),
    ]
)
