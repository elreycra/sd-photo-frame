package com.example.photoframe

import android.Manifest
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.net.Uri
import android.os.SystemClock
import android.view.accessibility.AccessibilityNodeInfo
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.asAndroidBitmap
import androidx.compose.ui.semantics.SemanticsActions
import androidx.compose.ui.test.SemanticsMatcher
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.assertIsEnabled
import androidx.compose.ui.test.assertIsNotEnabled
import androidx.compose.ui.test.captureToImage
import androidx.compose.ui.test.hasClickAction
import androidx.compose.ui.test.hasContentDescription
import androidx.compose.ui.test.hasSetTextAction
import androidx.compose.ui.test.hasText
import androidx.compose.ui.test.isToggleable
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onAllNodesWithContentDescription
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performScrollTo
import androidx.compose.ui.test.performSemanticsAction
import androidx.compose.ui.test.performTextInput
import androidx.compose.ui.test.performTextReplacement
import androidx.compose.ui.test.performTouchInput
import androidx.compose.ui.test.swipe
import androidx.lifecycle.ViewModelProvider
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.JpegInfo
import com.example.photoframe.kit.Order
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.SendProblem
import com.example.photoframe.kit.Stage
import com.example.photoframe.ui.pictureOnFrame
import java.io.File
import java.util.SimpleTimeZone
import java.util.TimeZone
import kotlinx.coroutines.runBlocking
import org.junit.After
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith

/** What a person does, from joining to deleting, against the fake frame. */
@RunWith(AndroidJUnit4::class)
class FlowTest {
    @get:Rule val ui = createAndroidComposeRule<MainActivity>()
    private val app get() = phone.applicationContext as PhotoFrameApp
    private val model get() = ViewModelProvider(ui.activity)[AppModel::class.java]
    private val files = mutableListOf<File>()

    @Before fun fresh() {
        FakeFrame.fine()
        forget()
        model.joining.patience = 300 // not 8 seconds in every test
        waitFor("Look for my frame")
    }

    @After fun tidy() {
        forget()
        FakeFrame.fine()
        files.forEach { it.delete() }
    }

    private fun forget() {
        ui.runOnUiThread { model.only() }
        app.list.photos.value.forEach { app.list.remove(it.id) }
        runBlocking { app.link.leave() }
    }

    private fun waitFor(text: String, seconds: Int = 15) {
        ui.waitUntil("\"$text\" on the screen", seconds * 1000L) {
            ui.onAllNodesWithText(text, substring = true).fetchSemanticsNodes().isNotEmpty()
        }
    }

    private fun tap(text: String) {
        val button = hasText(text) and hasClickAction()
        ui.waitUntil("a button \"$text\"", 10_000) { ui.onAllNodes(button).fetchSemanticsNodes().isNotEmpty() }
        ui.onNode(button).performClick()
    }

    /** Typing an address is the last resort, but the only way an emulator has. */
    private fun typeAddress(address: String) {
        tap("Look for my frame")
        waitFor("We can't see your frame yet")
        ui.onNodeWithText("Type an address").performScrollTo().performClick()
        ui.onNodeWithTag("address").performTextInput(address)
        tap("Continue")
    }

    private fun join() {
        typeAddress(FakeFrame.address)
        ui.onNodeWithTag("digits").performTextInput(FakeFrame.code)
        connected()
        pressBack()
        waitFor("Your frame is ready")
    }

    /** The two pages after the digits. */
    private fun connected() {
        waitFor("Which way is your frame turned?")
        waitForPicture("Landscape, chosen")
        tap("Continue")
        waitFor("You're connected to Fake frame")
        ui.onNodeWithText("Choose photos").assertIsDisplayed()
    }

    private fun waitForPicture(about: String) = ui.waitUntil("a picture \"$about\"", 15_000) {
        ui.onAllNodesWithContentDescription(about).fetchSemanticsNodes().isNotEmpty()
    }

