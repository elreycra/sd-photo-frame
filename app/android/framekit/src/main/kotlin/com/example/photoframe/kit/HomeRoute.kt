package com.example.photoframe.kit

import java.io.IOException

/** The frame this phone has joined. */
class JoinedFrame(val id: String, val api: HomeApi)

/** Straight over the home network. [frame] is null when no frame has been joined. */
class HomeRoute(private val frame: () -> JoinedFrame?) : SendRoute {
    override val takesFullSize = true

    override suspend fun reach(): Reach {
        val joined = frame() ?: return Reach.JoinAgain
        return try {
            // Another frame can have the same address after the router was restarted.
            if (joined.api.status().id == joined.id) Reach.Ready else Reach.NotNow
        } catch (e: FrameRefused) {
            if (e.code == "bad_token") Reach.JoinAgain else Reach.NotNow
        } catch (_: IOException) {
            Reach.NotNow
        }
    }

    override suspend fun send(picture: OutgoingPicture, progress: (Double) -> Unit) {
        val api = frame()?.api ?: throw SendError.JoinAgain()
        try {
            api.add(picture.file, picture.takenAt, progress)
        } catch (e: FrameRefused) {
            throw when (e.code) {
                "bad_token" -> SendError.JoinAgain()
                "card_full" -> SendError.Stop(SendProblem.CardFull)
                "card_missing" -> SendError.Stop(SendProblem.CardMissing)
                "too_large" -> SendError.Stop(SendProblem.TooLarge)
                "not_showable", "bad_request" -> SendError.Stop(SendProblem.Refused)
                else -> SendError.Later()
            }
        } catch (_: IOException) {
            throw SendError.Later()
        }
    }
}
