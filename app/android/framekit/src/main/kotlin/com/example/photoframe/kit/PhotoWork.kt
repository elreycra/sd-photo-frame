package com.example.photoframe.kit

import java.io.File
import java.time.Instant

sealed class PictureError(message: String) : Exception(message) {
    class NotAPhoto : PictureError("This file cannot be read as a photo")
    class OutOfMemory : PictureError("Not enough memory for this photo")
    class TooLarge : PictureError("The picture is too large for the frame")
}

class PhotoFacts(val size: PixelSize, val takenAt: Instant?)

/** Reading and drawing photos, which only the phone's own system can do. */
interface PhotoWork {
    /** Throws a [PictureError] when it is not a photo. */
    fun look(photo: File): PhotoFacts

    /**
     * Writes the finished JPEG to [to]. Answers true when "keep full size" was asked for but
     * the phone's memory did not allow it.
     */
    fun finish(photo: File, recipe: Recipe, screen: Screen, fullSize: Boolean, to: File): Boolean
}