    /** Presses a button in Android's own question about the camera. */
    private fun answerAndroid(button: String) {
        val automation = InstrumentationRegistry.getInstrumentation().uiAutomation
        val end = SystemClock.uptimeMillis() + 10_000
        while (SystemClock.uptimeMillis() < end) {
            val found = automation.rootInActiveWindow?.findAccessibilityNodeInfosByViewId("com.android.permissioncontroller:id/$button")?.firstOrNull()
            if (found?.performAction(AccessibilityNodeInfo.ACTION_CLICK) == true) return
            SystemClock.sleep(100)
        }
        error("Android did not ask")
    }

    private fun pressBack() = ui.runOnUiThread { ui.activity.onBackPressedDispatcher.onBackPressed() }

    private fun photo(size: PixelSize, type: Bitmap.CompressFormat = Bitmap.CompressFormat.JPEG) = TestPhoto.file(size, type = type).also { files += it }

    /** What the phone's photo picker would hand over. */
    private fun pick(vararg photos: File) {
        val before = app.list.photos.value.size
        ui.runOnUiThread { model.add(photos.map(Uri::fromFile)) }
        ui.waitUntil("photos copied", 20_000) { model.copying == null && app.list.photos.value.size + model.unreadable == before + photos.size }
        waitFor("Photos to send")
    }

    private val stages get() = app.list.photos.value.map { it.stage }

    private fun waitUntilSent(count: Int) = ui.waitUntil("$count sent", 40_000) { stages == List(count) { Stage.Done } }

    @Test fun joiningExplainsMistakes() {
        typeAddress("192.168.1.999")
        waitFor("That is not an address in your home")
        ui.onNodeWithTag("address").performTextReplacement("8.8.8.8")
        tap("Continue")
        waitFor("That is not an address in your home")
        ui.onNodeWithTag("address").performTextReplacement("http://${FakeFrame.address}/")
        tap("Continue")
        val right = FakeFrame.code
        ui.onNodeWithTag("digits").performTextInput(if (right == "000000") "111111" else "000000")
        waitFor("Those are not the digits on the frame")
        FakeFrame.set("""{"offline":true}""")
        ui.onNodeWithTag("digits").performTextInput(right)
        waitFor("The frame does not answer")
        FakeFrame.set("""{"offline":false}""")
        tap("Try again")
        connected()
    }

    /** One frame needs no choice. With two, the person chooses by name. */
    @Test fun aFoundFrameNeedsNoAddress() {
        Announced("aaaa01", "Living room").use {
            tap("Look for my frame")
            waitFor("Type the 6 digits on your frame", 25)
            ui.onNodeWithText("They are on the screen of “Living room”.").assertIsDisplayed()
            Announced("aaaa02", "Kitchen").use {
                tap("Back")
                waitFor("Choose your frame")
                ui.waitUntil("both frames", 25_000) { listOf("Kitchen", "Living room").all { ui.onAllNodesWithText(it).fetchSemanticsNodes().size == 1 } }
                tap("Kitchen")
                waitFor("They are on the screen of “Kitchen”.")
            }
        }
    }

    /** What happens after the camera has read something. The camera itself sees nothing here that matters. */
    @Test fun scanning() {
        tap("Look for my frame")
        tap("Scan the code on the frame")
        if (phone.checkSelfPermission(Manifest.permission.CAMERA) != PackageManager.PERMISSION_GRANTED) { // only after a fresh install
            waitFor("The camera is used only to scan the code on your frame.")
            tap("Use the camera")
            answerAndroid("permission_deny_button")
            waitFor("It also works without the camera.")
            tap("Scan the code on the frame")
            waitFor("The camera is used only to scan the code on your frame.")
            tap("Use the camera")
            answerAndroid("permission_allow_foreground_only_button")
        }
        waitFor("Point your phone at the square code")
        fun see(text: String) = ui.runOnUiThread { model.joining.saw(text) }
        val right = FakeFrame.code
        see("http://example.com/#c=$right")
        waitFor("That is not the code on the frame.")
        see("http://${FakeFrame.address}/#c=${if (right == "000000") "111111" else "000000"}")
        waitFor("The frame shows a new code now. Scan it again.")
        FakeFrame.set("""{"offline":true}""")
        see("http://${FakeFrame.address}/#c=$right")
        waitFor("The frame does not answer")
        FakeFrame.set("""{"offline":false}""")
        see("http://${FakeFrame.address}/#c=$right")
        waitFor("The frame does not answer") // the same code is not tried over and over
        tap("Try again")
        see("http://${FakeFrame.address}/#c=$right")
        connected()
    }

