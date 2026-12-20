import FrameKit
import SwiftUI

/// One photo being edited. Nothing here touches the photo, only the recipe.
@Observable final class EditorModel {
    enum Tool: CaseIterable { case crop, turn, light }

    let photo: PixelSize, screen: Screen
    /// Which way the real frame is turned, or nil when no frame has told us yet. It can be
    /// turned while the editor is open.
    var hangs: FrameWay?
    /// Where "start again" goes back to.
    let start: Recipe
    let drawer: PreviewDrawer
    private(set) var history: History
    /// What is on the screen now, also halfway through a drag.
    private(set) var live: Recipe
    var tool = Tool.crop
    /// True while the straighten slider moves, to show the lines.
    var straightening = false

    init(photo: PixelSize, small: StoredImage, screen: Screen, hangs: FrameWay?, start: Recipe, current: Recipe) {
        self.photo = photo
        self.screen = screen
        self.hangs = hangs
        self.start = start
        drawer = PreviewDrawer(photo: photo, small: small, screen: screen)
        history = History(start: start, current: current)
        live = current
    }

    var showsCropBox: Bool { tool == .crop && live.shape == .free }
    var zoom: Double { Geometry.zoom(photo, live, screen: screen) }
    var maxZoom: Double { Geometry.maxZoom(photo) }
    var canUndo: Bool { history.canUndo }
    var canReset: Bool { history.canReset }

    /// What to say when the preview is turned another way than the real frame.
    var warning: String? {
        guard let hangs, hangs != live.way else { return nil }
        let black = Geometry.blackOnFrame(photo, live, hangs: hangs, screen: screen)
        let start = "Your frame is turned to \(hangs == .landscape ? "landscape" : "portrait"). This picture will "
        if black.sides { return start + "have black at the sides there." }
        if black.aboveAndBelow { return start + "have black above and below there." }
        return start + "fill the screen there."
    }

    // MARK: Changes

    /// A change that is still going on, such as a moving finger. Call `commit` at the end.
    func change(_ edit: (Recipe) -> Recipe) { live = edit(live) }

    func commit() { history.commit(live) }

    private func step(_ edit: (Recipe) -> Recipe) {
        change(edit)
        commit()
    }

    func set(_ shape: CropShape) {
        guard shape != live.shape else { return }
        step { Geometry.setShape(photo, $0, shape, screen: screen) }
    }

    func set(_ way: FrameWay) { step { Geometry.setWay(photo, $0, way, screen: screen) } }
    func turn() { step { Geometry.turn(photo, $0, screen: screen) } }
    func setZoom(_ z: Double) { change { Geometry.setZoom(photo, $0, to: z, screen: screen) } }

    func undo() {
        history.undo()
        live = history.current
    }

    func startAgain() {
        history.reset()
        live = history.current
    }
}
