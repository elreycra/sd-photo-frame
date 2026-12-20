package com.example.photoframe.kit

import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.floor
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin

/**
 * The maths of app/shared/editor-rules.md. The preview and the finished picture both come
 * from here, which is why they agree.
 */
object Geometry {
    const val LONGEST_SIDE = 2560

    /** The smallest side of a crop box, as a part of the photo's shortest side. */
    const val SMALLEST_BOX = 0.08

    internal fun round(x: Double): Int = floor(x + 0.5).toInt()

    private fun gcd(a: Int, b: Int): Int = if (b == 0) a else gcd(b, a % b)

    /** The photo's size after its quarter turns. */
    fun turned(photo: PixelSize, turns: Int): PixelSize =
        if (turns % 2 == 0) photo else PixelSize(photo.height, photo.width)

    // Crop boxes

    /** The largest box with the frame's shape. As a fraction of the turned photo. */
    fun fillBox(photo: PixelSize, turns: Int, way: FrameWay, screen: Screen): Box {
        val t = turned(photo, turns)
        val s = screen.size(way)
        val k = min(t.w / s.w, t.h / s.h)
        val w = s.w * k / t.w
        val h = s.h * k / t.h
        return Box(cx = 0.5, cy = h / 2 + (1 - h) / 3, w = w, h = h)
    }

    /** What the app offers before anyone touches the photo. */
    fun suggest(photo: PixelSize, way: FrameWay, screen: Screen): Recipe {
        val box = fillBox(photo, 0, way, screen)
        return if (box.w * box.h >= 0.7) Recipe(shape = CropShape.Fill, way = way, box = box)
        else Recipe(shape = CropShape.Whole, way = way, box = Box.whole)
    }

    /** The box that is really used: kept inside the photo, in pixels of the turned photo. */
    fun fitBox(photo: PixelSize, r: Recipe): Box {
        val t = turned(photo, r.turns)
        val w = r.box.w * t.w
        val h = r.box.h * t.h
        val (ex, ey) = reach(w, h, r.tilt)
        val f = min(1.0, min(t.w / (2 * ex), t.h / (2 * ey)))
        return Box(
            cx = between(r.box.cx * t.w, ex * f, t.w - ex * f),
            cy = between(r.box.cy * t.h, ey * f, t.h - ey * f),
            w = w * f, h = h * f,
        )
    }

    /** How far a tilted box reaches from its centre, to the side and up. */
    private fun reach(w: Double, h: Double, tilt: Double): Pair<Double, Double> {
        val c = abs(cos(Math.toRadians(tilt)))
        val s = abs(sin(Math.toRadians(tilt)))
        return (w * c + h * s) / 2 to (w * s + h * c) / 2
    }

    /** Like coerceIn, but a hair of rounding error between the limits is fine. */
    private fun between(x: Double, low: Double, high: Double) = min(max(x, low), high)

    /** Pixels of the turned photo back to fractions. */
    private fun fraction(b: Box, t: PixelSize) = Box(b.cx / t.w, b.cy / t.h, b.w / t.w, b.h / t.h)

    private fun shown(photo: PixelSize, r: Recipe) = fraction(fitBox(photo, r), turned(photo, r.turns))

    // Changes made in the editor

    /** The same zoom and middle, in the shape of a frame that may hang another way. */
    private fun refill(photo: PixelSize, r: Recipe, zoom: Double, way: FrameWay, screen: Screen): Recipe {
        val full = fillBox(photo, r.turns, way, screen)
        val box = if (zoom <= 1.0001) full else Box(r.box.cx, r.box.cy, full.w / zoom, full.h / zoom)
        return r.copy(shape = CropShape.Fill, way = way, box = box)
    }

    /** 1 when the box is as large as it can be. */
    fun zoom(photo: PixelSize, r: Recipe, screen: Screen): Double = when (r.shape) {
        CropShape.Fill -> max(1.0, fillBox(photo, r.turns, r.way, screen).w / r.box.w)
        CropShape.Whole, CropShape.Free -> max(1.0, 1 / max(r.box.w, r.box.h))
    }

    fun maxZoom(photo: PixelSize): Double = max(1.5, min(8.0, min(photo.width, photo.height) / 200.0))

    fun setZoom(photo: PixelSize, r: Recipe, zoom: Double, screen: Screen): Recipe {
        if (r.shape != CropShape.Fill) return r
        val z = between(zoom, 1.0, maxZoom(photo))
        val full = fillBox(photo, r.turns, r.way, screen)
        val now = shown(photo, r)
        return r.copy(box = Box(now.cx, now.cy, full.w / z, full.h / z))
    }

    fun setShape(photo: PixelSize, r: Recipe, shape: CropShape, screen: Screen): Recipe = r.copy(
        shape = shape,
        box = when (shape) {
            CropShape.Fill -> fillBox(photo, r.turns, r.way, screen)
            CropShape.Whole -> Box.whole
            CropShape.Free -> shown(photo, r) // start from what is shown now
        },
    )

    fun setWay(photo: PixelSize, r: Recipe, way: FrameWay, screen: Screen): Recipe = when {
        way == r.way -> r
        r.shape == CropShape.Fill -> refill(photo, r, zoom(photo, r, screen), way, screen)
        else -> r.copy(way = way)
    }

