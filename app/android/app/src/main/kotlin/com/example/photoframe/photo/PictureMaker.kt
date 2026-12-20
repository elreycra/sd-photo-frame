package com.example.photoframe.photo

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.ColorMatrix
import android.graphics.ColorMatrixColorFilter
import android.graphics.Matrix
import android.graphics.Paint
import com.example.photoframe.kit.Affine
import com.example.photoframe.kit.ColourMatrix
import com.example.photoframe.kit.Geometry
import com.example.photoframe.kit.Light
import com.example.photoframe.kit.PictureError
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Screen
import java.io.File
import java.io.IOException
import kotlin.math.ceil
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sqrt

fun Affine.toMatrix() = Matrix().apply {
    setValues(floatArrayOf(a.toFloat(), c.toFloat(), tx.toFloat(), b.toFloat(), d.toFloat(), ty.toFloat(), 0f, 0f, 1f))
}

/**
 * Turns a photo and a recipe into pixels. The preview calls [paint] with a small copy of the
 * photo and the finished picture calls it with a large one. Nothing else differs.
 */
object PictureMaker {
    /**
     * Paints the picture from (0, 0) to ([width], [height]). The crop never reaches outside
     * the photo, so every pixel in there is painted. The caller cuts off what falls outside.
     *
     * @param image the upright photo at any size
     * @param photo the real size of the photo, which the maths is based on
     */
    fun paint(canvas: Canvas, image: Bitmap, photo: PixelSize, recipe: Recipe, width: Double, height: Double) =
        paint(canvas, image, photo, Geometry.transform(photo, recipe, width, height), recipe.light)

    /** The same, for any place on the canvas. The editor needs it to show the photo around the crop box. */
    fun paint(canvas: Canvas, image: Bitmap, photo: PixelSize, transform: Affine, light: Light) {
        val grow = Affine.scale(photo.width.toDouble() / image.width, photo.height.toDouble() / image.height)
        val paint = Paint(Paint.FILTER_BITMAP_FLAG)
        if (!light.isNeutral) paint.colorFilter = ColorMatrixColorFilter(ColorMatrix(ColourMatrix(light).android()))
        canvas.drawBitmap(image, grow.then(transform).toMatrix(), paint)
    }

    fun draw(image: Bitmap, photo: PixelSize, recipe: Recipe, size: PixelSize): Bitmap {
        val out = try {
            Bitmap.createBitmap(size.width, size.height, Bitmap.Config.ARGB_8888, false)
        } catch (_: OutOfMemoryError) {
            throw PictureError.OutOfMemory()
        }
        paint(Canvas(out), image, photo, recipe, size.width.toDouble(), size.height.toDouble())
        return out
    }

    // The finished picture

    /** [reduced] is true when "keep full size" was asked for but the phone's memory did not allow it. */
    data class Finished(val size: PixelSize, val reduced: Boolean)

    /** Limits from section 2 of the interfaces. */
    const val NORMAL_BYTES = 4_000_000L
    const val FULL_BYTES = 30_000_000L

    /**
     * Writes the JPEG that goes to the frame to [to]. Where, when and with what it was taken
     * is left out, because the picture is drawn fresh.
     *
     * @param memory bytes this phone has free
     */
    fun finish(source: PhotoSource, recipe: Recipe, screen: Screen, fullSize: Boolean, memory: Long, to: File): Finished {
        var size = Geometry.pictureSize(source.size, recipe, screen, if (fullSize) null else Geometry.LONGEST_SIDE)
        var reduced = false
        if (fullSize) {
            // The photo and the picture are in memory together, at 4 bytes per pixel.
            val budget = max(memory / 2, 64_000_000)
            val need = 4 * (source.size.pixels + size.pixels)
            if (need > budget) {
                val k = sqrt(budget.toDouble() / need)
                size = Geometry.pictureSize(source.size, recipe, screen, max(Geometry.LONGEST_SIDE, (size.longest * k).toInt()))
                reduced = true
            }
        }
        // Read it half as large again as needed, which keeps it sharp after straightening.
        val box = Geometry.fitBox(source.size, recipe)
        val scale = min(1.0, 1.5 * max(size.width / box.w, size.height / box.h))
        val longest = if (fullSize && !reduced) source.size.longest else ceil(source.size.longest * scale).toInt()
        val photo = source.load(longest)
        val picture = draw(photo, source.size, recipe, size)
        photo.recycle()
        try {
            val most = if (fullSize) FULL_BYTES else NORMAL_BYTES
            for (quality in if (fullSize) listOf(92, 85, 75, 60) else listOf(88, 80, 70, 55)) {
                val written = to.outputStream().buffered().use { picture.compress(Bitmap.CompressFormat.JPEG, quality, it) }
                if (!written) throw IOException("The picture could not be written")
                if (to.length() <= most) return Finished(size, reduced)
            }
            throw PictureError.TooLarge()
        } finally {
            picture.recycle()
        }
    }
}
