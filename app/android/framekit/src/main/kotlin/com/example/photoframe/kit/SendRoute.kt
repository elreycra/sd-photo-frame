package com.example.photoframe.kit

import java.io.File
import java.time.Instant
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/**
 * One way to get a picture to the frame. Version 1 has one, [HomeRoute]. Another way can be
 * added without changing the waiting list or the screens.
 */
interface SendRoute {
    /** Whether pictures sent with "keep full size" may go this way. */
    val takesFullSize: Boolean

    suspend fun reach(): Reach

    /** Returns once the picture is safe on the frame. Throws a [SendError]. */
    suspend fun send(picture: OutgoingPicture, progress: (Double) -> Unit)
}

enum class Reach {
    Ready,
    NotNow,

    /** The frame does not know this phone any more. */
    JoinAgain,
}

/** [file] is the finished JPEG. It is the same for every try, so the frame can tell that it already has it. */
class OutgoingPicture(val file: File, val takenAt: Instant?)

sealed class SendError(message: String) : Exception(message) {
    /** No answer. Waiting can fix it. */
    class Later : SendError("No answer")
    class JoinAgain : SendError("The frame does not know this phone")

    /** Waiting will not fix it. */
    class Stop(val problem: SendProblem) : SendError("Stopped: $problem")
}

/** Why a photo was not sent. The app has its own words for each. */
@Serializable
enum class SendProblem {
    @SerialName("cardFull") CardFull,
    @SerialName("cardMissing") CardMissing,
    @SerialName("tooLarge") TooLarge,
    @SerialName("refused") Refused,
    @SerialName("unreadable") Unreadable,
    ;

    /** These are about the frame, so the photos behind it would fail in the same way. */
    internal val stopsEverything: Boolean get() = this == CardFull || this == CardMissing
}