    /** One quarter turn clockwise. */
    fun turn(photo: PixelSize, r: Recipe, screen: Screen): Recipe {
        val z = zoom(photo, r, screen)
        val out = r.copy(turns = (r.turns + 1) % 4, box = Box(1 - r.box.cy, r.box.cx, r.box.h, r.box.w))
        return if (r.shape == CropShape.Fill) refill(photo, out, z, r.way, screen) else out
    }

    /**
     * Moves the photo under the box. [dx] and [dy] are fractions of the picture, and positive
     * values push the photo to the right and down.
     */
    fun pan(photo: PixelSize, r: Recipe, dx: Double, dy: Double): Recipe {
        val t = turned(photo, r.turns)
        val b = fitBox(photo, r)
        val a = Math.toRadians(-r.tilt)
        val x = -dx * b.w
        val y = -dy * b.h
        val moved = r.copy(
            box = r.box.copy(
                cx = (b.cx + x * cos(a) - y * sin(a)) / t.w,
                cy = (b.cy + x * sin(a) + y * cos(a)) / t.h,
            ),
        )
        // Keep the middle inside, so dragging back responds at once.
        val kept = shown(photo, moved)
        return moved.copy(box = moved.box.copy(cx = kept.cx, cy = kept.cy))
    }

    /**
     * Drags an edge or corner of a free crop box. [sx] and [sy] say which one: -1 for left or
     * top, 1 for right or bottom, 0 for not at all. [dx] and [dy] are pixels of the turned
     * photo, measured along the box. The opposite side stays where it is.
     */
    fun resize(photo: PixelSize, r: Recipe, sx: Int, sy: Int, dx: Double, dy: Double): Recipe {
        val t = turned(photo, r.turns)
        val start = fitBox(photo, r)
        val a = Math.toRadians(-r.tilt)
        val least = SMALLEST_BOX * min(t.w, t.h)
        val wantW = max(least, start.w + sx * dx) - start.w
        val wantH = max(least, start.h + sy * dy) - start.h

        fun box(k: Double, l: Double): Box {
            val mx = sx * wantW * k / 2
            val my = sy * wantH * l / 2
            return Box(
                cx = start.cx + mx * cos(a) - my * sin(a), cy = start.cy + mx * sin(a) + my * cos(a),
                w = start.w + wantW * k, h = start.h + wantH * l,
            )
        }

        fun inside(b: Box): Boolean {
            val slack = 1e-6
            val (ex, ey) = reach(b.w, b.h, r.tilt)
            return b.cx - ex >= -slack && b.cy - ey >= -slack && b.cx + ex <= t.w + slack && b.cy + ey <= t.h + slack
        }

        /** The furthest an edge can go before a corner leaves the photo. */
        fun furthest(make: (Double) -> Box): Double {
            if (inside(make(1.0))) return 1.0
            var lo = 0.0
            var hi = 1.0
            repeat(30) {
                val mid = (lo + hi) / 2
                if (inside(make(mid))) lo = mid else hi = mid
            }
            return lo
        }
        // One direction after the other, so a corner slides along the edge of the photo.
        val k = furthest { box(it, 0.0) }
        val l = furthest { box(k, it) }
        return r.copy(shape = CropShape.Free, box = fraction(box(k, l), t))
    }

    // Pixels

    /** From pixels of the upright photo to pixels of a picture of the given size. */
    fun transform(photo: PixelSize, r: Recipe, width: Double, height: Double): Affine {
        val b = fitBox(photo, r)
        return turn(photo, r.turns)
            .then(Affine.move(-b.cx, -b.cy))
            .then(Affine.rotate(r.tilt))
            .then(Affine.scale(width / b.w, height / b.h))
            .then(Affine.move(width / 2, height / 2))
    }

    /** From the upright photo to the turned photo. */
    fun turn(photo: PixelSize, turns: Int): Affine = when (turns) {
        1 -> Affine(0.0, 1.0, -1.0, 0.0, photo.h, 0.0)
        2 -> Affine(-1.0, 0.0, 0.0, -1.0, photo.w, photo.h)
        3 -> Affine(0.0, -1.0, 1.0, 0.0, 0.0, photo.w)
        else -> Affine.identity
    }

    /** The size of the finished picture. No limit means "keep full size". */
    fun pictureSize(photo: PixelSize, r: Recipe, screen: Screen, limit: Int?): PixelSize {
        val b = fitBox(photo, r)
        if (r.shape == CropShape.Fill) {
            val s = screen.size(r.way)
            val g = gcd(s.width, s.height)
            val a = s.width / g
            val c = s.height / g
            var k = floor(min(b.w / a, b.h / c) + 1e-6).toInt()
            if (limit != null) k = min(k, limit / max(a, c))
            k = max(2, k - k % 2)
            return PixelSize(a * k, c * k)
        }
        val s = if (limit == null) 1.0 else min(1.0, limit / max(b.w, b.h))
        return PixelSize(max(1, round(b.w * s)), max(1, round(b.h * s)))
    }

    /** Where the frame puts a picture on its screen. Section 3 of the interfaces. */
    fun place(picture: PixelSize, screen: PixelSize): PixelRect {
        if (picture.width.toLong() * screen.height == picture.height.toLong() * screen.width) {
            return PixelRect(0, 0, screen.width, screen.height)
        }
        val s = min(screen.w / picture.w, screen.h / picture.h)
        val w = round(picture.w * s)
        val h = round(picture.h * s)
        return PixelRect((screen.width - w) / 2, (screen.height - h) / 2, w, h)
    }
}
