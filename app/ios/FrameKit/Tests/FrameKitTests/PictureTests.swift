import UniformTypeIdentifiers
import XCTest
@testable import FrameKit

/// The promise of the editor: what you see is what the frame shows.
final class PictureTests: XCTestCase {
    let screen = Screen()

    /// Every example of the shared file, plus colour, drawn both ways and compared.
    func testFinishedPictureMatchesThePreview() throws {
        for c in Vectors.shared.geometry where c.photo[0] >= 1000 && c.photo[0] <= 4032 {
            let size = PixelSize(c.photo[0], c.photo[1])
            for light in [Light(), Light(brightness: 10, contrast: 20, colour: -30)] {
                let r = Recipe(c.recipe, light: light), url = TestPhoto.file(size)
                defer { try? FileManager.default.removeItem(at: url) }
                let source = try PhotoSource(url: url), on = screen.size(r.way)

                let finished = try PictureMaker.finish(source, recipe: r, screen: screen, fullSize: false)
                let real = showOnFrame(decode(finished.jpeg), on)

                // The editor draws from a small copy, straight at the size on the screen.
                let small = try source.load(longest: 2048), place = Geometry.place(finished.size, on: on)
                let seen = try PictureMaker.draw(small, photo: size, recipe: r, size: PixelSize(Int(place.width), Int(place.height)))
                let preview = showOnFrame(seen, on)

                let a = real.content(), b = preview.content()
                for (x, y) in [(a.minX, b.minX), (a.maxX, b.maxX), (a.minY, b.minY), (a.maxY, b.maxY)] {
                    XCTAssertEqual(x, y, accuracy: 1, "\(c.name): borders")
                }
                XCTAssertEqual(b.minX, place.minX, accuracy: 1, c.name)
                XCTAssertEqual(b.width, place.width, accuracy: 2, c.name)

                let m = ColourMatrix(light), colours = TestPhoto.dots.map { m.apply($0.colour) }
                let p = real.dots(colours), q = preview.dots(colours)
                XCTAssertFalse(q.isEmpty, "\(c.name): no dots seen")
                XCTAssertEqual(Set(p.keys), Set(q.keys), c.name)
                for k in q.keys where p[k] != nil {
                    XCTAssertEqual(p[k]!.x, q[k]!.x, accuracy: 1, "\(c.name): dot \(k)")
                    XCTAssertEqual(p[k]!.y, q[k]!.y, accuracy: 1, "\(c.name): dot \(k)")
                }

                var difference = 0
                for i in 0..<real.data.count where i % 4 != 3 { difference += abs(Int(real.data[i]) - Int(preview.data[i])) }
                XCTAssertLessThan(Double(difference) / Double(real.data.count * 3 / 4), 2, "\(c.name): average difference per colour, out of 255")
            }
        }
    }

    /// Dots land where the shared maths says, so a mirrored or upside down picture cannot pass.
    func testDotsAreWhereTheyShouldBe() throws {
        let size = PixelSize(3000, 2000), small = StoredImage(TestPhoto.image(size))
        for turns in 0..<4 {
            let r = Recipe(turns: turns, tilt: 5, shape: .whole, way: .landscape, box: .whole)
            let out = Geometry.pictureSize(size, r, screen: screen, limit: 1280)
            let found = Pixels(try PictureMaker.draw(small, photo: size, recipe: r, size: out)).dots(TestPhoto.dots.map(\.colour))
            let t = Geometry.transform(size, r, picture: CGSize(width: out.width, height: out.height))
            XCTAssertGreaterThan(found.count, 3)
            for (k, p) in found {
                let want = CGPoint(x: TestPhoto.dots[k].x * 3000, y: TestPhoto.dots[k].y * 2000).applying(t)
                guard CGRect(x: 60, y: 60, width: out.width - 120, height: out.height - 120).contains(want) else { continue }
                XCTAssertEqual(p.x, want.x, accuracy: 1, "turns \(turns)")
                XCTAssertEqual(p.y, want.y, accuracy: 1, "turns \(turns)")
            }
        }
    }

