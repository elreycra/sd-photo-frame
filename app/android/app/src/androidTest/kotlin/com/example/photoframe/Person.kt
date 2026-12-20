package com.example.photoframe

import android.graphics.Bitmap
import android.net.Uri
import android.os.SystemClock
import android.view.accessibility.AccessibilityNodeInfo
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.hasClickAction
import androidx.compose.ui.test.hasText
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onAllNodesWithContentDescription
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performScrollTo
import androidx.compose.ui.test.performTextInput
import androidx.lifecycle.ViewModelProvider
import androidx.test.platform.app.InstrumentationRegistry
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Stage
import java.io.File
import kotlinx.coroutines.runBlocking
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Before
import org.junit.Rule

/** What the tests of the screens share: a person with a phone, and the fake frame. */
abstract class Person {
    @get:Rule val ui = createAndroidComposeRule<MainActivity>()
    protected val app get() = phone.applicationContext as PhotoFrameApp
    protected val model get() = ViewModelProvider(ui.activity)[AppModel::class.java]
    protected val files = mutableListOf<File>()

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
        assertEquals("mistakes that a real frame or mailbox would not notice", emptyList<String>(), FakeFrame.problems)
    }

    protected fun forget() {
        ui.runOnUiThread { model.only() }
        app.list.photos.value.forEach { app.list.remove(it.id) }
        runBlocking { app.link.leave() }
    }

    protected fun waitFor(text: String, seconds: Int = 15) {
        ui.waitUntil("\"$text\" on the screen", seconds * 1000L) {
            ui.onAllNodesWithText(text, substring = true).fetchSemanticsNodes().isNotEmpty()
        }
    }

    protected fun tap(text: String) {
        val button = hasText(text) and hasClickAction()
        ui.waitUntil("a button \"$text\"", 10_000) { ui.onAllNodes(button).fetchSemanticsNodes().isNotEmpty() }
        ui.onNode(button).performClick()
    }

    /** Typing an address is the last resort, but the only way an emulator has. */
    protected fun typeAddress(address: String) {
        tap("Look for my frame")
        waitFor("We can't see your frame yet")
        ui.onNodeWithText("Type an address").performScrollTo().performClick()
        ui.onNodeWithTag("address").performTextInput(address)
        tap("Continue")
    }

    protected fun join() {
        typeAddress(FakeFrame.address)
        ui.onNodeWithTag("digits").performTextInput(FakeFrame.code)
        connected()
        pressBack()
        waitFor("Your frame is ready")
    }

    /** The two pages after the digits. */
    protected fun connected() {
        waitFor("Which way is your frame turned?")
        waitForPicture("Landscape, chosen")
        tap("Continue")
        waitFor("You're connected to Fake frame")
        ui.onNodeWithText("Choose photos").assertIsDisplayed()
    }

    protected fun waitForPicture(about: String) = ui.waitUntil("a picture \"$about\"", 15_000) {
        ui.onAllNodesWithContentDescription(about).fetchSemanticsNodes().isNotEmpty()
    }

    /** Presses a button in Android's own question about the camera. */
    protected fun answerAndroid(button: String) {
        val automation = InstrumentationRegistry.getInstrumentation().uiAutomation
        val end = SystemClock.uptimeMillis() + 10_000
        while (SystemClock.uptimeMillis() < end) {
            val found = automation.rootInActiveWindow?.findAccessibilityNodeInfosByViewId("com.android.permissioncontroller:id/$button")?.firstOrNull()
            if (found?.performAction(AccessibilityNodeInfo.ACTION_CLICK) == true) return
            SystemClock.sleep(100)
        }
        error("Android did not ask")
    }

    protected fun pressBack() = ui.runOnUiThread { ui.activity.onBackPressedDispatcher.onBackPressed() }

    protected fun photo(size: PixelSize, type: Bitmap.CompressFormat = Bitmap.CompressFormat.JPEG) = TestPhoto.file(size, type = type).also { files += it }

    /** What the phone's photo picker would hand over. */
    protected fun pick(vararg photos: File) {
        val before = app.list.photos.value.size
        ui.runOnUiThread { model.add(photos.map(Uri::fromFile)) }
        ui.waitUntil("photos copied", 20_000) { model.copying == null && app.list.photos.value.size + model.unreadable == before + photos.size }
        waitFor("Photos to send")
    }

    protected val stages get() = app.list.photos.value.map { it.stage }

    protected fun waitUntilSent(count: Int) = ui.waitUntil("$count sent", 40_000) { stages == List(count) { Stage.Done } }

    protected fun androidx.compose.ui.test.junit4.ComposeTestRule.onAllNodesWithButton(text: String) = onAllNodes(hasText(text) and hasClickAction())
}
