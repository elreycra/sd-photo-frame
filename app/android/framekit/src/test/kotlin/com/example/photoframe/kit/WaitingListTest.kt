package com.example.photoframe.kit

import java.io.File
import java.time.Instant
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.StandardTestDispatcher
import kotlinx.coroutines.test.TestScope
import kotlinx.coroutines.test.advanceTimeBy
import kotlinx.coroutines.test.currentTime
import kotlinx.coroutines.test.runCurrent
import kotlinx.coroutines.test.runTest
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

@OptIn(ExperimentalCoroutinesApi::class)
class WaitingListTest {
    @get:Rule val tmp = TemporaryFolder()

    /** A frame that does what the test says. */
    private class FakeRoute(override val takesFullSize: Boolean = true) : SendRoute {
        override val endsOnFrame = takesFullSize
        var reach = Reach.Ready
        var answers = ArrayDeque<Exception>()
        var slow: CompletableDeferred<Unit>? = null
        val got = mutableListOf<String>()
        val tries = mutableListOf<Long>()
        var clock: () -> Long = { 0 }

        override suspend fun reach(): Reach {
            tries += clock()
            return reach
        }

        override suspend fun send(picture: OutgoingPicture, progress: (Double) -> Unit) {
            progress(0.5)
            slow?.await()
            answers.removeFirstOrNull()?.let { throw it }
            got += picture.file.readText()
        }
    }

    /** "Draws" a picture by writing down what it was asked for. */
    private class FakeWork : PhotoWork {
        var drawn = 0
        var trouble: (() -> Nothing)? = null
        override fun look(photo: File): PhotoFacts {
            if (photo.readText() == "bad") throw PictureError.NotAPhoto()
            return PhotoFacts(PixelSize(4032, 3024), Instant.ofEpochSecond(1_000))
        }

        override fun finish(photo: File, recipe: Recipe, screen: Screen, fullSize: Boolean, to: File): Boolean {
            trouble?.invoke()
            to.writeText("${photo.readText()} ${++drawn} ${recipe.turns}${if (fullSize) " full" else ""}")
            return false
        }
    }

    private val route = FakeRoute()
    private val work = FakeWork()
    private val folder by lazy { File(tmp.root, "waiting") }

    private fun TestScope.list(vararg routes: SendRoute = arrayOf(route)): WaitingList {
        route.clock = { currentTime / 1000 }
        return WaitingList(QueueStore(folder), routes.toList(), work, backgroundScope, io = StandardTestDispatcher(testScheduler))
    }

    private suspend fun WaitingList.pick(name: String) = add(FrameWay.Landscape) { it.writeText(name) }
    private fun WaitingList.stages() = photos.value.map { it.stage }

    @Test fun `pick, edit, send`() = runTest {
        val list = list()
        val job = list.start()
        val id = list.pick("a")
        assertEquals(CropShape.Fill, list[id]!!.recipe.shape)
        list.edit(id, list[id]!!.recipe.copy(turns = 1))
        assertTrue(list[id]!!.edited)
        runCurrent()
        assertTrue("nothing is sent before the button", route.got.isEmpty())
        list.sendChosen(fullSize = false)
        runCurrent()
        assertEquals(listOf("a 1 1"), route.got)
        assertEquals(listOf(Stage.Done), list.stages())
        assertFalse("the finished picture is not needed any more", list.store.finished(id).exists())
        list.edit(id, list[id]!!.suggested)
        assertEquals("too late to edit", 1, list[id]!!.recipe.turns)
        list.clearDone()
        runCurrent()
        assertEquals(emptyList<QueuedPhoto>(), list.photos.value)
        assertEquals(listOf("list.json"), folder.list()!!.toList())
        job.cancel()
    }

    @Test fun `something that is no photo leaves nothing behind`() = runTest {
        val list = list()
        val failed = runCatching { list.pick("bad") }
        assertTrue(failed.exceptionOrNull() is PictureError.NotAPhoto)
        assertTrue(list.photos.value.isEmpty())
        assertEquals(emptyList<String>(), folder.list()!!.toList())
    }

