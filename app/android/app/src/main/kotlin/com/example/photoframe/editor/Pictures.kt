package com.example.photoframe.editor

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.calculateCentroid
import androidx.compose.foundation.gestures.calculatePan
import androidx.compose.foundation.gestures.calculateZoom
import androidx.compose.foundation.systemGestureExclusion
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipPath
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.input.pointer.positionChanged
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.CustomAccessibilityAction
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.customActions
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import com.example.photoframe.R
import com.example.photoframe.kit.Affine
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FrameLook
import com.example.photoframe.kit.Geometry
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Recipe
import com.example.photoframe.photo.PictureMaker
import com.example.photoframe.ui.FrameView
import com.example.photoframe.ui.drawLines
import com.example.photoframe.ui.pictureOnFrame
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.min
import kotlin.math.sin

/** The frame on the wall. Dragging moves the photo, pinching zooms. */
@Composable
fun FramePicture(state: EditorState, modifier: Modifier = Modifier) {
    val about = stringResource(R.string.seen_preview)
    val moves = listOf(
        Triple(stringResource(R.string.move_left), -0.1, 0.0), Triple(stringResource(R.string.move_right), 0.1, 0.0),
        Triple(stringResource(R.string.move_up), 0.0, -0.1), Triple(stringResource(R.string.move_down), 0.0, 0.1),
    )
    FrameView(
        state.photo, state.recipe, state.screen,
        modifier
            .testTag("preview")
            .semantics {
                contentDescription = about
                if (state.recipe.shape == CropShape.Fill) {
                    customActions = moves.map { (name, dx, dy) ->
                        CustomAccessibilityAction(name) {
                            state.change(Geometry.pan(state.photo.size, state.recipe, dx, dy))
                            true
                        }
                    }
                }
            }
            .pointerInput(state) {
                awaitEachGesture {
                    awaitFirstDown()
                    do {
                        val event = awaitPointerEvent()
                        val r = state.recipe
                        val at = pictureOnFrame(Size(size.width.toFloat(), size.height.toFloat()), state.photo.size, r, state.screen)
                        val pan = event.calculatePan()
                        val pinch = event.calculateZoom()
                        if (r.shape == CropShape.Fill && (pan != Offset.Zero || pinch != 1f)) {
                            val before = Geometry.zoom(state.photo.size, r, state.screen)
                            val zoomed = if (pinch == 1f) r else Geometry.setZoom(state.photo.size, r, before * pinch, state.screen)
                            // What is under the fingers stays there.
                            val k = (Geometry.zoom(state.photo.size, zoomed, state.screen) / before).toFloat()
                            val from = event.calculateCentroid(useCurrent = false).let { if (it == Offset.Unspecified) at.center else it } - at.center
                            val move = pan + from * (1 - k)
                            state.show(Geometry.pan(state.photo.size, zoomed, (move.x / at.width).toDouble(), (move.y / at.height).toDouble()))
                        }
                        event.changes.forEach { if (it.positionChanged()) it.consume() }
                    } while (event.changes.any { it.pressed })
                    state.keep()
                }
            },
        lines = state.straightening,
    )
}

/** Where everything lies when the person draws their own crop. The box stays level and the photo tilts under it. */
private class CropLayout(area: Size, photo: PixelSize, recipe: Recipe) {
    private val turned = Geometry.turned(photo, recipe.turns)
    private val c = abs(cos(Math.toRadians(recipe.tilt)))
    private val s = abs(sin(Math.toRadians(recipe.tilt)))

    /** Points of the drawing per pixel of the photo. */
    val scale = min(area.width / (turned.width * c + turned.height * s), area.height / (turned.width * s + turned.height * c))
    private val fromTurned = Affine.move(-turned.width / 2.0, -turned.height / 2.0)
        .then(Affine.rotate(recipe.tilt)).then(Affine.scale(scale, scale))
        .then(Affine.move(area.width / 2.0, area.height / 2.0))
    val fromPhoto = Geometry.turn(photo, recipe.turns).then(fromTurned)
    val box: Rect = Geometry.fitBox(photo, recipe).let { b ->
        val m = fromTurned.apply(b.cx, b.cy)
        val w = b.w * scale
        val h = b.h * scale
        Rect(Offset((m.x - w / 2).toFloat(), (m.y - h / 2).toFloat()), Size(w.toFloat(), h.toFloat()))
    }
}

/** The whole photo with a box and handles, and the frame with the result in the corner. */
@Composable
fun OwnCropPicture(state: EditorState, modifier: Modifier = Modifier) {
    BoxWithConstraints(modifier) {
        val shape = FrameLook.shape(state.recipe.way).toFloat()
        val smallWidth = if (shape > 1) 132.dp else 132.dp / shape * shape * 0.82f
        val smallHeight = smallWidth / shape
        val gap = 14.dp
        // The small frame goes beside or below the photo, whichever leaves the photo larger.
        fun fits(w: Float, h: Float) =
            if (w <= 0 || h <= 0) 0.0 else CropLayout(Size(w, h), state.photo.size, state.recipe.copy(tilt = 0.0)).scale
        val beside = fits((maxWidth - smallWidth - gap).value, maxHeight.value) > fits(maxWidth.value, (maxHeight - smallHeight - gap).value)
        val width = if (beside) maxWidth - smallWidth - gap else maxWidth
        val height = if (beside) maxHeight else maxHeight - smallHeight - gap
        CropBox(state, Modifier.size(width, height))
        FrameView(state.photo, state.recipe, state.screen, Modifier.align(Alignment.BottomEnd).size(smallWidth, smallHeight).testTag("small frame"))
    }
}

