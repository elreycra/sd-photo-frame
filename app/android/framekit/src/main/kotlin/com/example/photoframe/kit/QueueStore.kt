package com.example.photoframe.kit

import java.io.File
import java.io.IOException
import java.time.Instant
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json

@Serializable
enum class Stage {
    /** Picked, and not sent yet. The person can still edit it. */
    @SerialName("choosing") Choosing,
    @SerialName("waiting") Waiting,
    @SerialName("done") Done,
    @SerialName("failed") Failed,
}

/** A photo the person picked, with its edit. */
@Serializable
data class QueuedPhoto(
    val id: String,
    val size: PixelSize,
    private val takenAtSeconds: Long? = null,
    /** What the app suggested, for "start again". */
    val suggested: Recipe,
    val recipe: Recipe = suggested,
    val fullSize: Boolean = false,
    val stage: Stage = Stage.Choosing,
    /** Why it stopped, when [stage] is Failed. */
    val problem: SendProblem? = null,
    /** It went to the mailbox. The app cannot know when the frame has collected it. */
    val onItsWay: Boolean = false,
    /** "Keep full size" was asked for, but the phone's memory did not allow it. */
    val reduced: Boolean = false,
    /**
     * How often the finished picture was started and never came out, for example because the
     * app ran out of memory and was closed.
     */
    internal val tries: Int = 0,
) {
    val edited: Boolean get() = recipe != suggested
    val takenAt: Instant? get() = takenAtSeconds?.let(Instant::ofEpochSecond)
}

/**
 * The waiting list on disk: one folder with a list, a copy of each photo, and the finished
 * picture until the frame has confirmed it.
 */
class QueueStore(private val folder: File) {
    private val list = File(folder, "list.json")
    private val json = Json { ignoreUnknownKeys = true }

    init {
        folder.mkdirs()
    }

    fun photo(id: String) = File(folder, "$id.photo")
    fun finished(id: String) = File(folder, "$id.jpg")
    internal fun unfinished(id: String) = File(folder, "$id.part")

    internal fun save(photos: List<QueuedPhoto>) {
        val new = File(folder, "list.new")
        new.outputStream().use {
            it.write(json.encodeToString(photos).toByteArray())
            it.fd.sync() // so a phone that switches off now keeps the old list or the new one, never half of one
        }
        if (!new.renameTo(list)) throw IOException("The waiting list could not be saved")
    }

    /** Reads the list and clears away files that belong to nothing on it. */
    internal fun load(): List<QueuedPhoto> {
        val saved = try {
            json.decodeFromString<List<QueuedPhoto>>(list.readText())
        } catch (_: IOException) {
            emptyList()
        } catch (_: SerializationException) {
            emptyList()
        }
        val photos = saved.filter { it.stage != Stage.Done && photo(it.id).isFile }
        val keep = photos.flatMap { listOf(photo(it.id), finished(it.id)) } + list
        folder.listFiles().orEmpty().filter { it !in keep }.forEach { it.delete() }
        return photos
    }

    internal fun forget(id: String) {
        photo(id).delete()
        finished(id).delete()
        unfinished(id).delete()
    }
}
