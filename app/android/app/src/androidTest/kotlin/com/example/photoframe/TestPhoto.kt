package com.example.photoframe

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Rect
import android.media.ExifInterface
import androidx.test.platform.app.InstrumentationRegistry
import com.example.photoframe.kit.Geometry
import com.example.photoframe.kit.PixelRect
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Point
import java.io.File
import kotlin.math.abs
import kotlin.random.Random

val phone get() = InstrumentationRegistry.getInstrumentation().targetContext
fun asset(name: String): ByteArray =
    InstrumentationRegistry.getInstrumentation().context.assets.open(name).use { it.readBytes() }

/** A light grey photo with strong colours that stay apart after JPEG, at known places. */
object TestPhoto {
    class Dot(val colour: List<Int>, val x: Double, val y: Double)

    val dots = listOf(
        Dot(listOf(230, 30, 30), 0.2, 0.25), Dot(listOf(30, 160, 40), 0.5, 0.3), Dot(listOf(40, 60, 230), 0.8, 0.25),
        Dot(listOf(230, 200, 20), 0.25, 0.7), Dot(listOf(200, 40, 200), 0.55, 0.6), Dot(listOf(20, 190, 200), 0.8, 0.7),
    )

    fun image(size: PixelSize): Bitmap {
        val out = Bitmap.createBitmap(size.width, size.height, Bitmap.Config.ARGB_8888)
        val c = Canvas(out)
        c.drawColor(Color.rgb(237, 237, 237))
        val r = minOf(size.width, size.height) * 0.06f
        val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        for (d in dots) {
            paint.color = Color.rgb(d.colour[0], d.colour[1], d.colour[2])
            c.drawCircle((d.x * size.width).toFloat(), (d.y * size.height).toFloat(), r, paint)
        }
        // A row of grey blocks that is never the same twice. The frame keeps the same photo only once,
        // so without it a second run on the same card would look like nothing was sent.
        val block = r / 4
        repeat(32) {
            val grey = if (Random.nextBoolean()) 150 else 215
            paint.color = Color.rgb(grey, grey, grey)
            val x = size.width / 2f + (it - 16) * block
            c.drawRect(x, size.height * 0.43f, x + block, size.height * 0.43f + block, paint)
        }
        return out
    }

    /** Writes a file like a phone does: stored sideways if asked, with a place and a date in it. */
    fun file(size: PixelSize, rotation: Int = 1, type: Bitmap.CompressFormat = Bitmap.CompressFormat.JPEG): File {
        var stored = image(size)
        if (rotation == ExifInterface.ORIENTATION_ROTATE_90) { // must be turned clockwise, so store it turned the other way
            stored = Bitmap.createBitmap(stored, 0, 0, size.width, size.height, Matrix().apply { postRotate(-90f) }, true)
        }
        val file = File.createTempFile("test", ".photo", phone.cacheDir)
        file.outputStream().use { stored.compress(type, 95, it) }
        stored.recycle()
        ExifInterface(file.path).apply {
            setAttribute(ExifInterface.TAG_ORIENTATION, "$rotation")
            setAttribute(ExifInterface.TAG_DATETIME_ORIGINAL, "2026:07:04 18:05:09")
            setAttribute(ExifInterface.TAG_GPS_LATITUDE, "10/1,30/1,0/1")
            setAttribute(ExifInterface.TAG_GPS_LATITUDE_REF, "N")
            setAttribute(ExifInterface.TAG_GPS_LONGITUDE, "60/1,6/1,0/1")
            setAttribute(ExifInterface.TAG_GPS_LONGITUDE_REF, "W")
            saveAttributes()
        }
        return file
    }

    fun fromAsset(name: String): File =
        File.createTempFile("test", name.substringAfterLast('.'), phone.cacheDir).apply { writeBytes(asset(name)) }
}

/** Plain pixels, so two pictures can be compared. */
class Pixels(image: Bitmap) {
    val width = image.width
    val height = image.height
    val data = IntArray(width * height).also { image.getPixels(it, 0, width, 0, 0, width, height) }

    /** The middle of every dot that can be seen, found by its colour. */
    fun dots(colours: List<List<Int>>): Map<Int, Point> {
        val x = DoubleArray(colours.size)
        val y = DoubleArray(colours.size)
        val n = IntArray(colours.size)
        val want = colours.map { it.toIntArray() }.toTypedArray()
        for (i in data.indices) {
            val p = data[i]
            for (k in want.indices) {
                val c = want[k]
                if (abs(Color.red(p) - c[0]) + abs(Color.green(p) - c[1]) + abs(Color.blue(p) - c[2]) < 60) {
                    x[k] += i % width + 0.5
                    y[k] += i / width + 0.5
                    n[k]++
                }
            }
        }
        return colours.indices.filter { n[it] > 200 }.associateWith { Point(x[it] / n[it], y[it] / n[it]) }
    }

    /** The smallest rectangle that holds everything that is not black. */
    fun content(): PixelRect {
        var left = width
        var top = height
        var right = -1
        var bottom = -1
        for (i in data.indices) {
            val p = data[i]
            if (Color.red(p) + Color.green(p) + Color.blue(p) > 150) {
                left = minOf(left, i % width)
                right = maxOf(right, i % width)
                top = minOf(top, i / width)
                bottom = maxOf(bottom, i / width)
            }
        }
        return PixelRect(left, top, right - left + 1, bottom - top + 1)
    }

    /** The average difference of one colour of one pixel, out of 255. */
    fun difference(o: Pixels): Double {
        var sum = 0L
        for (i in data.indices) {
            val p = data[i]
            val q = o.data[i]
            sum += abs(Color.red(p) - Color.red(q)) + abs(Color.green(p) - Color.green(q)) + abs(Color.blue(p) - Color.blue(q))
        }
        return sum.toDouble() / (data.size * 3L)
    }
}

/** What the frame does with a picture: the placing rule, on a black screen. */
fun showOnFrame(image: Bitmap, screen: PixelSize): Pixels {
    val out = Bitmap.createBitmap(screen.width, screen.height, Bitmap.Config.ARGB_8888)
    val c = Canvas(out)
    c.drawColor(Color.BLACK)
    val r = Geometry.place(PixelSize(image.width, image.height), screen)
    c.drawBitmap(image, null, Rect(r.left, r.top, r.left + r.width, r.top + r.height), Paint(Paint.FILTER_BITMAP_FLAG))
    return Pixels(out)
}

/** Reads a file without using any rotation tag, as the frame does. */
fun decode(file: File): Bitmap = BitmapFactory.decodeFile(file.path)
