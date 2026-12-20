package com.example.photoframe.kit

import java.io.File
import java.time.Instant
import java.util.Base64
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class InviteTest {
    @Serializable class Shared(val addresses: Addresses, val passwords: Passwords, val invites: Invites)
    @Serializable class Addresses(val good: List<Address>, val bad: List<Typed>)
    @Serializable class Address(val typed: String, val url: String, val debugOnly: Boolean = false)
    @Serializable class Typed(val typed: String, val why: String)
    @Serializable class Passwords(val good: List<Password>, val bad: List<Typed>)
    @Serializable class Password(val typed: String, val password: String)
    @Serializable class Invites(val good: List<Good>, val bad: List<Bad>)
    @Serializable class Good(val link: String, val mailbox: String, val box: String, val token: String, val key: String, val hangs: FrameWay, val debugOnly: Boolean = false)
    @Serializable class Bad(val link: String, val why: String)

    private val shared = read<Shared>("invites.json")

    @Test fun `addresses of a mailbox`() {
        assertTrue(shared.addresses.good.size >= 8 && shared.addresses.bad.size >= 15)
        for (a in shared.addresses.good) {
            assertEquals(a.typed, a.url, MailboxAddress.parse(a.typed, trial = true))
            assertEquals(a.typed, a.url.takeUnless { a.debugOnly }, MailboxAddress.parse(a.typed, trial = false))
        }
        for (a in shared.addresses.bad) for (trial in listOf(true, false)) assertNull("${a.why}: ${a.typed}", MailboxAddress.parse(a.typed, trial))
    }

    @Test fun passwords() {
        for (p in shared.passwords.good) assertEquals(p.password, (TypedPassword.read(p.typed) as TypedPassword.Good).password)
        for (p in shared.passwords.bad) assertFalse(p.why, TypedPassword.read(p.typed) is TypedPassword.Good)
        assertEquals(TypedPassword.TooShort, TypedPassword.read("1234567890abcde"))
        assertEquals(TypedPassword.OtherSigns, TypedPassword.read("contraseña-muy-larga"))
    }

    @Test fun invites() {
        assertTrue(shared.invites.good.size >= 16 && shared.invites.bad.size >= 22)
        for (g in shared.invites.good) {
            val wanted = Invite(g.mailbox, g.box, g.token, g.key, g.hangs)
            assertEquals(wanted, Invite.read(g.link, trial = true))
            assertEquals(wanted.takeUnless { g.debugOnly }, Invite.read(g.link, trial = false))
            assertEquals("in a message", wanted, Invite.find("Open this link: ${g.link}\nLove, Ana", trial = true))
            assertFalse("a key must not end up in a log", g.key in wanted.toString() || g.token in wanted.toString())
        }
        for (b in shared.invites.bad) for (trial in listOf(true, false)) assertNull(b.why, Invite.read(b.link, trial))
    }

    /** What the app draws is what its own scanner reads. The frame's code is tested in ScanTest. */
    @Test fun `the code of an invite`() {
        val link = shared.invites.good[0].link
        val code = codeFor(link)
        val side = (code.size + 8) * 4
        val light = ByteArray(side * side) { i -> if (code.getOrNull(i / side / 4 - 4)?.getOrNull(i % side / 4 - 4) == true) 20 else -20 }
        assertEquals(link, CodeReader().read(light, side, side, side))
    }

    @Serializable class Envelope(val photo: String, val cases: List<Case>)
    @Serializable class Case(val name: String, val expect: String, val key: String, val iv: String? = null, val json: String? = null, val item: String)

    /** Byte for byte what docs/test-vectors/envelope.json says. The frame passes the same examples. */
    @Test fun `sealed like the shared examples`() {
        val json = Json { ignoreUnknownKeys = true }
        val shared = json.decodeFromString<Envelope>(File(System.getProperty("shared"), "../../docs/test-vectors/envelope.json").readText())
        val photo = Base64.getUrlDecoder().decode(shared.photo)
        val cases = shared.cases.filter { it.expect == "ok" && it.iv != null && it.json != null }
        assertTrue("only ${cases.size}", cases.size >= 9)
        for (c in cases) {
            val item = Seal.item(c.key, c.json!!, photo, Base64.getUrlDecoder().decode(c.iv!!))
            assertArrayEquals(c.name, Base64.getUrlDecoder().decode(c.item), item)
        }
        val again = List(2) { Seal.item(cases[0].key, "{}", photo).copyOfRange(1, 13).toList() }
        assertNotEquals("a new IV every time", again[0], again[1])
    }

    @Test fun `what is sent along`() {
        assertEquals("{}", fieldsOf(null))
        assertEquals("""{"takenAt":"2026-12-20T15:30:12Z"}""", fieldsOf(Instant.parse("2026-12-20T15:30:12.345Z")))
    }
}