    /** ED8 and AP6: several photos at once, without opening the editor. */
    @Test fun sendManyWithoutEditing() {
        join()
        val before = FakeFrame.photos.size
        val broken = File(phone.cacheDir, "broken").apply { writeText("no photo") }.also { files += it }
        pick(photo(PixelSize(4032, 3024)), photo(PixelSize(3024, 4032)), broken, photo(PixelSize(2000, 1250), Bitmap.CompressFormat.PNG))
        waitFor("One photo could not be read, so it is not here.")
        assertEquals(listOf(CropShape.Fill, CropShape.Whole, CropShape.Fill), app.list.photos.value.map { it.recipe.shape })
        FakeFrame.set("""{"dropNext":1}""")
        tap("Send 3 photos")
        waitUntilSent(3)
        assertEquals(before + 3, FakeFrame.photos.size)
        tap("Done")
        waitFor("Your frame is ready")
        assertTrue(app.list.photos.value.isEmpty())
    }

    /** ED1 and Q11: the preview on this screen, next to what the frame really got. */
    @Test fun theFrameShowsWhatTheEditorShowed() {
        join()
        pick(photo(PixelSize(4000, 2600)))
        ui.onNodeWithContentDescription("Change photo 1").performClick()
        ui.waitUntil(10_000) { model.editor != null }
        ui.onNodeWithText("Undo").assertIsNotEnabled()

        // Zoom, drag, turn round twice and straighten, as a person would.
        val slider = { name: String -> ui.onNode(hasContentDescription(name) and SemanticsMatcher.keyIsDefined(SemanticsActions.SetProgress)) }
        slider("Zoom").performSemanticsAction(SemanticsActions.SetProgress) { it(0.15f) }
        ui.onNodeWithTag("preview").performTouchInput { swipe(center, center + Offset(40f, -25f), 200) }
        tap("Turn")
        repeat(2) { ui.onNodeWithContentDescription("Turn a quarter to the right").performClick() }
        slider("Straighten").performSemanticsAction(SemanticsActions.SetProgress) { it(4f) }
        ui.runOnUiThread { model.editor!!.keep() } // what lifting the finger does
        ui.onNodeWithText("Undo").assertIsEnabled()
        ui.waitForIdle()

        val editor = model.editor!!
        val recipe = editor.recipe
        assertEquals(2, recipe.turns)
        assertEquals(4.0, recipe.tilt, 0.0)
        assertNotEquals(app.list.photos.value[0].suggested.box, recipe.box)
        val seen = ui.onNodeWithTag("preview").captureToImage().asAndroidBitmap().copy(Bitmap.Config.ARGB_8888, false)
        val colours = TestPhoto.dots.map { it.colour }
        val onPhone = Pixels(seen).dots(colours)
        tap("Done")
        tap("Send")
        waitUntilSent(1)

        val got = File(phone.cacheDir, "got.jpg").also { files += it }
        FakeFrame.photo(FakeFrame.photos.first(), got)
        val onFrame = showOnFrame(decode(got), PixelSize(1280, 800)).dots(colours)
        val at = pictureOnFrame(Size(seen.width.toFloat(), seen.height.toFloat()), editor.photo.size, recipe, editor.screen)
        val place = com.example.photoframe.kit.Geometry.place(JpegInfo.read(got.readBytes())!!.size, PixelSize(1280, 800))
        var compared = 0
        for ((k, p) in onPhone) {
            val f = onFrame[k] ?: continue
            val x = place.left + (p.x - at.left) / at.width * place.width
            val y = place.top + (p.y - at.top) / at.height * place.height
            // A dot cut off by the mat has its middle somewhere else. The mat hides 6 pixels.
            if (f.x < 60 || f.y < 60 || f.x > 1220 || f.y > 740) continue
            assertEquals("dot $k, from the left", f.x, x, 2.0)
            assertEquals("dot $k, from the top", f.y, y, 2.0)
            compared++
        }
        assertTrue("only $compared dots compared", compared >= 2)
    }

