import XCTest
@testable import FrameKit

/// The worked examples both apps share.
final class RulesTests: XCTestCase {
    let v = Vectors.shared
    let screen = Screen()

    func testFrameDrawing() {
        XCTAssertEqual([screen.width, screen.height], v.screen)
        XCTAssertEqual(Geometry.longestSide, v.limit)
        for (name, size) in ["outside": FrameLook.outside, "mat": FrameLook.mat, "window": FrameLook.window, "picture": FrameLook.picture] {
            XCTAssertEqual([size.width, size.height], v.look[name])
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
