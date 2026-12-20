import XCTest
@testable import FrameKit

final class EditingTests: XCTestCase {
    let photo = PixelSize(4032, 3024), screen = Screen()

    func corners(_ r: Recipe) -> [CGPoint] {
        let back = Geometry.transform(photo, r, picture: CGSize(width: 1, height: 1)).inverted()
        return [CGPoint(x: 0, y: 0), CGPoint(x: 1, y: 0), CGPoint(x: 1, y: 1), CGPoint(x: 0, y: 1)].map { $0.applying(back) }
    }

    func testNothingEverShowsOutsideThePhoto() {
        var rng = SystemRandomNumberGenerator()
        for _ in 0..<300 {
            var r = Geometry.suggest(photo, way: Bool.random() ? .landscape : .portrait, screen: screen)
            for _ in 0..<12 {
                switch Int.random(in: 0..<8, using: &rng) {
                case 0: r = Geometry.turn(photo, r, screen: screen)
                case 1: r.tilt = .random(in: Recipe.tiltRange)
                case 2: r = Geometry.pan(photo, r, dx: .random(in: -2...2), dy: .random(in: -2...2))
                case 3: r = Geometry.setZoom(photo, r, to: .random(in: 0.5...12), screen: screen)
                case 4: r = Geometry.setWay(photo, r, Bool.random() ? .landscape : .portrait, screen: screen)
                case 5: r = Geometry.setShape(photo, r, [.fill, .whole, .free].randomElement()!, screen: screen)
                default: r = Geometry.resize(photo, r, sx: .random(in: -1...1), sy: .random(in: -1...1), dx: .random(in: -3000...3000), dy: .random(in: -3000...3000))
                }
            }
            for p in corners(r) {
                XCTAssertTrue(p.x > -0.01 && p.y > -0.01 && p.x < 4032.01 && p.y < 3024.01, "\(r) \(p)")
            }
            if r.shape == .fill {
                let s = Geometry.pictureSize(photo, r, screen: screen, limit: 2560), f = screen.size(r.way)
                XCTAssertEqual(s.width * f.height, s.height * f.width)
                let b = Geometry.fitBox(photo, r)
                XCTAssertEqual(b.w / b.h, Double(f.width) / Double(f.height), accuracy: 1e-9)
            }
        }
    }

    func testStraighteningAndGoingBackGivesTheFirstCrop() {
        var r = Geometry.suggest(photo, way: .landscape, screen: screen)
        let before = Geometry.fitBox(photo, r)
        r.tilt = 12
        XCTAssertLessThan(Geometry.fitBox(photo, r).w, before.w)
        r.tilt = 0
        XCTAssertEqual(Geometry.fitBox(photo, r), before)
    }

    func testFourTurnsComeBackToTheSamePicture() {
        let r = Recipe(shape: .free, way: .landscape, box: Box(cx: 0.3, cy: 0.6, w: 0.2, h: 0.5))
        var t = r
        for _ in 0..<4 { t = Geometry.turn(photo, t, screen: screen) }
        XCTAssertEqual(t.turns, 0)
        XCTAssertTrue(t.box.near(r.box, 1e-12))
    }

    func testPanFollowsTheFinger() {
        var r = Geometry.suggest(photo, way: .landscape, screen: screen)
        r = Geometry.setZoom(photo, r, to: 3, screen: screen)
        r.tilt = 8
        let to = { (r: Recipe) in Geometry.transform(self.photo, r, picture: CGSize(width: 1280, height: 800)) }
        let spot = CGPoint(x: 2000, y: 1400), before = spot.applying(to(r))
        let after = spot.applying(to(Geometry.pan(photo, r, dx: 100.0 / 1280, dy: -50.0 / 800)))
        XCTAssertEqual(after.x - before.x, 100, accuracy: 1e-6)
        XCTAssertEqual(after.y - before.y, -50, accuracy: 1e-6)
    }

    func testResizeKeepsTheOppositeCorner() {
        var r = Recipe(tilt: 10, shape: .free, way: .landscape, box: Box(cx: 0.5, cy: 0.5, w: 0.4, h: 0.4))
        let before = corners(r)[0]
        r = Geometry.resize(photo, r, sx: 1, sy: 1, dx: 300, dy: 9000)
        let after = corners(r)[0]
        XCTAssertEqual(before.x, after.x, accuracy: 0.01)
        XCTAssertEqual(before.y, after.y, accuracy: 0.01)
    }

    func testUndoAndStartAgain() {
        let start = Geometry.suggest(photo, way: .landscape, screen: screen)
        var h = History(start: start)
        XCTAssertFalse(h.canUndo || h.canReset)
        h.commit(start)
        XCTAssertFalse(h.canUndo, "no change, nothing to undo")
        let turned = Geometry.turn(photo, start, screen: screen)
        h.commit(turned)
        var bright = turned
        bright.light.brightness = 30
        h.commit(bright)
        h.undo()
        XCTAssertEqual(h.current, turned)
        h.commit(bright)
        h.reset()
        XCTAssertEqual(h.current, start)
        XCTAssertFalse(h.canReset)
        h.undo()
        XCTAssertEqual(h.current, bright, "start again can be undone")
    }
}
