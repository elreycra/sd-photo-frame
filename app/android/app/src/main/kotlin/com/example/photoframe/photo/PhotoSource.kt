package com.example.photoframe.photo

import android.graphics.Bitmap
import android.graphics.ColorSpace
import android.graphics.ImageDecoder
import android.media.ExifInterface
import com.example.photoframe.kit.PixelSize
import java.io.File
import java.io.IOException
import java.time.Instant
import java.time.LocalDateTime
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import kotlin.math.ceil

sealed class PictureError(message: String) : Exception(message) {
    class NotAPhoto : PictureError("This file cannot be read as a photo")
    class OutOfMemory : PictureError("Not enough memory for this photo")
    class TooLarge : PictureError("The picture is too large for the frame")
}

/** A photo file on the phone. It is only ever read. */
class PhotoSource private constructor(
    val file: File,
    /** Size once it is the right way up. */
    val size: PixelSize,
    val takenAt: Instant?,
) {
    /**
     * Reads the photo the right way up, no larger than asked. The shrinking happens while
     * reading, so a 48 megapixel photo never has to fit in memory for a normal picture.
     */
    fun load(longest: Int): Bitmap = readPhoto {
        ImageDecoder.decodeBitmap(ImageDecoder.createSource(file)) { decoder, _, _ ->
            val k = minOf(1.0, longest.toDouble() / size.longest)
            if (k < 1) {
                // Both sides are rounded up, so the photo is never smaller than asked.
                decoder.setTargetSize(ceil(size.width * k).toInt(), ceil(size.height * k).toInt())
            }
            decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE // the finished picture is drawn by the processor
            decoder.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB))
        }
    }

    companion object {
        fun open(file: File): PhotoSource = PhotoSource(file, readSize(file), readDate(file))

        /** Stops the decoder once the size is known, before any pixel is read. */
        private class SizeKnown(val size: PixelSize) : RuntimeException(null, null, false, false)

        private fun readSize(file: File): PixelSize = readPhoto {
            try {
                ImageDecoder.decodeBitmap(ImageDecoder.createSource(file)) { _, info, _ ->
                    throw SizeKnown(PixelSize(info.size.width, info.size.height)) // already the right way up
                }
                throw PictureError.NotAPhoto()
            } catch (found: SizeKnown) {
                found.size
            }
        }

        private inline fun <T> readPhoto(read: () -> T): T = try {
            read()
        } catch (_: IOException) {
            throw PictureError.NotAPhoto()
        } catch (_: OutOfMemoryError) {
            throw PictureError.OutOfMemory()
        }

        /** Camera dates have no time zone, so the phone's own is used. */
        private fun readDate(file: File): Instant? = runCatching {
            val text = ExifInterface(file.path).getAttribute(ExifInterface.TAG_DATETIME_ORIGINAL) ?: return null
            LocalDateTime.parse(text, DateTimeFormatter.ofPattern("yyyy:MM:dd HH:mm:ss")).atZone(ZoneId.systemDefault()).toInstant()
        }.getOrNull()
    }
}
