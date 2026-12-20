package com.example.photoframe.kit

import java.io.File
import java.time.Instant
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonPrimitive
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

/** Sending from away, against the fake mailbox and the fake frame that collects from it. */
class MailboxTest {
    @get:Rule val tmp = TemporaryFolder()
    private val fakes by lazy { Fakes(tmp.root) }
    private val http = HomeApi.client()
    private val scope = CoroutineScope(Dispatchers.Default)
    @Volatile private var held: HeldInvite? = null
    @Volatile private var api: HomeApi? = null
    @Volatile private var later = 0L

    @After fun stop() {
        scope.cancel()
        fakes.stop()
    }

    private suspend fun join(): HomeApi {
        val token = HomeApi(http, fakes.frame).pair("123456", "Test phone").token
        return HomeApi(http, fakes.frame, token).also { api = it }
    }

    private suspend fun setUp(): HeldInvite {
        val info = join().setUpMailbox(fakes.mailbox, Fakes.PASSWORD)
        assertEquals(MailboxState.OK, info.state)
        return HeldInvite(Invite.read(info.invite!!, trial = true)!!, fromFrame = true).also { held = it }
    }

    private val mailbox = MailboxRoute(
        MailboxRoute.client(), "SD-Photo-Frame/0.1 (Android)", { held }, refused = { held = held?.copy(refused = true) },
        clock = { System.nanoTime() / 1_000_000 + later },
    )
    private val home by lazy {
        HomeRoute({ api?.let { JoinedFrame(runBlocking { runCatching { it.status().id }.getOrDefault("?") }, it) } }, another = { held != null })
    }
    private val work = object : PhotoWork {
        override fun look(photo: File) = PhotoFacts(PixelSize(1280, 800), Instant.parse("2026-12-20T15:30:12Z"))
        override fun finish(photo: File, recipe: Recipe, screen: Screen, fullSize: Boolean, to: File) = false.also { photo.copyTo(to, overwrite = true) }
    }
    private val list by lazy { WaitingList(QueueStore(File(tmp.root, "waiting")), listOf(home, mailbox), work, scope).also { it.start() } }

    private suspend fun send(extra: Int = 2_000, fullSize: Boolean = false) {
        list.add(FrameWay.Landscape) { testJpeg(it, extra) }
        list.sendChosen(fullSize)
    }

    private suspend fun allDone() = withTimeout(20_000) { list.photos.first { l -> l.all { it.stage == Stage.Done } } }
    private suspend fun until(test: (Sending) -> Boolean) = withTimeout(20_000) { list.sending.first(test) }

    private val waiting get() = fakes.mailbox("state")["waiting"]!!.jsonPrimitive.int
    private val onCard get() = File(tmp.root, "card/photos").walk().count { it.extension == "jpg" }
    private fun collect() = fakes.frame("check", "{}")["collected"]!!.jsonPrimitive.int

    /** AP2, IN2 and AP6: one button, and the app finds the way. */
    @Test fun `home, away and home again`() = runBlocking {
        setUp()
        send()
        assertFalse(allDone().last().onItsWay)
        assertEquals(1, onCard)

        fakes.frame("set", """{"offline":true}""")
        home.lookAgain()
        send(1_500_000)
        assertTrue(allDone().last().onItsWay)
        assertEquals(1, waiting)
        assertEquals("not collected yet", 1, onCard)

        fakes.frame("set", """{"offline":false}""")
        assertEquals(1, collect())
        assertEquals("on the card of the frame", 2, onCard)
        assertEquals(0, waiting)
        home.lookAgain()
        send()
        assertFalse(allDone().last().onItsWay)
        assertEquals(3, onCard)
    }

    /** Weak Wi-Fi at home: it answers, but a photo does not get through. The mailbox takes over for a minute. */
    @Test fun `home breaks off in the middle of a photo`() = runBlocking {
        setUp()
        for ((sent, trouble) in listOf("dropNext", "loseAnswer").withIndex()) {
            home.lookAgain()
            fakes.frame("set", """{"$trouble":1}""")
            send(600_000)
            assertTrue(trouble, allDone().last().onItsWay)
            assertEquals(trouble, 1, waiting)
            collect()
            assertEquals("$trouble: there once, even when both ways brought it", sent + 1, onCard)
        }
        send()
        assertTrue("the minute is not over", allDone().last().onItsWay)
    }