    @Test fun `carries on after the app was closed`() = runTest {
        route.reach = Reach.NotNow
        val first = list()
        val job = first.start()
        val a = first.pick("a")
        val b = first.pick("b")
        first.edit(b, first[b]!!.recipe.copy(light = Light(contrast = 20.0)))
        first.sendChosen(fullSize = true)
        val c = first.pick("c") // picked, and the button not pressed
        runCurrent()
        job.cancel()

        File(folder, "left over.part").writeText("x")
        route.reach = Reach.Ready
        val second = list()
        assertEquals(listOf(a, b, c), second.photos.value.map { it.id })
        assertEquals(20.0, second[b]!!.recipe.light.contrast, 0.0)
        assertEquals(1_000L, second[a]!!.takenAt!!.epochSecond)
        assertFalse(File(folder, "left over.part").exists())
        second.start()
        runCurrent()
        assertEquals(listOf("a 1 0 full", "b 2 0 full"), route.got)
        assertEquals(listOf(Stage.Done, Stage.Done, Stage.Choosing), second.stages())
    }

    @Test fun `waits longer each time and sends the same bytes`() = runTest {
        val list = list()
        list.start()
        list.pick("a")
        repeat(6) { route.answers += SendError.Later() }
        list.sendChosen(false)
        runCurrent()
        assertTrue(list.sending.value.outOfReach)
        advanceTimeBy(200_000)
        assertEquals(listOf(0L, 2, 7, 17, 47, 77, 107), route.tries)
        assertEquals(listOf("a 1 0"), route.got)
        assertEquals("drawn once for all tries", 1, work.drawn)
        assertFalse(list.sending.value.outOfReach)
    }

    @Test fun `tries at once when the network comes back`() = runTest {
        route.reach = Reach.NotNow
        val list = list()
        list.start()
        list.pick("a")
        list.sendChosen(false)
        advanceTimeBy(60_000)
        val before = route.tries.size
        route.reach = Reach.Ready
        list.wake()
        runCurrent()
        assertEquals(before + 1, route.tries.size)
        assertEquals(1, route.got.size)
    }

    @Test fun `a refused photo does not hold up the others`() = runTest {
        val list = list()
        list.start()
        val a = list.pick("a")
        list.pick("b")
        route.answers += SendError.Stop(SendProblem.Refused)
        list.sendChosen(false)
        runCurrent()
        assertEquals(listOf(Stage.Failed, Stage.Done), list.stages())
        assertEquals(SendProblem.Refused, list[a]!!.problem)
        list.tryAgain(a)
        runCurrent()
        assertEquals(Stage.Done, list[a]!!.stage)
        assertNull(list[a]!!.problem)
    }

    @Test fun `a full card stops all`() = runTest {
        val list = list()
        list.start()
        repeat(3) { list.pick("$it") }
        route.answers += SendError.Stop(SendProblem.CardFull)
        list.sendChosen(false)
        advanceTimeBy(100_000)
        assertEquals(List(3) { SendProblem.CardFull }, list.photos.value.map { it.problem })
        assertEquals(1, route.tries.size)
    }

    @Test fun `a refused phone keeps the photos waiting`() = runTest {
        route.reach = Reach.JoinAgain
        val list = list()
        list.start()
        list.pick("a")
        list.sendChosen(false)
        advanceTimeBy(100_000)
        assertTrue(list.sending.value.needsJoin)
        assertEquals("no use in trying until somebody joins", 1, route.tries.size)
        assertEquals(listOf(Stage.Waiting), list.stages())
        route.reach = Reach.Ready
        list.wake()
        runCurrent()
        assertFalse(list.sending.value.needsJoin)
        assertEquals(listOf(Stage.Done), list.stages())
    }