@Composable
private fun CropBox(state: EditorState, modifier: Modifier) {
    val about = stringResource(R.string.seen_crop)
    val edge = with(LocalDensity.current) { 14.dp.toPx() } // room for the handles
    Box(
        // Without this, pulling a handle near the edge of the phone would mean "back".
        modifier.testTag("crop box").systemGestureExclusion().semantics { contentDescription = about }.pointerInput(state, edge) {
            val reach = 32.dp.toPx()
            awaitEachGesture {
                val down = awaitFirstDown()
                val start = state.recipe
                val layout = CropLayout(Size(size.width - 2 * edge, size.height - 2 * edge), state.photo.size, start)
                val at = down.position - Offset(edge, edge)
                val grip = grip(layout.box, at, reach)
                val inside = layout.box.contains(at)
                if (grip == null && !inside) return@awaitEachGesture
                down.consume()
                do {
                    val event = awaitPointerEvent()
                    val finger = event.changes.firstOrNull { it.id == down.id } ?: break
                    val moved = finger.position - down.position
                    if (moved != Offset.Zero) {
                        state.show(
                            if (grip != null) {
                                Geometry.resize(state.photo.size, start, grip.first, grip.second, moved.x / layout.scale, moved.y / layout.scale)
                            } else { // the box moves, so the photo in it moves the other way
                                Geometry.pan(state.photo.size, start, -moved.x / layout.box.width.toDouble(), -moved.y / layout.box.height.toDouble())
                            },
                        )
                    }
                    finger.consume()
                } while (finger.pressed)
                state.keep()
            }
        },
    ) {
        Canvas(Modifier.fillMaxSize()) {
            val inner = Size(size.width - 2 * edge, size.height - 2 * edge)
            if (inner.minDimension <= 0) return@Canvas
            val layout = CropLayout(inner, state.photo.size, state.recipe)
            drawContext.transform.translate(edge, edge)
            drawIntoCanvas {
                PictureMaker.paint(it.nativeCanvas, state.photo.image, state.photo.size, layout.fromPhoto, state.recipe.light)
            }
            val outline = Path().apply {
                val (w, h) = state.photo.size.width.toDouble() to state.photo.size.height.toDouble()
                listOf(0.0 to 0.0, w to 0.0, w to h, 0.0 to h).forEachIndexed { i, (x, y) ->
                    val p = layout.fromPhoto.apply(x, y)
                    if (i == 0) moveTo(p.x.toFloat(), p.y.toFloat()) else lineTo(p.x.toFloat(), p.y.toFloat())
                }
                close()
            }
            clipPath(outline) { dimAround(layout.box) }
            drawCropBox(layout.box, lines = state.straightening)
        }
    }
}

/** Which edge or corner a finger is on: -1 for left or top, 1 for right or bottom. */
private fun grip(box: Rect, at: Offset, reach: Float): Pair<Int, Int>? {
    fun side(x: Float, low: Float, high: Float): Int {
        // A small box must still have a middle to hold it by.
        val near = min(reach, (high - low) / 3)
        return when {
            x < low - reach || x > high + reach -> 9
            x < low + near -> -1
            x > high - near -> 1
            else -> 0
        }
    }
    val sx = side(at.x, box.left, box.right)
    val sy = side(at.y, box.top, box.bottom)
    return if (sx == 9 || sy == 9 || (sx == 0 && sy == 0)) null else sx to sy
}

/** Darkens what is cut away, with four bands around the box. */
private fun DrawScope.dimAround(box: Rect) {
    val dim = Color.Black.copy(alpha = 0.58f)
    val far = size.maxDimension
    drawRect(dim, Offset(-far, -far), Size(3 * far, far + box.top))
    drawRect(dim, Offset(-far, box.bottom), Size(3 * far, far))
    drawRect(dim, Offset(-far, box.top), Size(far + box.left, box.height))
    drawRect(dim, Offset(box.right, box.top), Size(far, box.height))
}

private fun DrawScope.drawCropBox(box: Rect, lines: Boolean) {
    if (lines) drawLines(box) else drawLines(box, 3)
    drawRect(Color.White, box.topLeft, box.size, style = Stroke(2.dp.toPx()))

    val thick = 5.dp.toPx()
    val long = min(22.dp.toPx(), min(box.width, box.height) / 3)
    fun bar(a: Offset, b: Offset) {
        drawLine(Color.Black.copy(alpha = 0.35f), a, b, thick + 2.dp.toPx(), StrokeCap.Round)
        drawLine(Color.White, a, b, thick, StrokeCap.Round)
    }
    for (x in listOf(box.left, box.right)) {
        for (y in listOf(box.top, box.bottom)) {
            bar(Offset(x, y), Offset(if (x == box.left) x + long else x - long, y))
            bar(Offset(x, y), Offset(x, if (y == box.top) y + long else y - long))
        }
        bar(Offset(x, box.center.y - long / 2), Offset(x, box.center.y + long / 2))
    }
    for (y in listOf(box.top, box.bottom)) bar(Offset(box.center.x - long / 2, y), Offset(box.center.x + long / 2, y))
}
