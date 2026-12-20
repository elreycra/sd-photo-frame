package com.example.photoframe.kit

import java.io.File
import java.io.IOException
import java.util.UUID
import kotlin.time.Duration.Companion.seconds
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineDispatcher
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.async
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeoutOrNull

/** What the waiting list is doing now. */
data class Sending(
    /** The photo that is being sent, and how far it has come, from 0 to 1. */
    val id: String? = null,
    val part: Double = 0.0,
    /** The frame does not know this phone any more. The photos wait. */
    val needsJoin: Boolean = false,
    /** The last try found no frame. */
    val outOfReach: Boolean = false,
)

/**
 * The waiting list: photos being chosen, waiting, sent or stopped. It is saved after every
 * change, so it carries on after a lost connection and after the app was closed.
 *
 * One photo at a time is read and drawn, so memory stays low.
 */
class WaitingList(
    val store: QueueStore,
    private val routes: List<SendRoute>,
    private val work: PhotoWork,
    private val scope: CoroutineScope,
    @Volatile private var screen: Screen = Screen(),
    private val io: CoroutineDispatcher = Dispatchers.IO,
) {
    private val all = MutableStateFlow(store.load())
    private val now = MutableStateFlow(Sending())
    val photos: StateFlow<List<QueuedPhoto>> = all.asStateFlow()
    val sending: StateFlow<Sending> = now.asStateFlow()

    private val wakes = Channel<Unit>(Channel.CONFLATED)
    private val saving = Mutex()
    private var onDisk: List<QueuedPhoto>? = null

    /** The photo that is on its way, so taking it off the list can stop it. */
    @Volatile private var underway: Pair<String, Job>? = null

    operator fun get(id: String): QueuedPhoto? = all.value.firstOrNull { it.id == id }

    // Choosing

    /** Takes a copy of a photo. [copy] writes it to the file it is given. The original is only read. */
    suspend fun add(way: FrameWay, copy: (File) -> Unit): String = withContext(io) {
        val id = UUID.randomUUID().toString()
        val file = store.photo(id)
        val facts = try {
            copy(file)
            work.look(file)
        } catch (e: Exception) {
            file.delete()
            throw e
        }
        val suggested = Geometry.suggest(facts.size, way, screen)
        all.update { it + QueuedPhoto(id, facts.size, facts.takenAt?.epochSecond, suggested) }
        save()
        id
    }

    fun edit(id: String, recipe: Recipe) = change { if (it.id == id && it.stage == Stage.Choosing) it.copy(recipe = recipe) else it }

    /**
     * The frame was turned, or told us for the first time how it hangs. Photos nobody has
     * edited get a new suggestion.
     */
    fun frameIs(screen: Screen, hangs: FrameWay) {
        this.screen = screen
        change {
            if (it.stage != Stage.Choosing || it.edited) return@change it
            val new = Geometry.suggest(it.size, hangs, screen)
            if (new == it.suggested) it else it.copy(suggested = new, recipe = new)
        }
    }

    /** Takes a photo off the list. The one on the phone stays. */
    fun remove(id: String) {
        all.update { list -> list.filter { it.id != id } }
        underway?.let { (its, job) -> if (its == id) job.cancel() }
        scope.launch(io) {
            store.forget(id)
            save()
        }
    }

    fun clearDone() {
        all.value.filter { it.stage == Stage.Done }.forEach { remove(it.id) }
    }

    // Sending

    /** The Send button. */
    fun sendChosen(fullSize: Boolean) {
        change { if (it.stage == Stage.Choosing) it.copy(stage = Stage.Waiting, fullSize = fullSize) else it }
        wake()
    }

    /** [smaller] gives up "keep full size" for this photo, because the person asked for it. */
    fun tryAgain(id: String, smaller: Boolean = false) {
        change {
            if (it.id != id || it.stage != Stage.Failed) return@change it
            it.copy(stage = Stage.Waiting, problem = null, tries = 0, fullSize = it.fullSize && !smaller)
        }
        wake()
    }

    /** Call it when the network comes back, when the app is opened and after joining. */
    fun wake() {
        wakes.trySend(Unit)
    }

    /** Sends whatever waits, for as long as the job runs. */
    fun start(): Job = scope.launch {
        var failures = 0
        while (true) {
            val photo = all.value.firstOrNull { it.stage == Stage.Waiting }
            if (photo == null) {
                now.update { Sending(needsJoin = it.needsJoin) }
                wakes.receive()
                failures = 0
                continue
            }
            val outcome = attempt(photo)
            now.value = Sending(needsJoin = outcome == Outcome.JoinAgain, outOfReach = outcome == Outcome.Later)
            when (outcome) {
                Outcome.Next -> failures = 0
                Outcome.Later -> {
                    val wait = delays[minOf(failures, delays.lastIndex)]
                    failures++
                    if (withTimeoutOrNull(wait.seconds) { wakes.receive() } != null) failures = 0
                }
                Outcome.JoinAgain -> {
                    wakes.receive()
                    failures = 0
                }
            }
        }
    }

    private enum class Outcome { Next, Later, JoinAgain }

    private fun stillWaits(id: String) = this[id]?.stage == Stage.Waiting

    private suspend fun attempt(photo: QueuedPhoto): Outcome {
        var open: SendRoute? = null
        for (route in routes) {
            if (photo.fullSize && !route.takesFullSize) continue
            when (route.reach()) {
                Reach.Ready -> open = route
                Reach.JoinAgain -> return Outcome.JoinAgain
                Reach.NotNow -> continue
            }
            break
        }
        val route = open ?: return Outcome.Later
        if (!stillWaits(photo.id)) return Outcome.Next // taken off the list in the meantime
        now.value = Sending(photo.id)
        try {
            finish(photo)
            val picture = OutgoingPicture(store.finished(photo.id), photo.takenAt)
            coroutineScope {
                val job = async {
                    route.send(picture) { part -> now.update { if (it.id == photo.id) it.copy(part = maxOf(it.part, part.coerceAtMost(1.0))) else it } }
                }
                underway = photo.id to job
                if (!stillWaits(photo.id)) job.cancel()
                job.await()
            }
            change { if (it.id == photo.id) it.copy(stage = Stage.Done) else it }
            withContext(NonCancellable + io) { store.finished(photo.id).delete() }
            return Outcome.Next
        } catch (e: Exception) {
            currentCoroutineContext().ensureActive()
            if (!stillWaits(photo.id)) return Outcome.Next
            return when (e) {
                is SendError.JoinAgain -> Outcome.JoinAgain
                is SendError.Stop -> {
                    // Another try may be asked for a smaller one.
                    if (e.problem == SendProblem.TooLarge) withContext(io) { store.finished(photo.id).delete() }
                    change { if (it.stage == Stage.Waiting && (it.id == photo.id || e.problem.stopsEverything)) it.copy(stage = Stage.Failed, problem = e.problem) else it }
                    Outcome.Next
                }
                is SendError.Later, is IOException, is CancellationException -> Outcome.Later
                else -> throw e
            }
        } finally {
            underway = null
        }
    }

    /** Makes the JPEG, unless it is there already from an earlier try. */
    private suspend fun finish(photo: QueuedPhoto) = withContext(io) {
        val to = store.finished(photo.id)
        if (to.isFile) return@withContext
        if (photo.tries >= MOST_TRIES) throw SendError.Stop(SendProblem.Unreadable)
        // Written down first. If drawing closes the app, the next start knows.
        all.update { list -> list.map { if (it.id == photo.id) it.copy(tries = it.tries + 1) else it } }
        save()
        var reduced = false
        try {
            val part = store.unfinished(photo.id)
            reduced = work.finish(store.photo(photo.id), photo.recipe, screen, photo.fullSize, part)
            if (!part.renameTo(to)) throw IOException("The finished picture could not be kept")
        } catch (e: PictureError) {
            throw SendError.Stop(if (e is PictureError.TooLarge) SendProblem.TooLarge else SendProblem.Unreadable)
        } catch (_: RuntimeException) { // a photo so odd that the phone's own decoder gives up
            throw SendError.Stop(SendProblem.Unreadable)
        } finally {
            // It did come back, so it did not close the app.
            change { if (it.id == photo.id) it.copy(tries = 0, reduced = reduced) else it }
        }
    }

    // Saving

    private fun change(edit: (QueuedPhoto) -> QueuedPhoto) {
        all.update { it.map(edit) }
        scope.launch(io) { save() }
    }

    /** Writes the list as it is now. Returns when it is on the disk. */
    private suspend fun save() = saving.withLock {
        val list = all.value
        if (list == onDisk) return@withLock
        try {
            store.save(list)
            onDisk = list
        } catch (_: IOException) {
            // A full phone. The list still works until the app is closed, and the next change tries again.
        }
    }

    companion object {
        /** Seconds to wait after each failed try. The last one repeats. */
        val delays = listOf(2, 5, 10, 30)

        /** After this many tries that closed the app, the photo is given up. */
        internal const val MOST_TRIES = 2
    }
}
