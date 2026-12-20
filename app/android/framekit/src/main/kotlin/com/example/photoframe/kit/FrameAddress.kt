package com.example.photoframe.kit

import java.net.Inet6Address
import java.net.InetAddress
import java.net.UnknownHostException
import kotlinx.serialization.Serializable
import okhttp3.Dns

/**
 * Where a frame answers in the home: a number such as 192.168.1.20, or a name such as
 * photoframe.local.
 */
@Serializable
data class FrameAddress(val host: String, val port: Int = 80) {
    override fun toString(): String {
        val shown = if (':' in host) "[$host]" else host
        return if (port == 80) shown else "$shown:$port"
    }

    /** Can only be inside a home: a name that ends in .local, or four numbers that are never used on the internet. */
    val isLocal: Boolean
        get() = if (isFourNumbers(host)) isPrivate(InetAddress.getByAddress(ByteArray(4) { host.split('.')[it].toInt().toByte() }))
        else host.endsWith(".local") && host.split('.').none { it.isEmpty() }

    companion object {
        private val plain = Regex("""([A-Za-z0-9._-]+)(?::([0-9]{1,5}))?""")
        private val six = Regex("""\[([0-9A-Fa-f:.]+)](?::([0-9]{1,5}))?""")
        private val http = Regex("""^http://""", RegexOption.IGNORE_CASE)

        /** Reads what a person typed. Null when it cannot be an address. */
        fun parse(typed: String): FrameAddress? {
            val text = typed.trim().replace(http, "").trimEnd('/', '.')
            val (host, port) = (plain.matchEntire(text) ?: six.matchEntire(text))?.destructured ?: return null
            val number = if (port.isEmpty()) 80 else port.toInt()
            if (number !in 1..65535 || host.startsWith('.') || host.startsWith('-')) return null
            val address = FrameAddress(host.lowercase(), number)
            // Four numbers with a mistake in them are not a name, and those of the internet are not a frame.
            return address.takeUnless { host.all { it in '0'..'9' || it == '.' } && !address.isLocal }
        }

        private val number = Regex("0|[1-9][0-9]{0,2}")

        /** Without extra zeros: some programs read 010 as 8, and that is an address on the internet. */
        private fun isFourNumbers(host: String) =
            host.split('.').let { p -> p.size == 4 && p.all { n -> number.matches(n) && n.toInt() <= 255 } }
    }
}

/** True for addresses that exist only inside a home or on this phone, never on the internet. */
fun isPrivate(a: InetAddress): Boolean {
    if (a.isAnyLocalAddress || a.isMulticastAddress) return false
    if (a.isLoopbackAddress || a.isLinkLocalAddress) return true
    val first = a.address[0].toInt() and 0xFF
    // fc00::/7 is the IPv6 kind. Java's "site local" is the old one for IPv6, and right for IPv4.
    return if (a is Inet6Address) first and 0xFE == 0xFC else a.isSiteLocalAddress
}

class NotAtHomeException(host: String) : UnknownHostException("$host is not an address inside the home")

/**
 * Every request is for http://photoframe.local, the only name the app may use without
 * encryption. This says which number that is, and refuses numbers outside the home.
 */
/* A data class, so that two calls to the same frame can share a connection. */
internal data class HomeDns(private val address: FrameAddress, private val system: Dns = Dns.SYSTEM) : Dns {
    override fun lookup(hostname: String): List<InetAddress> {
        if (hostname != NAME) throw UnknownHostException(hostname)
        return system.lookup(address.host).filter(::isPrivate).ifEmpty { throw NotAtHomeException(address.host) }
    }

    companion object {
        const val NAME = "photoframe.local"
    }
}
