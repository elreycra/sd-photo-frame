package com.example.photoframe.ui

import android.graphics.Bitmap
import android.graphics.Paint
import androidx.compose.foundation.Canvas
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Immutable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.geometry.RoundRect
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipPath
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
 * The frame, and the photo in it exactly as the frame will show it. The photo is
 * painted by the same code that makes the finished picture.
 */
@Composable
fun FrameView(photo: SmallPhoto?, recipe: Recipe, screen: Screen, modifier: Modifier = Modifier, lines: Boolean = false) {
    val dark = LocalDark.current
    Canvas(modifier) {
        drawFrame(recipe.way, dark) {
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

/** Draws the layers of [FrameLook] and then [content], which is cut off by the window. */
private fun DrawScope.drawFrame(way: FrameWay, dark: Boolean, content: DrawScope.() -> Unit) {
    val look = FrameLook.layout(size.width.toDouble(), size.height.toDouble(), way)
    val mm = look.scale.toFloat()
    val window = look.window.rect()

    look.layers.forEachIndexed { i, part ->
        val rect = part.rect()
        val round = CornerRadius(part.corner.toFloat())
        val layer = FrameLook.layers[i]
        val colour = Color(0xFF000000.toInt() or (if (dark) layer.dark else layer.light))
        if (i == 0) drawIntoCanvas { // the shadow on the wall
            val p = Paint(Paint.ANTI_ALIAS_FLAG)
            p.color = colour.toArgb()
            p.setShadowLayer(7 * mm, 0f, 4 * mm, Color.Black.copy(alpha = 0.38f).toArgb())
            it.nativeCanvas.drawRoundRect(rect.left, rect.top, rect.right, rect.bottom, round.x, round.y, p)
        }
        drawRoundRect(colour, rect.topLeft, rect.size, round)

        // A little depth, as long as the corners are square.
        val inner = look.layers.getOrNull(i + 1) ?: look.window
        if (part.corner > 0 || inner.corner > 0) return@forEachIndexed
        if (i == 0) {
            bevel(rect, inner.rect(), colour, top = 0.10f, side = 0.04f, bottom = -0.12f)
            val edge = (0.8f * mm).coerceAtLeast(1f)
            val line = rect.deflate(edge / 2)
            drawRect(colour.shade(if (dark) 0.28f else 0.11f), line.topLeft, line.size, style = Stroke(edge))
        } else {
            innerShadow(rect, 5 * mm)
            if (inner === look.window) bevel(window.inflate(1.5f * mm), window, colour, top = -0.16f, side = -0.07f, bottom = 0.6f)
        }
    }

    val opening = Path().apply { addRoundRect(RoundRect(window, CornerRadius(look.window.corner.toFloat()))) }
    clipPath(opening) {
        drawRect(Color.Black, window.topLeft, window.size)
        content()
    }
}

/** The layer above throws a soft shadow on this one. */
private fun DrawScope.innerShadow(on: Rect, soft: Float) {
    fun fade(alpha: Float) = listOf(Color.Black.copy(alpha = alpha), Color.Transparent)
    drawRect(Brush.verticalGradient(fade(0.22f), on.top, on.top + soft), on.topLeft, Size(on.width, soft))
    drawRect(Brush.horizontalGradient(fade(0.10f), on.left, on.left + soft), on.topLeft, Size(soft, on.height))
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
