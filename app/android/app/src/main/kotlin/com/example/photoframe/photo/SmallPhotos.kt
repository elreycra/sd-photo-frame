package com.example.photoframe.photo

import android.util.LruCache
import com.example.photoframe.kit.PictureError
import com.example.photoframe.ui.SmallPhoto
import java.io.File
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.sync.Semaphore
import kotlinx.coroutines.sync.withPermit
import kotlinx.coroutines.withContext

/** Small copies for lists, kept while there is room. Two are read at a time, so memory stays low. */
class SmallPhotos {
    private val kept = object : LruCache<String, SmallPhoto>(48_000_000) {
        override fun sizeOf(key: String, value: SmallPhoto) = value.image.allocationByteCount
    }
    private val turn = Semaphore(2)

    fun ready(id: String): SmallPhoto? = kept[id]

    /** Null when the photo cannot be read. */
    suspend fun get(id: String, file: File): SmallPhoto? = kept[id] ?: turn.withPermit {
        withContext(Dispatchers.IO) {
            kept[id] ?: try {
                val source = PhotoSource.open(file)
                SmallPhoto(source.load(LONGEST), source.size).also { kept.put(id, it) }
            } catch (_: PictureError) {
                null
            }
        }
    }

    private companion object {
        const val LONGEST = 900
    }
}