    @Test fun `full size is never quietly shrunk`() = runTest {
        route.reach = Reach.NotNow
        val away = FakeRoute(takesFullSize = false) // what a mailbox would be
        val list = list(route, away)
        list.start()
        list.pick("a")
        list.sendChosen(fullSize = true)
        runCurrent()
        list.pick("b")
        advanceTimeBy(40_000)
        assertTrue(away.got.isEmpty())
        assertEquals(Stage.Waiting, list.stages()[0])
        list.sendChosen(fullSize = false)
        runCurrent()
        assertEquals("it does not hold up the others", listOf("b 1 0"), away.got)
        assertEquals(listOf(Stage.Waiting, Stage.Done), list.stages())
        assertTrue(list.photos.value[1].onItsWay)
        route.reach = Reach.Ready
        list.wake()
        runCurrent()
        assertEquals(listOf("a 2 0 full"), route.got)
        assertFalse(list.photos.value[0].onItsWay)
    }

    @Test fun `a smaller one goes now, when asked`() = runTest {
        route.reach = Reach.NotNow
        val away = FakeRoute(takesFullSize = false)
        val list = list(route, away)
        list.start()
        val a = list.pick("a")
        list.sendChosen(fullSize = true)
        advanceTimeBy(5_000)
        list.sendSmaller(a)
        runCurrent()
        assertEquals(listOf("a 1 0"), away.got)
    }

    @Test fun `the mailbox helps a phone that the frame forgot`() = runTest {
        route.reach = Reach.JoinAgain
        val away = FakeRoute(takesFullSize = false)
        val list = list(route, away)
        list.start()
        list.pick("a")
        list.sendChosen(false)
        runCurrent()
        assertEquals(1, away.got.size)
        assertTrue("the person is asked to join again all the same", list.sending.value.needsJoin)
        away.reach = Reach.InviteRefused
        list.pick("b")
        list.sendChosen(false)
        advanceTimeBy(100_000)
        assertEquals("only a person can help now", 2, away.tries.size)
        assertEquals(1, list.unsent)
    }

    @Test fun `a full box is asked again later`() = runTest {
        route.reach = Reach.None
        val away = FakeRoute(takesFullSize = false).apply { answers += SendError.Closed(Reach.BoxFull) }
        val list = list(route, away)
        list.start()
        list.pick("a")
        list.sendChosen(false)
        runCurrent()
        assertTrue(list.sending.value.boxFull)
        away.reach = Reach.BoxFull
        advanceTimeBy(60_000)
        assertTrue(list.sending.value.boxFull)
        away.reach = Reach.Ready
        advanceTimeBy(31_000)
        assertEquals(listOf(Stage.Done), list.stages())
    }

    @Test fun `too large at full size goes smaller only when asked`() = runTest {
        val list = list()
        list.start()
        val a = list.pick("a")
        route.answers += SendError.Stop(SendProblem.TooLarge)
        list.sendChosen(fullSize = true)
        runCurrent()
        assertEquals(SendProblem.TooLarge, list[a]!!.problem)
        assertTrue(list[a]!!.fullSize)
        list.tryAgain(a, smaller = true)
        runCurrent()
        assertEquals(listOf("a 2 0"), route.got)
    }

    @Test fun `taking a photo off while it is sent`() = runTest {
        val list = list()
        list.start()
        val a = list.pick("a")
        list.pick("b")
        route.slow = CompletableDeferred()
        list.sendChosen(false)
        runCurrent()
        assertEquals(a, list.sending.value.id)
        assertEquals(0.5, list.sending.value.part, 0.0)
        list.remove(a)
        runCurrent()
        assertFalse(list.store.photo(a).exists())
        route.slow!!.complete(Unit)
        runCurrent()
        assertEquals(listOf("b 2 0"), route.got)
        assertEquals(listOf(Stage.Done), list.stages())
    }

