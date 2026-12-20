package com.example.photoframe.kit

import kotlin.math.min

/** The sizes of the drawn frame in millimetres, landscape. Sources in editor-rules.md. */
object FrameLook {
    data class Millimetres(val width: Double, val height: Double)

    val outside = Millimetres(284.0, 233.0)
    val mat = Millimetres(241.3, 190.3)
    val window = Millimetres(214.58, 133.36)
    val picture = Millimetres(216.58, 135.36)

    data class Part(val left: Double, val top: Double, val width: Double, val height: Double)

    /** [scale] is points per millimetre. */
    data class Layout(val outside: Part, val mat: Part, val window: Part, val picture: Part, val scale: Double)

    /** Draws the frame as large as it fits, in the middle of an area. */
    fun layout(width: Double, height: Double, way: FrameWay): Layout {
        fun hang(m: Millimetres) = if (way == FrameWay.Landscape) m else Millimetres(m.height, m.width)
        val o = hang(outside)
        val k = min(width / o.width, height / o.height)
        fun centred(m: Millimetres): Part {
            val h = hang(m)
            return Part((width - h.width * k) / 2, (height - h.height * k) / 2, h.width * k, h.height * k)
        }
        return Layout(centred(outside), centred(mat), centred(window), centred(picture), k)
    }

    /** Width divided by height of the whole frame. */
    fun shape(way: FrameWay): Double =
        if (way == FrameWay.Landscape) outside.width / outside.height else outside.height / outside.width
}
