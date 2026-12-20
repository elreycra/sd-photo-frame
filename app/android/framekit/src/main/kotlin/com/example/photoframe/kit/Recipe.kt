package com.example.photoframe.kit

import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/** How a frame hangs. */
@Serializable
enum class FrameWay {
    @SerialName("landscape") Landscape,
    @SerialName("portrait") Portrait,
}

/** The screen as it is built, always given in landscape. */
@Serializable
data class Screen(val width: Int = 1280, val height: Int = 800) {
    /** Width and height as it hangs. */
    fun size(way: FrameWay): PixelSize {
        val long = maxOf(width, height)
        val short = minOf(width, height)
        return if (way == FrameWay.Landscape) PixelSize(long, short) else PixelSize(short, long)
    }
}

@Serializable
data class PixelSize(val width: Int, val height: Int) {
    val longest: Int get() = maxOf(width, height)
    val pixels: Long get() = width.toLong() * height
    internal val w: Double get() = width.toDouble()
    internal val h: Double get() = height.toDouble()
}

/** A rectangle in whole pixels. */
data class PixelRect(val left: Int, val top: Int, val width: Int, val height: Int) {
    val size: PixelSize get() = PixelSize(width, height)
}

/**
 * A box given by its centre and size. In a recipe these are fractions of the turned photo,
 * elsewhere they are pixels.
 */
@Serializable
data class Box(val cx: Double, val cy: Double, val w: Double, val h: Double) {
    companion object {
        val whole = Box(0.5, 0.5, 1.0, 1.0)
    }
}

@Serializable
enum class CropShape {
    /** The frame's own shape, so the picture fills the screen. */
    @SerialName("fill") Fill,

    /** The whole photo, with black where it does not reach. */
    @SerialName("whole") Whole,

    /** Any shape the person likes. */
    @SerialName("free") Free,
}

@Serializable
data class Light(val brightness: Double = 0.0, val contrast: Double = 0.0, val colour: Double = 0.0) {
    val isNeutral: Boolean get() = brightness == 0.0 && contrast == 0.0 && colour == 0.0
}

/** Everything the editor knows about one photo. The rules are in app/shared/editor-rules.md. */
@Serializable
data class Recipe(
    val turns: Int = 0,
    val tilt: Double = 0.0,
    val shape: CropShape,
    val way: FrameWay,
    /** The box the person chose. The one that is used comes from [Geometry.fitBox]. */
    val box: Box,
    val light: Light = Light(),
) {
    companion object {
        const val MOST_TILT = 20.0
    }
}

/** Undo, and back to the start. */
@Serializable
data class History(
    private val start: Recipe,
    val current: Recipe = start,
    private val past: List<Recipe> = emptyList(),
) {
    val canUndo: Boolean get() = past.isNotEmpty()
    val canReset: Boolean get() = current != start

    /** Remembers one finished change. Dragging a slider counts as one change. */
    fun commit(recipe: Recipe): History =
        if (recipe == current) this else copy(current = recipe, past = past + current)

    fun undo(): History =
        if (past.isEmpty()) this else copy(current = past.last(), past = past.dropLast(1))

    /** Back to the start. This can be undone too, in case it was pressed by accident. */
    fun reset(): History = commit(start)
}