    @Test fun `a photo that closes the app is given up`() = runTest {
        val first = list()
        val a = first.pick("a")
        first.sendChosen(false)
        runCurrent()
        // What the disk looks like after the app was closed twice in the middle of drawing.
        val json = File(folder, "list.json").readText()
        assertTrue(json, json.contains("\"waiting\""))
        File(folder, "list.json").writeText(json.replace("\"stage\":\"waiting\"", "\"stage\":\"waiting\",\"tries\":2"))
        val second = list()
        second.start()
        runCurrent()
        assertEquals(SendProblem.Unreadable, second[a]!!.problem)
        assertEquals(0, work.drawn)
        second.tryAgain(a)
        runCurrent()
        assertEquals(Stage.Done, second[a]!!.stage)
    }

    @Test fun `the try is on the disk before drawing starts`() = runTest {
        val list = list()
        list.start()
        list.pick("a")
        var seen = ""
        work.trouble = {
            seen = File(folder, "list.json").readText()
            throw PictureError.OutOfMemory()
        }
        list.sendChosen(false)
        runCurrent()
        assertTrue(seen, seen.contains("\"tries\":1"))
        assertEquals(SendProblem.Unreadable, list.photos.value[0].problem)
    }

    @Test fun `a broken list does not stop the app`() = runTest {
        folder.mkdirs()
        File(folder, "list.json").writeText("[{\"id\":")
        assertTrue(list().photos.value.isEmpty())
        val list = list()
        val a = list.pick("a")
        list.store.photo(a).delete()
        assertTrue("its photo is gone", list().photos.value.isEmpty())
    }

    @Test fun `the frame is turned`() = runTest {
        val list = list()
        val sent = list.pick("sent")
        list.sendChosen(false)
        val a = list.pick("a")
        val b = list.pick("b")
        list.edit(b, list[b]!!.recipe.copy(tilt = 3.0))
        list.frameIs(Screen(), FrameWay.Portrait)
        assertEquals("a photo on its way keeps its crop", FrameWay.Landscape, list[sent]!!.recipe.way)
        assertEquals(FrameWay.Portrait, list[a]!!.recipe.way)
        assertEquals("an edit is never changed", FrameWay.Landscape, list[b]!!.recipe.way)
    }

    @Test fun `addresses people type`() {
        assertEquals(FrameAddress("192.168.1.20", 80), FrameAddress.parse(" 192.168.1.20 "))
        assertEquals(FrameAddress("10.0.2.2", 8080), FrameAddress.parse("http://10.0.2.2:8080/"))
        assertEquals(FrameAddress("192.168.1.23", 8080), FrameAddress.parse("Http://192.168.1.23:8080/")) // keyboards like capitals
        assertNull("an address of the internet", FrameAddress.parse("8.8.8.8"))
        assertEquals(FrameAddress("photoframe.local", 80), FrameAddress.parse("PhotoFrame.local"))
        assertEquals(FrameAddress("fe80::1", 81), FrameAddress.parse("[fe80::1]:81"))
        for (wrong in listOf("", "192.168.1", "192.168.1.999", "a b", "10.0.2.2:99999", "https://x.com/y", "10.0.2.2:")) {
            assertNull(wrong, FrameAddress.parse(wrong))
        }
    }

    @Test fun `only addresses inside the home`() {
        fun ask(host: String) = HomeDns(FrameAddress(host)).lookup("photoframe.local")
        for (home in listOf("192.168.1.20", "10.0.2.2", "172.16.0.9", "169.254.3.4", "127.0.0.1", "fd12::1", "fe80::1")) assertEquals(1, ask(home).size)
        for (away in listOf("8.8.8.8", "172.32.0.1", "100.64.0.1", "0.0.0.0", "224.0.0.251", "2001:db8::1", "::ffff:8.8.8.8")) {
            assertThrows(away, NotAtHomeException::class.java) { ask(away) }
        }
        assertThrows(java.net.UnknownHostException::class.java) { HomeDns(FrameAddress("10.0.2.2")).lookup("example.com") }
    }
}
