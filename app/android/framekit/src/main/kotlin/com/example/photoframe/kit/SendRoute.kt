package com.example.photoframe.kit

import java.io.File
import java.time.Instant
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/**
 * One way to get a picture to the frame: [HomeRoute] or [MailboxRoute]. The waiting list asks
 * them in order, so the person never has to choose.
 */
interface SendRoute {
    /** Whether pictures sent with "keep full size" may go this way. */
    val takesFullSize: Boolean

    /** True when the frame itself confirms the picture. The mailbox only keeps it for the frame. */
    val endsOnFrame: Boolean

    suspend fun reach(): Reach

    /** Returns once the picture is safe there. Throws a [SendError]. */
    suspend fun send(picture: OutgoingPicture, progress: (Double) -> Unit)
}

enum class Reach {
    Ready,
    NotNow,

    /** The frame does not know this phone any more. */
    JoinAgain,

    /** The mailbox does not take the invite any more. Only a new one helps. */
    InviteRefused,

    /** The mailbox is full until the frame collects. */
    BoxFull,

    /** This phone does not have this way. */
    None,
}

/** [file] is the finished JPEG. It is the same for every try, so the frame can tell that it already has it. */
class OutgoingPicture(val file: File, val takenAt: Instant?)

sealed class SendError(message: String) : Exception(message) {
    /** No answer. Waiting can fix it. */
    class Later : SendError("No answer")

    /** This way said no to the phone, not to the photo. The route's next [SendRoute.reach] says the same. */
    class Closed(val reach: Reach) : SendError("Closed: $reach")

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
