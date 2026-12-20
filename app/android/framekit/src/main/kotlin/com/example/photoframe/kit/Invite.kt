package com.example.photoframe.kit

import java.net.URLDecoder
import kotlinx.serialization.Serializable

/**
 * The address of a mailbox: always https, and never with a path. [trial] is for debug builds. It
 * also lets the fake mailbox on this computer in, which has no https.
 */
object MailboxAddress {
    private val shape = Regex("""(?:([a-z]+)://)?([a-z0-9.-]+)(?::([0-9]{1,5}))?/?""")
    private val label = Regex("""[a-z0-9]([a-z0-9-]*[a-z0-9])?""")
    private val fakes = setOf("127.0.0.1", "10.0.2.2")

    /** Such as https://photo-mailbox.ana.workers.dev. Null when it cannot be one. */
    fun parse(typed: String, trial: Boolean): String? {
        val (scheme, host, port) = shape.matchEntire(typed.trim().lowercase())?.destructured ?: return null
        val parts = host.split('.')
        if (parts.size < 2 || !parts.all(label::matches)) return null
        if (port.isNotEmpty() && port.toInt() !in 1..65535) return null
        return when (scheme) {
            "", "https" -> "https://$host" + if (port.isEmpty() || port == "443") "" else ":$port"
            "http" -> if (trial && host in fakes) "http://$host" + if (port.isEmpty()) "" else ":$port" else null
            else -> null
        }
    }
}

/** The password of a mailbox, as a person types it. It travels in a header, so only plain signs work. */
sealed interface TypedPassword {
    class Good(val password: String) : TypedPassword
    data object TooShort : TypedPassword
    data object TooLong : TypedPassword
    data object OtherSigns : TypedPassword

    companion object {
        fun read(typed: String): TypedPassword {
            val text = typed.trim()
            return when {
                text.any { it !in ' '..'~' } -> OtherSigns
                text.length < 16 -> TooShort
                text.length > 200 -> TooLong
                else -> Good(text)
            }
        }
    }
}

/**
 * Lets a phone send photos through the mailbox of a frame. It is a key: whoever has it can send.
 * So it never shows up in a log, and [toString] says nothing.
 */
@Serializable
data class Invite(val mailbox: String, val box: String, val token: String, val key: String, val hangs: FrameWay = FrameWay.Landscape) {
    /** Without https:// in front, to show it. */
    val name: String get() = mailbox.substringAfter("://")

    /** The same frame, maybe with a newer token and key. */
    fun sameBox(other: Invite) = mailbox == other.mailbox && box == other.box

    override fun toString() = "Invite"

    companion object {
        private val web = Regex("""(https?://[^/#?]+)/?#(.+)""", RegexOption.IGNORE_CASE)
        private val app = Regex("""photoframe://join/?#(.+)""", RegexOption.IGNORE_CASE)
        private val box = Regex("""[A-Za-z0-9_-]{22,100}""")
        private val token = Regex("""[A-Za-z0-9_-]{22,128}""")
        private val key = Regex("""[A-Za-z0-9_-]{43}""")
        private val size = Regex("""([0-9]{1,5})x([0-9]{1,5})""")

        /** Reads the link, both kinds. Null for everything else. */
        fun read(link: String, trial: Boolean): Invite? {
            val text = link.trim()
            val page = web.matchEntire(text)
            val fields = fields(page?.groupValues?.get(2) ?: app.matchEntire(text)?.groupValues?.get(1) ?: return null) ?: return null
            val mailbox = MailboxAddress.parse(page?.groupValues?.get(1) ?: fields["u"] ?: return null, trial) ?: return null
            return Invite(
                mailbox,
                box = fields["b"]?.takeIf(box::matches) ?: return null,
                token = fields["t"]?.takeIf(token::matches) ?: return null,
                key = fields["k"]?.takeIf(key::matches) ?: return null,
                hangs = way(fields["d"].orEmpty()),
            )
        }

        /** Finds the link in what somebody copied, which is often the whole message around it. */
        fun find(text: String, trial: Boolean): Invite? =
            read(text, trial) ?: text.split(Regex("""\s+""")).firstNotNullOfOrNull { read(it, trial) }

        /** Null when a field appears twice: then nobody can say which one counts. */
        private fun fields(text: String): Map<String, String>? {
            val all = text.split('&').filter { it.isNotEmpty() }.map {
                val value = try {
                    URLDecoder.decode(it.substringAfter('=', ""), "UTF-8")
                } catch (_: IllegalArgumentException) {
                    return null
                }
                it.substringBefore('=') to value
            }
            return all.toMap().takeIf { it.size == all.size }
        }

        private fun way(size: String): FrameWay {
            val (width, height) = this.size.matchEntire(size)?.destructured ?: return FrameWay.Landscape
            return if (width.toInt() in 1 until height.toInt()) FrameWay.Portrait else FrameWay.Landscape
        }
    }
}
