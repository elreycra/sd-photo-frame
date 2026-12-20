package com.example.photoframe.kit

import kotlin.math.min

/**
 * How the frame around the picture is drawn: app/shared/frame-look.json, with the same numbers.
 * Classic, chosen by the owner: a brown wooden rail with a light inner edge. A change is put in
 * here and nowhere else. Millimetres, landscape.
 */
object FrameLook {
    /** [corner] is the radius of its corners. */
    data class Shape(val width: Double, val height: Double, val corner: Double = 0.0)

    /** Colours are like 0x2E2824. */
    data class Layer(val name: String, val shape: Shape, val light: Int, val dark: Int)

    /** Drawn from first to last, each on top of the one before. There may be any number, also none. */
    val layers = listOf(
        Layer("rail", Shape(282.58, 201.36, corner = 0.75), light = 0x7E4E30, dark = 0x7E4E30),
        Layer("inner slope", Shape(264.58, 183.36), light = 0x6B4128, dark = 0x6B4128),
        Layer("liner", Shape(242.58, 161.36), light = 0xF0EADC, dark = 0xF0EADC),
    )

    /** What can be seen of the screen. */
    val window = Shape(214.58, 133.36)

    /** The lit area of the screen. */
    val picture = Shape(216.58, 135.36)

    private val outside get() = layers.firstOrNull()?.shape ?: window

    data class Part(val left: Double, val top: Double, val width: Double, val height: Double, val corner: Double)

    /** [scale] is points per millimetre. */
    data class Layout(val layers: List<Part>, val window: Part, val picture: Part, val scale: Double)

    /** Draws the frame as large as it fits, in the middle of an area. */
    fun layout(width: Double, height: Double, way: FrameWay): Layout {
        fun hang(s: Shape) = if (way == FrameWay.Landscape) s else s.copy(width = s.height, height = s.width)
        val o = hang(outside)
        val k = min(width / o.width, height / o.height)
        fun centred(s: Shape): Part {
            val h = hang(s)
            return Part((width - h.width * k) / 2, (height - h.height * k) / 2, h.width * k, h.height * k, h.corner * k)
        }
        return Layout(layers.map { centred(it.shape) }, centred(window), centred(picture), k)
    }

    /** Width divided by height of the whole drawing. */
    fun shape(way: FrameWay): Double =
        if (way == FrameWay.Landscape) outside.width / outside.height else outside.height / outside.width
}
