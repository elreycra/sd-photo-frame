package com.example.photoframe.kit

import java.io.File
import java.time.Instant
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import kotlinx.serialization.json.jsonArray
import org.junit.After
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

/** The network client against the fake frame, over a real connection. */
class HomeTest {
    @get:Rule val tmp = TemporaryFolder()
    private val http = HomeApi.client()
    private val fakes by lazy { Fakes(tmp.root) }
    private val address get() = fakes.frame

    @After fun stop() = fakes.stop()

    private fun fake(path: String, body: String? = null) = fakes.frame(path, body)
    private fun jpeg(name: String, extra: Int = 1000) = testJpeg(File(tmp.root, name), extra)
    private fun homeRoute(frame: () -> JoinedFrame?) = HomeRoute(frame)

    private fun photosOnFrame() = fake("state")["photos"]!!.jsonArray.size

    private suspend fun join(): HomeApi {
        val paired = HomeApi(http, address).pair("123456", "Test phone")
        assertTrue(paired.frame.id.isNotEmpty())
        return HomeApi(http, address, paired.token)
    }

    private suspend fun refused(code: String, block: suspend () -> Unit) = try {
        block()
        fail("expected $code")
    } catch (e: FrameRefused) {
        assertEquals(code, e.code)
    }

    @Test fun `join, send, look, delete`() = runBlocking {
        refused("wrong_code") { HomeApi(http, address).pair("000000", "x") }
        refused("bad_token") { HomeApi(http, address, "wrong").status() }
        val api = join()
        val status = api.status()
        assertEquals(Screen(1280, 800), status.display.screen)
        assertEquals(FrameWay.Landscape, status.display.hangs)
        assertTrue(status.card.state == "ok" && status.card.freeBytes > 0)

        val parts = mutableListOf<Double>()
        val file = jpeg("a.jpg", 300_000)
        val added = api.add(file, Instant.parse("2026-12-20T15:30:12.345Z")) { parts += it }
        assertFalse(added.duplicate)
        assertTrue("sent again is kept once", api.add(file, null) { }.duplicate)
        assertEquals(1.0, parts.last(), 0.0)
        assertTrue(parts.size > 5 && parts == parts.sorted())

        api.add(jpeg("b.jpg"), null) { }
        val page = api.photos(limit = 1)
        assertEquals(1, page.photos.size)
        val rest = api.photos(after = page.next)
        assertEquals(null, rest.next)
        val all = page.photos + rest.photos
        assertEquals("2026-12-20T15:30:12Z", all.first { it.id == added.id }.takenAt)
        val back = File(tmp.root, "back.jpg")
        api.photo(added.id, back)
        assertArrayEquals(file.readBytes(), back.readBytes())
        assertTrue(api.thumb(added.id).isNotEmpty())
        api.delete(added.id)
        refused("not_found") { api.delete(added.id) }
        assertEquals(1, photosOnFrame())
    }

    @Test fun `settings change one at a time`() = runBlocking {
        val api = join()
        val before = api.settings()
        val after = api.change(FrameSettings(hangs = FrameWay.Portrait, slideshow = Slideshow(order = Order.InOrder), timeZone = "Europe/Madrid"))
        assertEquals(before.copy(hangs = FrameWay.Portrait, slideshow = before.slideshow!!.copy(order = Order.InOrder), timeZone = "Europe/Madrid"), after)
        assertEquals(FrameWay.Portrait, api.status().display.hangs)
        assertEquals(FrameSettings(brightness = 5), after.copy(brightness = 5).changesFrom(after))
        refused("bad_request") { api.change(FrameSettings(brightness = 0)) }
        assertEquals(after, api.settings())
    }