    /** ED2 to ED7. */
    @Test fun editUndoAndStartAgain() {
        join()
        val original = photo(PixelSize(4032, 3024))
        val bytes = original.readBytes()
        pick(original)
        ui.onNodeWithContentDescription("Change photo 1").performClick()
        ui.waitUntil(10_000) { model.editor != null }
        val editor = model.editor!!
        val start = editor.recipe
        tap("Portrait")
        assertEquals(FrameWay.Portrait, editor.recipe.way)
        ui.onNodeWithText("Your frame is turned to landscape. This picture will have black at the sides there.").assertIsDisplayed()
        tap("My own crop")
        ui.onNodeWithTag("crop box").performTouchInput { swipe(Offset(width - 20f, height / 2f), center, 300) }
        ui.waitForIdle()
        assertEquals(CropShape.Free, editor.recipe.shape)
        tap("Whole photo")
        tap("Light")
        ui.onNode(hasContentDescription("Colour") and SemanticsMatcher.keyIsDefined(SemanticsActions.SetProgress))
            .performSemanticsAction(SemanticsActions.SetProgress) { it(-100f) }
        ui.runOnUiThread { editor.keep() }
        assertEquals(-100.0, editor.recipe.light.colour, 0.0)
        tap("Undo")
        assertEquals(0.0, editor.recipe.light.colour, 0.0)
        tap("Undo")
        assertEquals(CropShape.Free, editor.recipe.shape)
        tap("Start again")
        assertEquals(start, editor.recipe)
        tap("Undo")
        assertEquals(CropShape.Free, editor.recipe.shape)

        // Back asks first, and leaving keeps nothing.
        pressBack()
        waitFor("Your changes to this photo will be lost.")
        tap("Leave")
        waitFor("Photos to send")
        assertEquals(start, app.list.photos.value[0].recipe)
        assertArrayEquals("the original is never touched", bytes, original.readBytes())
    }

    /** AP4 and AP6: full size, away from home, and back. */
    @Test fun fullSizeWaitsForHome() {
        join()
        pick(photo(PixelSize(4032, 3024)))
        ui.onNodeWithTag("full size").performClick()
        FakeFrame.set("""{"offline":true}""")
        waitFor("They wait until your frame is in reach.", 20)
        ui.onNodeWithTag("full size").assertDoesNotExist()
        tap("Send")
        waitFor("The photos wait here", 20)
        assertEquals(listOf(Stage.Waiting), stages)
        FakeFrame.set("""{"offline":false}""")
        waitUntilSent(1)
        val got = File(phone.cacheDir, "got.jpg").also { files += it }
        FakeFrame.photo(FakeFrame.photos.first(), got)
        assertEquals(PixelSize(4032, 2520), JpegInfo.read(got.readBytes())!!.size)
    }

    @Test fun aFullCardAndAForgottenPhone() {
        join()
        FakeFrame.set("""{"freeBytes":1000}""")
        pick(photo(PixelSize(2000, 1500)))
        tap("Send")
        waitFor("The card in the frame is full")
        assertEquals(SendProblem.CardFull, app.list.photos.value[0].problem)
        FakeFrame.set("""{"freeBytes":null,"forgetPhones":true}""")
        tap("Try again")
        waitFor("Your frame does not know this phone any more", 20)
        tap("Join again")
        typeAddress(FakeFrame.address)
        ui.onNodeWithTag("digits").performTextInput(FakeFrame.code)
        waitUntilSent(1)
        waitFor("On the frame")
    }

