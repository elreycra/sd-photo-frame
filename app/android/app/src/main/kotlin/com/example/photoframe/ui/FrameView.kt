package com.example.photoframe.ui

import android.graphics.Bitmap
import android.graphics.Paint
import androidx.compose.foundation.Canvas
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Immutable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipRect
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.drawscope.translate
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.graphics.toArgb
import com.example.photoframe.kit.FrameLook
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.Geometry
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Screen
import com.example.photoframe.photo.PictureMaker
import kotlin.math.abs

/** A small copy of a photo for drawing previews, with the size of the real one. */
@Immutable
class SmallPhoto(val image: Bitmap, val size: PixelSize)

/** Where the picture lies on a drawn frame, in pixels of the drawing. */
fun pictureOnFrame(area: Size, photo: PixelSize, recipe: Recipe, screen: Screen): Rect {
    val look = FrameLook.layout(area.width.toDouble(), area.height.toDouble(), recipe.way)
    val on = screen.size(recipe.way)
    val place = Geometry.place(Geometry.pictureSize(photo, recipe, screen, Geometry.LONGEST_SIDE), on)
    val kx = look.picture.width / on.width
    val ky = look.picture.height / on.height
    return Rect(
        Offset((look.picture.left + place.left * kx).toFloat(), (look.picture.top + place.top * ky).toFloat()),
        Size((place.width * kx).toFloat(), (place.height * ky).toFloat()),
    )
}

/**
 * The frame with its mat, and the photo in it exactly as the frame will show it. The photo is
 * painted by the same code that makes the finished picture.
 */
@Composable
fun FrameView(photo: SmallPhoto?, recipe: Recipe, screen: Screen, modifier: Modifier = Modifier, lines: Boolean = false) {
    val colours = LocalFrameColours.current
    Canvas(modifier) {
        drawFrame(recipe.way, colours) {
            if (photo == null) return@drawFrame
            val at = pictureOnFrame(size, photo.size, recipe, screen)
            clipRect(at.left, at.top, at.right, at.bottom) {
                translate(at.left, at.top) {
                    drawIntoCanvas {
                        PictureMaker.paint(it.nativeCanvas, photo.image, photo.size, recipe, at.width.toDouble(), at.height.toDouble())
                    }
                }
                if (lines) drawLines(at)
            }
        }
    }
}

private fun FrameLook.Part.rect() =
    Rect(Offset(left.toFloat(), top.toFloat()), Size(width.toFloat(), height.toFloat()))

/** Draws the frame around [content], which is cut off by the window in the mat. */
private fun DrawScope.drawFrame(way: FrameWay, colours: FrameColours, content: DrawScope.() -> Unit) {
    val look = FrameLook.layout(size.width.toDouble(), size.height.toDouble(), way)
    val mm = look.scale.toFloat()
    val outside = look.outside.rect()
    val mat = look.mat.rect()
    val window = look.window.rect()

    drawIntoCanvas { // the shadow on the wall
        val p = Paint(Paint.ANTI_ALIAS_FLAG)
        p.color = colours.moulding.toArgb()
        p.setShadowLayer(7 * mm, 0f, 4 * mm, Color.Black.copy(alpha = 0.38f).toArgb())
        it.nativeCanvas.drawRect(outside.left, outside.top, outside.right, outside.bottom, p)
    }
    // Four sides, lit from above, so the corners look mitred.
    bevel(outside, mat, colours.moulding, top = 0.10f, side = 0.04f, bottom = -0.12f)
    val edge = (0.8f * mm).coerceAtLeast(1f)
    val line = outside.deflate(edge / 2)
    drawRect(colours.mouldingEdge, line.topLeft, line.size, style = Stroke(edge))

    drawRect(colours.mat, mat.topLeft, mat.size)
    // The moulding throws a soft shadow on the mat.
    val soft = 5 * mm
    val shade = Color.Black
    drawRect(
        Brush.verticalGradient(listOf(shade.copy(alpha = 0.22f), shade.copy(alpha = 0f)), mat.top, mat.top + soft),
        mat.topLeft, Size(mat.width, soft),
    )
    drawRect(
        Brush.horizontalGradient(listOf(shade.copy(alpha = 0.10f), shade.copy(alpha = 0f)), mat.left, mat.left + soft),
        mat.topLeft, Size(soft, mat.height),
    )
    // The slanted cut around the window.
    bevel(window.inflate(1.5f * mm), window, colours.mat, top = -0.16f, side = -0.07f, bottom = 0.6f)

    clipRect(window.left, window.top, window.right, window.bottom) {
        drawRect(Color.Black, window.topLeft, window.size)
        content()
    }
}

private fun Color.shade(by: Float) = lerp(this, if (by < 0) Color.Black else Color.White, abs(by))

private fun DrawScope.bevel(outer: Rect, inner: Rect, colour: Color, top: Float, side: Float, bottom: Float) {
    fun part(shade: Float, a: Offset, b: Offset, c: Offset, d: Offset) {
        val path = Path().apply {
            moveTo(a.x, a.y)
            lineTo(b.x, b.y)
            lineTo(c.x, c.y)
            lineTo(d.x, d.y)
            close()
        }
        drawPath(path, colour.shade(shade))
    }
    part(side, outer.topLeft, inner.topLeft, inner.bottomLeft, outer.bottomLeft)
    part(side, outer.topRight, inner.topRight, inner.bottomRight, outer.bottomRight)
    part(top, outer.topLeft, outer.topRight, inner.topRight, inner.topLeft)
    part(bottom, outer.bottomLeft, outer.bottomRight, inner.bottomRight, inner.bottomLeft)
}

/** Level lines, to straighten against. */
fun DrawScope.drawLines(r: Rect, count: Int = 6) {
    for (i in 1 until count) {
        val x = r.left + r.width * i / count
        val y = r.top + r.height * i / count
        for ((colour, width) in listOf(Color.Black.copy(alpha = 0.25f) to 3f, Color.White.copy(alpha = 0.75f) to 1.5f)) {
            drawLine(colour, Offset(x, r.top), Offset(x, r.bottom), width)
            drawLine(colour, Offset(r.left, y), Offset(r.right, y), width)
        }
    }
}