    func testFileFollowsTheInterface() throws {
        for type in [UTType.jpeg, .heic, .png] {
            for rotation in [1, 6] {
                let size = PixelSize(3024, 4032), url = TestPhoto.file(size, rotation: rotation, type: type)
                defer { try? FileManager.default.removeItem(at: url) }
                let before = try Data(contentsOf: url)
                let source = try PhotoSource(url: url)
                XCTAssertEqual(source.size, size, "\(type) \(rotation)")
                let r = Geometry.suggest(size, way: .landscape, screen: screen)
                let out = try PictureMaker.finish(source, recipe: r, screen: screen, fullSize: false)
                let info = try XCTUnwrap(JPEGInfo(out.jpeg))
                XCTAssertEqual(info, JPEGInfo.expected(out.size), "\(type) \(rotation)")
                XCTAssertLessThanOrEqual(out.size.longest, 2560)
                XCTAssertLessThanOrEqual(out.jpeg.count, PictureMaker.normalBytes)
                XCTAssertEqual(try Data(contentsOf: url), before, "the original must not change")
                // Upright: the red dot is in the top left quarter.
                let red = try XCTUnwrap(Pixels(decode(out.jpeg)).dots([TestPhoto.dots[0].colour])[0])
                XCTAssertEqual(red.x / Double(out.size.width), 0.2, accuracy: 0.01)
                XCTAssertEqual(red.y / Double(out.size.height), 0.25, accuracy: 0.01)
            }
        }
    }

    /// Every way a phone can store a photo, in every type. All six dots are checked, so a
    /// mirrored photo cannot pass either.
    func testEveryRotationTagInEveryType() throws {
        let size = PixelSize(900, 1200)
        for type in [UTType.jpeg, .heic, .png] {
            for tag in 1...8 {
                let url = TestPhoto.file(size, rotation: tag, type: type)
                defer { try? FileManager.default.removeItem(at: url) }
                let source = try PhotoSource(url: url)
                XCTAssertEqual(source.size, size, "\(type) \(tag)")
                XCTAssertEqual(source.tag, tag, "\(type)")
                for longest in [1200, 500] {
                    let r = Recipe(shape: .whole, way: .portrait, box: .whole)
                    let seen = Pixels(try PictureMaker.draw(source.load(longest: longest), photo: size, recipe: r, size: size))
                    let found = seen.dots(TestPhoto.dots.map(\.colour))
                    XCTAssertEqual(found.count, 6, "\(type) \(tag) at \(longest)")
                    for (k, p) in found {
                        XCTAssertEqual(p.x, TestPhoto.dots[k].x * 900, accuracy: 2, "\(type) \(tag) at \(longest): dot \(k)")
                        XCTAssertEqual(p.y, TestPhoto.dots[k].y * 1200, accuracy: 2, "\(type) \(tag) at \(longest): dot \(k)")
                    }
                }
            }
        }
    }

    func testFullSizeKeepsThePixels() throws {
        let size = PixelSize(8064, 6048), url = TestPhoto.file(size, type: .heic)
        defer { try? FileManager.default.removeItem(at: url) }
        let source = try PhotoSource(url: url)
        let r = Geometry.setShape(size, Geometry.suggest(size, way: .landscape, screen: screen), .whole, screen: screen)
        let out = try PictureMaker.finish(source, recipe: r, screen: screen, fullSize: true)
        XCTAssertEqual(out.size, size)
        XCTAssertFalse(out.reduced)
        XCTAssertLessThanOrEqual(out.jpeg.count, PictureMaker.fullBytes)
        XCTAssertEqual(JPEGInfo(out.jpeg), JPEGInfo.expected(size))

        let tight = try PictureMaker.finish(source, recipe: r, screen: screen, fullSize: true, memory: 300_000_000)
        XCTAssertTrue(tight.reduced, "a phone with little memory shrinks it and says so")
        XCTAssertLessThan(tight.size.pixels, size.pixels)
        XCTAssertGreaterThanOrEqual(tight.size.longest, 2560)
    }

    func testDateIsRead() throws {
        let url = TestPhoto.file(PixelSize(400, 300))
        defer { try? FileManager.default.removeItem(at: url) }
        let date = try XCTUnwrap(PhotoSource(url: url).takenAt)
        XCTAssertEqual(Calendar.current.component(.hour, from: date), 18)
    }

    func testSomethingElseIsRefused() throws {
        let url = FileManager.default.temporaryDirectory.appending(path: "\(UUID()).jpg")
        try Data("not a photo".utf8).write(to: url)
        defer { try? FileManager.default.removeItem(at: url) }
        XCTAssertThrowsError(try PhotoSource(url: url)) { XCTAssertEqual($0 as? PictureError, .notAPhoto) }
        XCTAssertNil(JPEGInfo(Data("not a photo".utf8)))
    }
}

extension JPEGInfo {
    static func expected(_ size: PixelSize) -> JPEGInfo {
        var i = JPEGInfo(decodeOnly: size)
        i.baseline = true
        i.halfColour = true
        return i
    }
    private init(decodeOnly size: PixelSize) {
        self = JPEGInfo(try! PictureMaker.jpeg(TestPhoto.image(PixelSize(64, 64)), quality: 0.8))!
        self.size = size
        hasLocation = false
        rotation = 1
    }
}
