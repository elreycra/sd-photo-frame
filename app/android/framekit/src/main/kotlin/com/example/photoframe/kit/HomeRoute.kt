package com.example.photoframe.kit

import java.io.IOException

/** The frame this phone has joined. */
class JoinedFrame(val id: String, val api: HomeApi)

/**
 * Straight over the home network. [frame] is null when no frame has been joined, and [near] is
 * false when the phone is on no Wi-Fi.
 *
 * "Not at home" counts for a minute when the photos have [another] way. Otherwise every one of
 * them would wait for an answer that does not come. A photo that breaks off counts as "not at
 * home" too, because weak Wi-Fi can answer and still never get a photo through. [lookAgain]
 * ends that minute.
 */
class HomeRoute(
    private val frame: () -> JoinedFrame?, private val near: () -> Boolean = { true },
    private val another: () -> Boolean = { false }, private val clock: () -> Long = { System.nanoTime() / 1_000_000 },
) : SendRoute {
    override val takesFullSize = true
    override val endsOnFrame = true
    @Volatile private var awaySince: Long? = null

    fun lookAgain() {
        awaySince = null
    }

    override suspend fun reach(): Reach {
        val joined = frame() ?: return Reach.None
        if (!near()) return Reach.NotNow
        val away = awaySince
        if (away != null && another() && clock() - away < 60_000) return Reach.NotNow
        val answer = try {
            // Another frame can have the same address after the router was restarted.
            if (joined.api.status(seconds = 5).id == joined.id) Reach.Ready else Reach.NotNow
        } catch (e: FrameRefused) {
            if (e.code == "bad_token") Reach.JoinAgain else Reach.NotNow
        } catch (_: IOException) {
            Reach.NotNow
        }
        awaySince = if (answer == Reach.NotNow) clock() else null
        return answer
    }

    override suspend fun send(picture: OutgoingPicture, progress: (Double) -> Unit) {
        val api = frame()?.api ?: throw SendError.Later()
        try {
            api.add(picture.file, picture.takenAt, progress)
        } catch (e: FrameRefused) {
            throw when (e.code) {
                "bad_token" -> SendError.Closed(Reach.JoinAgain)
                "card_full" -> SendError.Stop(SendProblem.CardFull)
                "card_missing" -> SendError.Stop(SendProblem.CardMissing)
                "too_large" -> SendError.Stop(SendProblem.TooLarge)
                "not_showable", "bad_request" -> SendError.Stop(SendProblem.Refused)
                else -> SendError.Later()
            }
        } catch (_: IOException) {
            awaySince = clock()
            throw SendError.Later()
        }
    }
}