    /** SH7: landscape or portrait, chosen in the app. */
    @Test fun turningTheFrame() {
        join()
        pick(photo(PixelSize(3000, 2000)), photo(PixelSize(3000, 2000)))
        val (plain, edited) = app.list.photos.value
        app.list.edit(edited.id, edited.recipe.copy(tilt = 3.0))
        ui.runOnUiThread { model.only(Place.Frame) }
        waitForPicture("Landscape, chosen")
        val before = FakeFrame.changes
        try {
            ui.onNodeWithContentDescription("Landscape, chosen").performClick() // nothing to do
            ui.onNodeWithContentDescription("Portrait").performClick()
            waitFor("Now turn your frame upright, with the cable at the bottom.")
            ui.onNodeWithContentDescription("Portrait, chosen").assertIsDisplayed()
            assertEquals("portrait", FakeFrame.hangs)
            assertEquals("only one change was sent", before + 1, FakeFrame.changes)
            ui.waitUntil("a new suggestion", 5_000) { app.list[plain.id]!!.recipe.way == FrameWay.Portrait }
            assertEquals("an edited photo stays as it is", FrameWay.Landscape, app.list[edited.id]!!.recipe.way)

            FakeFrame.set("""{"offline":true}""")
            ui.onNodeWithContentDescription("Landscape").performClick()
            waitFor("did not answer") // and soon after that the frame is out of reach
            assertEquals(FrameWay.Portrait, app.link.state.value.hangs)
            FakeFrame.set("""{"offline":false}""")
            waitForPicture("Portrait, chosen")
            ui.onNodeWithContentDescription("Landscape").performClick()
            waitFor("Now turn your frame onto its long side.")
            assertEquals("landscape", FakeFrame.hangs)
        } finally {
            FakeFrame.fine()
            runBlocking { app.link.turn(FrameWay.Landscape) }
        }
    }

    /** AP5: look, delete, and change settings. */
    @Test fun photosAndSettingsOfTheFrame() {
        join()
        pick(photo(PixelSize(1600, 1000)))
        tap("Send")
        waitUntilSent(1)
        tap("Done")
        val before = FakeFrame.photos
        tap("Photos on the frame")
        waitFor("free on the card")
        ui.waitUntil(10_000) { model.library.loaded }
        ui.onNodeWithContentDescription("Photo 1").performClick()
        tap("Delete from the frame")
        waitFor("This cannot be undone")
        tap("Keep it")
        assertEquals(before, FakeFrame.photos)
        tap("Delete from the frame")
        tap("Delete")
        ui.waitUntil("deleted", 10_000) { FakeFrame.photos == before.drop(1) }

        tap("Settings")
        waitFor("Name of the frame")
        ui.onNode(hasSetTextAction()).performTextReplacement("Kitchen")
        ui.waitUntil("the new name", 10_000) { app.link.state.value.joined?.name == "Kitchen" }
        ui.onNode(hasSetTextAction()).performTextReplacement("Fake frame")
        ui.waitUntil(10_000) { app.link.state.value.joined?.name == "Fake frame" }

        // A change right before leaving the screen is not lost.
        ui.onNode(hasText("In order") and hasClickAction()).performScrollTo().performClick()
        tap("Back")
        ui.waitUntil("saved after leaving", 10_000) { runBlocking { app.link.api!!.settings() }.slideshow?.order == Order.InOrder }
        tap("Settings")
        waitFor("Name of the frame")
        ui.onNode(hasText("Shuffled") and hasClickAction()).performScrollTo().performClick()
        ui.waitUntil(10_000) { runBlocking { app.link.api!!.settings() }.slideshow?.order == Order.Shuffled }

        // A time zone the frame has never heard of: the hours are saved, and the person is told.
        val zone = TimeZone.getDefault()
        val old = runBlocking { app.link.api!!.settings() }
        try {
            TimeZone.setDefault(SimpleTimeZone(0, "Nowhere/Land"))
            ui.onNode(isToggleable()).performScrollTo().performClick()
            waitFor("The frame does not know your phone's time zone")
        } finally {
            TimeZone.setDefault(zone)
        }
        val kept = runBlocking { app.link.api!!.settings() }
        assertEquals(old.schedule?.enabled != true, kept.schedule?.enabled)
        assertEquals(old.timeZone, kept.timeZone)

        ui.onNodeWithText("Disconnect this phone").performScrollTo().performClick()
        tap("Disconnect")
        waitFor("Find your photo frame")
        join()
        ui.onNodeWithText("Choose photos").assertIsDisplayed() // the start screen, not where we left
    }
}
