package com.example.photoframe.kit

import java.io.File
import java.io.IOException
import java.util.UUID
import kotlin.time.Duration.Companion.seconds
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
    /** The frame does not know this phone any more. Photos may still go through the mailbox. */
    val needsJoin: Boolean = false,
    /** The last try found no way to the frame. */
    val outOfReach: Boolean = false,
    /** The mailbox is full until the frame collects. */
    val boxFull: Boolean = false,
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

    /** Gives up "keep full size" for a photo that waits for home, so that it can go now. */
    fun sendSmaller(id: String) {
        scope.launch(io) {
            store.finished(id).delete() // it may have been drawn large already
            change { if (it.id == id && it.stage == Stage.Waiting) it.copy(fullSize = false) else it }
            wake()
        }
    }

    /** Photos that were meant for this frame and are not there yet. They must never go to another one. */
    val unsent: Int get() = all.value.count { it.stage == Stage.Waiting || it.stage == Stage.Failed }

    /** Call it when the network comes back, when the app is opened and after joining. */
    fun wake() {
        wakes.trySend(Unit)
    }

    /** Sends whatever waits, for as long as the job runs. */
    fun start(): Job = scope.launch {
        var failures = 0
        while (true) {
            val waiting = all.value.filter { it.stage == Stage.Waiting }
            if (waiting.isEmpty()) {
                now.update { Sending(needsJoin = it.needsJoin) }
                wakes.receive()
                failures = 0
                continue
            }
            val outcome = round(waiting)
            now.value = outcome.state
            when {
                outcome.next -> failures = 0
                outcome.retry -> {
                    val wait = delays[minOf(failures, delays.lastIndex)]
                    failures++
                    if (withTimeoutOrNull(wait.seconds) { wakes.receive() } != null) failures = 0
                }
                else -> {
                    wakes.receive()
                    failures = 0
                }
            }
        }
    }

    /** [next] goes on at once, [retry] after a while, and otherwise only a person can help. */
    private class Outcome(val state: Sending, val next: Boolean = false, val retry: Boolean = false)

    private fun stillWaits(id: String) = this[id]?.stage == Stage.Waiting

    /** Sends the first photo that has a way to the frame now. One that waits for home does not hold up the others. */
    private suspend fun round(waiting: List<QueuedPhoto>): Outcome {
        val found = LinkedHashMap<SendRoute, Reach>()
        for (photo in waiting) for (route in routes) {
            if (photo.fullSize && !route.takesFullSize) continue
            if (found.getOrPut(route) { route.reach() } == Reach.Ready) return attempt(photo, route, needsJoin = Reach.JoinAgain in found.values)
        }
        val all = found.values
        val soon = Reach.NotNow in all || Reach.BoxFull in all
        return Outcome(Sending(needsJoin = Reach.JoinAgain in all, outOfReach = Reach.NotNow in all, boxFull = Reach.BoxFull in all), retry = soon)
    }

    private suspend fun attempt(photo: QueuedPhoto, route: SendRoute, needsJoin: Boolean): Outcome {
        val onwards = Outcome(Sending(needsJoin = needsJoin), next = true)
        if (!stillWaits(photo.id)) return onwards // taken off the list in the meantime
        now.value = Sending(photo.id, needsJoin = needsJoin)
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
            change { if (it.id == photo.id) it.copy(stage = Stage.Done, onItsWay = !route.endsOnFrame) else it }
            withContext(NonCancellable + io) { store.finished(photo.id).delete() }
            return onwards
        } catch (e: Exception) {
            currentCoroutineContext().ensureActive()
            if (!stillWaits(photo.id)) return onwards
            return when (e) {
                // The next round finds out what else is possible.
                is SendError.Closed -> Outcome(
                    Sending(needsJoin = needsJoin || e.reach == Reach.JoinAgain, boxFull = e.reach == Reach.BoxFull), retry = true,
                )
                is SendError.Stop -> {
                    // Another try may be asked for a smaller one.
                    if (e.problem == SendProblem.TooLarge) withContext(io) { store.finished(photo.id).delete() }
                    change { if (it.stage == Stage.Waiting && (it.id == photo.id || e.problem.stopsEverything)) it.copy(stage = Stage.Failed, problem = e.problem) else it }
                    onwards
                }
                else -> Outcome(Sending(needsJoin = needsJoin, outOfReach = true), retry = true) // no answer, or something nobody thought of. Trying again is safe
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