    /** The waiting list, the route and the client together, with the frame causing trouble. */
    @Test fun `the waiting list gets everything onto the frame`() = runBlocking {
        val api = join()
        val id = api.status().id
        val work = object : PhotoWork {
            override fun look(photo: File) = PhotoFacts(PixelSize(1280, 800), null)
            override fun finish(photo: File, recipe: Recipe, screen: Screen, fullSize: Boolean, to: File) = false.also { photo.copyTo(to, overwrite = true) }
        }
        val scope = CoroutineScope(Dispatchers.Default)
        try {
            val list = WaitingList(QueueStore(File(tmp.root, "waiting")), listOf(homeRoute { JoinedFrame(id, api) }), work, scope)
            suspend fun pick(vararg f: File) = f.forEach { from -> list.add(FrameWay.Landscape) { from.copyTo(it) } }
            suspend fun until(what: String, test: (List<QueuedPhoto>) -> Boolean) =
                withTimeout(15_000) { list.photos.first(test) }.also { println("$what: ${it.map(QueuedPhoto::stage)}") }
            list.start()

            fake("set", """{"dropNext":1}""")
            pick(jpeg("1.jpg", 400_000), jpeg("2.jpg"))
            list.sendChosen(false)
            until("the connection was lost in the middle") { l -> l.all { it.stage == Stage.Done } }
            assertEquals(2, photosOnFrame())

            fake("set", """{"loseAnswer":1}""")
            pick(jpeg("3.jpg"))
            list.sendChosen(false)
            until("the answer was lost") { l -> l.all { it.stage == Stage.Done } }
            assertEquals("kept once", 3, photosOnFrame())

            fake("set", """{"freeBytes":1000}""")
            pick(jpeg("4.jpg", 3_000_000), jpeg("5.jpg", 2_000))
            list.sendChosen(false)
            until("card full") { l -> l.count { it.problem == SendProblem.CardFull } == 2 }
            fake("set", """{"freeBytes":null,"cardState":"missing"}""")
            list.photos.value.filter { it.stage == Stage.Failed }.forEach { list.tryAgain(it.id) }
            until("no card") { l -> l.count { it.problem == SendProblem.CardMissing } == 2 }
            fake("set", """{"cardState":"ok"}""")
            list.photos.value.filter { it.stage == Stage.Failed }.forEach { list.tryAgain(it.id) }
            until("card back") { l -> l.all { it.stage == Stage.Done } }

            File(tmp.root, "6.jpg").writeText("not a picture")
            pick(File(tmp.root, "6.jpg"))
            list.sendChosen(false)
            until("refused") { l -> l.last().problem == SendProblem.Refused }
            fakes.expected = 1 // this one was wrong on purpose
            list.clearDone()

            fake("set", """{"forgetPhones":true}""")
            pick(jpeg("7.jpg"))
            list.sendChosen(false)
            withTimeout(15_000) { list.sending.first { it.needsJoin } }
            assertEquals(Stage.Waiting, list.photos.value.last().stage)
            assertEquals(5, photosOnFrame())
        } finally {
            scope.cancel()
        }
    }

    @Test fun `stopping a photo in the middle`() = runBlocking {
        val api = join()
        fake("set", """{"bytesPerSecond":200000}""")
        val job = async(Dispatchers.Default) { api.add(jpeg("slow.jpg", 9_000_000), null) { } }
        delay(700)
        job.cancel()
        withTimeout(2_000) { job.join() }
        delay(500)
        fake("set", """{"bytesPerSecond":null}""")
        assertEquals(0, photosOnFrame())
        assertEquals("the frame still answers", "ok", api.status().card.state)
    }

    @Test fun `nobody there, or another frame`() = runBlocking {
        val api = join()
        val id = api.status().id
        assertEquals(Reach.Ready, homeRoute { JoinedFrame(id, api) }.reach())
        assertEquals(Reach.NotNow, homeRoute { JoinedFrame("another", api) }.reach())
        assertEquals(Reach.None, homeRoute { null }.reach())
        assertEquals(Reach.JoinAgain, homeRoute { JoinedFrame(id, HomeApi(http, address, "old token")) }.reach())
        fake("set", """{"offline":true}""")
        assertEquals(Reach.NotNow, homeRoute { JoinedFrame(id, api) }.reach())
        assertEquals(Reach.NotNow, homeRoute { JoinedFrame(id, HomeApi(http, FrameAddress("8.8.8.8"), "t")) }.reach())
    }
}
