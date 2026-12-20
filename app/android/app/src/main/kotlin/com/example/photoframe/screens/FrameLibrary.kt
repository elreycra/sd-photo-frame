package com.example.photoframe.screens

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.LruCache
import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.example.photoframe.kit.FramePhoto
import com.example.photoframe.kit.FrameRefused
import com.example.photoframe.kit.HomeApi
import java.io.IOException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.launch

/** The photos on the frame, loaded a hundred at a time. */
@Stable
class FrameLibrary(private val scope: CoroutineScope) {
    var photos by mutableStateOf(emptyList<FramePhoto>())
        private set
    var loaded by mutableStateOf(false)
        private set
    var busy by mutableStateOf(false)
        private set
    private var next: String? = null
    private val small = object : LruCache<String, Bitmap>(32_000_000) {
        override fun sizeOf(key: String, value: Bitmap) = value.allocationByteCount
    }

    fun reload(api: HomeApi) {
        if (busy) return
        busy = true
        scope.launch {
            try {
                val page = api.photos()
                photos = page.photos
                next = page.next
                loaded = true
            } catch (_: IOException) { // the screen already says when the frame is out of reach
            } finally {
                busy = false
            }
        }
    }

    /** Call it when the last photo comes into view. */
    fun more(api: HomeApi) {
        val from = next ?: return
        if (busy) return
        busy = true
        scope.launch {
            var gone = false
            try {
                val page = api.photos(after = from)
                val known = photos.mapTo(HashSet()) { it.id }
                photos = photos + page.photos.filter { it.id !in known }
                next = page.next
            } catch (e: FrameRefused) {
                gone = e.code == "not_found" // the photo it should go on from was deleted
            } catch (_: IOException) {
            } finally {
                busy = false
            }
            if (gone) reload(api)
        }
    }

    fun ready(id: String): Bitmap? = small[id]

    suspend fun thumb(id: String, api: HomeApi): Bitmap? = small[id] ?: try {
        api.thumb(id).let { BitmapFactory.decodeByteArray(it, 0, it.size) }?.also { small.put(id, it) }
    } catch (_: IOException) {
        null
    }

    suspend fun delete(photo: FramePhoto, api: HomeApi) {
        try {
            api.delete(photo.id)
        } catch (e: FrameRefused) {
            if (e.code != "not_found") throw e // somebody else deleted it, which is fine
        }
        photos = photos.filter { it.id != photo.id }
        // The list goes on from the last photo that is still there.
        if (next == photo.id) next = photos.lastOrNull()?.id
    }

    /** For another frame. */
    fun forget() {
        photos = emptyList()
        next = null
        loaded = false
        small.evictAll()
    }
}
