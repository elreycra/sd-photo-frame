package com.example.photoframe.kit

import java.io.IOException
import java.util.concurrent.TimeUnit
import kotlinx.serialization.Serializable
import kotlinx.serialization.SerializationException
import okhttp3.HttpUrl.Companion.toHttpUrl
import okhttp3.OkHttpClient
import okhttp3.Request

/**
 * Through the owner's mailbox, from anywhere. Section 4 of the interfaces. The picture is sealed
 * first, so the mailbox cannot look at it.
 *
 * [invite] is null when this phone has none, or none that works. [refused] is told when the
 * mailbox does not take it any more. [agent] names the app and its version, because Cloudflare
 * turns away some programs that send a usual one.
 */
class MailboxRoute(
    private val http: OkHttpClient, private val agent: String, private val invite: () -> HeldInvite?, private val online: () -> Boolean = { true },
    private val refused: (Invite) -> Unit, private val clock: () -> Long = { System.nanoTime() / 1_000_000 },
) : SendRoute {
    override val takesFullSize = false
    override val endsOnFrame = false

    /** The box that was full, and when. Another box, after a new invite, is asked at once. */
    @Volatile private var full: Pair<String, Long>? = null

    override suspend fun reach(): Reach {
        val held = invite() ?: return Reach.None
        if (held.refused) return Reach.InviteRefused
        if (full?.let { (box, since) -> box == held.invite.box && clock() - since < FULL_WAIT } == true) return Reach.BoxFull
        return if (online()) Reach.Ready else Reach.NotNow
    }

    override suspend fun send(picture: OutgoingPicture, progress: (Double) -> Unit) {
        val to = invite()?.invite ?: throw SendError.Later()
        val status = try {
            val item = Seal.item(to.key, fieldsOf(picture.takenAt), picture.file.readBytes())
            val url = to.mailbox.toHttpUrl().newBuilder().addPathSegments("v1/box/${to.box}/items").build()
            val request = Request.Builder().url(url).header("Authorization", "Bearer ${to.token}").header("User-Agent", agent)
                .post(ProgressBody("application/octet-stream", item.size.toLong(), progress) { okio.Buffer().write(item) }).build()
            // No time limit for the whole: a slow connection is fine as long as it moves.
            http.ask(request, seconds = 0) { r -> r.code.takeUnless { it == 201 && !hasId(r.body.string()) } ?: 0 }
        } catch (_: IOException) {
            throw SendError.Later()
        }
        when (status) {
            201 -> full = null
            401, 404 -> {
                refused(to)
                throw SendError.Closed(Reach.InviteRefused)
            }
            507 -> {
                full = to.box to clock()
                throw SendError.Closed(Reach.BoxFull)
            }
            413 -> throw SendError.Stop(SendProblem.TooLarge)
            400 -> throw SendError.Stop(SendProblem.Refused)
            // Too busy, or not the mailbox at all: the Wi-Fi of a hotel answers 200 with a page of its own.
            else -> throw SendError.Later()
        }
    }

    private fun hasId(answer: String): Boolean {
        @Serializable class Taken(val id: String = "")
        return try {
            format.decodeFromString<Taken>(answer).id.isNotEmpty()
        } catch (_: SerializationException) {
            false
        }
    }

    companion object {
        const val FULL_WAIT = 10 * 60_000L

        /** Never follows to another address: a photo goes to the mailbox or nowhere. */
        fun client(): OkHttpClient = OkHttpClient.Builder().followRedirects(false).followSslRedirects(false)
            .connectTimeout(10, TimeUnit.SECONDS).writeTimeout(30, TimeUnit.SECONDS).readTimeout(60, TimeUnit.SECONDS).build()
    }
}

/**
 * An invite this phone keeps. [fromFrame] is true when it came from the frame itself, at home.
 * [refused] is true once the mailbox did not take it any more.
 */
@Serializable
data class HeldInvite(val invite: Invite, val fromFrame: Boolean, val refused: Boolean = false)
