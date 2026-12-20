package com.example.photoframe

import android.accessibilityservice.AccessibilityService
import android.app.NotificationManager
import android.content.ContentValues
import android.content.Intent
import android.net.Uri
import android.os.SystemClock
import android.provider.MediaStore
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performTextInput
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Stage
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

/** The Share button of other apps (AP7), and sending after the person has left the app (AP8). */
@RunWith(AndroidJUnit4::class)
class ShareTest : Person() {
    private val inLibrary = mutableListOf<Uri>()

    /** Puts a picture into the library of this emulator. Only these are taken out again. */
    private fun inLibrary(bytes: ByteArray): Uri {
        val resolver = phone.contentResolver
        val row = ContentValues().apply {
            put(MediaStore.Images.Media.DISPLAY_NAME, "photoframe-test-${SystemClock.uptimeMillis()}-${inLibrary.size}.jpg")
            put(MediaStore.Images.Media.MIME_TYPE, "image/jpeg")
        }
        val uri = resolver.insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, row)!!
        inLibrary += uri
        resolver.openOutputStream(uri)!!.use { it.write(bytes) }
        return uri
    }

    @After fun takeOut() = inLibrary.forEach { phone.contentResolver.delete(it, null, null) }

    private fun share(vararg pictures: Uri) {
        val intent = if (pictures.size == 1) {
            Intent(Intent.ACTION_SEND).putExtra(Intent.EXTRA_STREAM, pictures[0])
        } else {
            Intent(Intent.ACTION_SEND_MULTIPLE).putParcelableArrayListExtra(Intent.EXTRA_STREAM, ArrayList(pictures.toList()))
        }
        phone.startActivity(intent.setType("image/*").setPackage(phone.packageName).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }

    @Test fun sharedPhotosWaitForAFrame() {
        val good = List(2) { inLibrary(photo(PixelSize(2000, 1500)).readBytes()) }
        share(good[0], inLibrary("not a photo".toByteArray()), good[1], Uri.fromFile(photo(PixelSize(1000, 800))))
        waitFor("2 photos are ready. Connect to your frame first, then you can send them.", 20)
        typeAddress(FakeFrame.address)
        ui.onNodeWithTag("digits").performTextInput(FakeFrame.code)
        connected()
        tap("Photos to send (2)")
        waitFor("One photo could not be read, so it is not here.")
        assertTrue("nothing goes out before Send", stages.all { it == Stage.Choosing })

        share(good[0])
        waitFor("Send 3 photos")
        tap("Send 3 photos")
        waitUntilSent(3)
    }

    @Test fun sendingGoesOnAfterLeaving() {
        join()
        val before = FakeFrame.photos.size
        FakeFrame.set("""{"bytesPerSecond":250000}""")
        pick(photo(PixelSize(4032, 3024)), photo(PixelSize(3024, 4032)))
        tap("Send 2 photos")
        waitFor("You can use other apps while your photos are sent.")
        ui.onNodeWithText("You can use other apps while your photos are sent.").assertIsDisplayed()
        InstrumentationRegistry.getInstrumentation().uiAutomation.performGlobalAction(AccessibilityService.GLOBAL_ACTION_HOME)
        val manager = phone.getSystemService(NotificationManager::class.java)
        fun notes() = manager.activeNotifications.map { it.notification.extras.getString("android.title") }
        until("the note") { notes().any { it == "Sending 1 of 2 photos" || it == "Sending 2 of 2 photos" } }
        FakeFrame.set("""{"bytesPerSecond":null}""")
        until("both on the frame") { FakeFrame.photos.size == before + 2 }
        until("the note is gone") { notes().isEmpty() }
        assertEquals(List(2) { Stage.Done }, stages)
    }

    /** Without the screens, which rest while the app is in the background. */
    private fun until(what: String, test: () -> Boolean) {
        val end = SystemClock.uptimeMillis() + 30_000
        while (!test()) {
            check(SystemClock.uptimeMillis() < end) { "Not in time: $what" }
            SystemClock.sleep(100)
        }
    }
}
