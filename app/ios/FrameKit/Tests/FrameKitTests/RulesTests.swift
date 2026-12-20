import XCTest
@testable import FrameKit

/// The worked examples both apps share.
final class RulesTests: XCTestCase {
    let v = Vectors.shared
    let screen = Screen()

    func testScreen() {
        XCTAssertEqual([screen.width, screen.height], v.screen)
        XCTAssertEqual(Geometry.longestSide, v.limit)
    }

    func testFrameLookIsTheSharedOne() {
        let shared = sharedFile(SharedLook.self, "frame-look.json")
        func colour(_ text: String) -> UInt32 { UInt32(text.dropFirst(), radix: 16)! }
        XCTAssertEqual(FrameLook.current, FrameLook(
            layers: shared.layers.map { FrameLook.Layer($0.name, $0.size[0], $0.size[1], corner: $0.corner, light: colour($0.light), dark: colour($0.dark)) },
            window: FrameLook.Shape(shared.window.size[0], shared.window.size[1], corner: shared.window.corner),
            picture: CGSize(width: shared.picture[0], height: shared.picture[1])))
    }

    /// A printed frame may have one layer, many, round corners or nothing around the picture.
    func testAnyLookCanBeDrawn() {
        let area = CGRect(x: 10, y: 20, width: 300, height: 200)
        let window = FrameLook.Shape(200, 120, corner: 5), picture = CGSize(width: 208, height: 130)
        func layers(_ n: Int) -> [FrameLook.Layer] {
            (0..<n).map { .init("\($0)", 250 - 10 * Double($0), 160 - 10 * Double($0), corner: 10, light: 0, dark: 0) }
        }
        for n in [0, 1, 4] {
            for way in [FrameWay.landscape, .portrait] {
                let look = FrameLook(layers: layers(n), window: window, picture: picture), l = look.layout(in: area, way: way)
                XCTAssertEqual(l.layers.count, n)
                let outer = l.layers.first?.rect ?? l.window.rect
                XCTAssertTrue(area.insetBy(dx: -1e-6, dy: -1e-6).contains(outer), "\(n) \(way)")
                XCTAssertTrue(abs(outer.width - area.width) < 1e-6 || abs(outer.height - area.height) < 1e-6, "as large as it fits")
                XCTAssertEqual(outer.width > outer.height, way == .landscape)
                for r in l.layers.map(\.rect) + [l.window.rect, l.picture] {
                    XCTAssertEqual(r.midX, area.midX, accuracy: 1e-6)
                    XCTAssertEqual(r.midY, area.midY, accuracy: 1e-6)
                }
                XCTAssertEqual(l.window.corner, 5 * l.scale, accuracy: 1e-9)
                XCTAssertTrue(l.picture.contains(l.window.rect))
            }
        }
    }

    func testCrops() {
        for c in v.geometry {
            let photo = PixelSize(c.photo[0], c.photo[1]), r = Recipe(c.recipe)
            XCTAssertTrue(Geometry.fitBox(photo, r).near(Box(c.box), 1e-6), c.name)
            let back = Geometry.transform(photo, r, picture: CGSize(width: 1, height: 1)).inverted()
            for p in c.points {
                let q = CGPoint(x: p.picture[0], y: p.picture[1]).applying(back)
                XCTAssertEqual(q.x, p.photo[0], accuracy: 1e-4, c.name)
                XCTAssertEqual(q.y, p.photo[1], accuracy: 1e-4, c.name)
            }
            let size = Geometry.pictureSize(photo, r, screen: screen, limit: Geometry.longestSide)
            XCTAssertEqual([size.width, size.height], c.size, c.name)
            let full = Geometry.pictureSize(photo, r, screen: screen, limit: nil)
            XCTAssertEqual([full.width, full.height], c.fullSize, c.name)
            XCTAssertEqual(Geometry.place(size, on: screen.size(r.way)), rect(c.placed), c.name)
        }
    }

    func testPlacing() {
        for p in v.placing {
            XCTAssertEqual(Geometry.place(PixelSize(p.size[0], p.size[1]), on: PixelSize(p.screen[0], p.screen[1])), rect(p.placed))
        }
    }

    func testSuggestions() {
        for s in v.suggestions {
            let r = Geometry.suggest(PixelSize(s.photo[0], s.photo[1]), way: s.way, screen: screen)
            XCTAssertEqual(r.shape, s.shape)
            XCTAssertTrue(r.box.near(Box(s.box), 1e-9))
        }
    }

    func testColours() {
        for c in v.colours {
            let m = ColourMatrix(c.light)
            for (mine, theirs) in zip(m.rows.joined(), c.matrix.joined()) { XCTAssertEqual(mine, theirs, accuracy: 1e-9) }
            for s in c.samples { XCTAssertEqual(m.apply(s.in), s.out) }
        }
    }

    private func rect(_ r: [Double]) -> CGRect { CGRect(x: r[0], y: r[1], width: r[2], height: r[3]) }
}