    /** The answer gets lost, the mailbox is busy, the connection drops: each photo arrives once. */
    @Test fun `trouble on the way`() = runBlocking {
        setUp()
        api = null // a phone that was only invited
        for (trouble in listOf("loseAnswer", "busy", "dropNext")) {
            fakes.mailbox("set", """{"$trouble":1}""")
            send(600_000)
            allDone()
        }
        assertEquals("the one without an answer is there twice", 4, waiting)
        collect()
        assertEquals("and is kept once", 3, onCard)
    }

    /** 200 and a page of its own is not "sent". */
    @Test fun `the Wi-Fi of a hotel`() = runBlocking {
        setUp()
        api = null
        fakes.mailbox("set", """{"wifiLogin":true}""")
        send()
        until { it.outOfReach }
        assertEquals(Stage.Waiting, list.photos.value.single().stage)
        fakes.mailbox("set", """{"wifiLogin":false}""")
        list.wake()
        allDone()
        assertEquals(1, waiting)
    }

    @Test fun `a full box`() = runBlocking {
        setUp()
        api = null
        fakes.mailbox("set", """{"full":true}""")
        send()
        until { it.boxFull }
        fakes.mailbox("set", """{"full":false}""")
        list.wake()
        until { it.boxFull && it.id == null }
        assertEquals("not asked again for 10 minutes", Reach.BoxFull, mailbox.reach())
        later = MailboxRoute.FULL_WAIT
        list.wake()
        allDone()
        assertEquals(1, waiting)
    }

    /** IN8: a new invite blocks the old one. The photos stay until a new one is there. */
    @Test fun `an invite that was reset`() = runBlocking {
        val old = setUp()
        val token = api!!.resetInvite()
        refused("bad_token") { api!!.status() }
        val fresh = HomeApi(http, fakes.frame, token)
        api = null
        send(1_500_000)
        withTimeout(40_000) { while (mailbox.reach() != Reach.InviteRefused) kotlinx.coroutines.delay(50) }
        assertEquals(Stage.Waiting, list.photos.value.single().stage)
        assertEquals(0, waiting)

        val new = Invite.read(fresh.mailbox().invite!!, trial = true)!!
        assertTrue(new.sameBox(old.invite))
        assertNotEquals(old.invite.token, new.token)
        held = HeldInvite(new, fromFrame = false)
        list.wake()
        allDone()
        assertEquals(1, collect())
        assertEquals("the frame can open it", 1, onCard)
    }

    /** AP4: never quietly shrunk. It waits for home, and the others go. */
    @Test fun `full size while away`() = runBlocking {
        setUp()
        fakes.frame("set", """{"offline":true}""")
        home.lookAgain()
        send(fullSize = true)
        send()
        withTimeout(20_000) { list.photos.first { l -> l.last().stage == Stage.Done } }
        assertEquals(Stage.Waiting, list.photos.value.first().stage)
        assertEquals(1, waiting)
        fakes.frame("set", """{"offline":false}""")
        home.lookAgain()
        list.wake()
        assertFalse(allDone().first().onItsWay)
        assertEquals(1, onCard)
    }

    @Test fun `setting up and turning off`() = runBlocking {
        val api = join()
        assertEquals(MailboxState.OFF, api.mailbox().state)
        assertEquals(MailboxState.OFF, api.status().mailbox?.state)
        refused("mailbox_password") { api.setUpMailbox(fakes.mailbox, "another password 123") }
        refused("bad_request") { api.setUpMailbox("http://example.com", Fakes.PASSWORD) }
        fakes.mailbox("set", """{"offline":true}""")
        refused("mailbox_unreachable") { api.setUpMailbox(fakes.mailbox, Fakes.PASSWORD) }
        assertEquals("nothing has changed", MailboxState.OFF, api.mailbox().state)
        fakes.mailbox("set", """{"offline":false}""")
        val info = api.setUpMailbox(fakes.mailbox, Fakes.PASSWORD)
        assertEquals(fakes.mailbox, info.url)
        assertEquals(MailboxState.OK, api.status().mailbox?.state)

        fakes.mailbox("set", """{"offline":true}""")
        refused("mailbox_unreachable") { api.resetInvite() }
        assertEquals("old invites still work", info.invite, api.mailbox().invite)
        fakes.mailbox("set", """{"offline":false}""")
        api.turnOffMailbox()
        assertEquals(MailboxState.OFF, api.mailbox().state)
        assertEquals(0, fakes.mailbox("state")["boxes"]!!.jsonPrimitive.int)
        assertTrue(fakes.frame("state")["log"]!!.jsonArray.isNotEmpty())
    }

    private suspend fun refused(code: String, block: suspend () -> Unit) = try {
        block()
        fail("expected $code")
    } catch (e: FrameRefused) {
        assertEquals(code, e.code)
    }
}
