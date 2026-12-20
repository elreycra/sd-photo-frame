package com.example.photoframe

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.net.Uri
import androidx.compose.ui.graphics.asAndroidBitmap
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.captureToImage
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performScrollTo
import androidx.compose.ui.test.performTextReplacement
import androidx.test.ext.junit.runners.AndroidJUnit4
import com.example.photoframe.kit.CodeReader
import com.example.photoframe.kit.FrameAddress
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.HomeApi
import com.example.photoframe.kit.Invite
import com.example.photoframe.kit.JpegInfo
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Stage
import java.io.File
import kotlinx.coroutines.runBlocking
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

/** Sending from away: the owner sets it up, family joins with an invite, and the frame collects. */
@RunWith(AndroidJUnit4::class)
class AwayTest : Person() {
    /** The owner's phone, when the app under test is somebody else's. */
    private var owner: HomeApi? = null

    /** A mailbox set up by the owner. Gives the link to share. */
    private fun invite(): String = runBlocking {
        val at = FrameAddress.parse(FakeFrame.address)!!
        val api = HomeApi(HomeApi.client(), at, HomeApi(HomeApi.client(), at).pair(FakeFrame.code, "Owner").token)
        owner = api
        api.setUpMailbox(FakeFrame.mailbox, FakeFrame.PASSWORD).invite!!
    }

    /** Each test gets a box of its own. */
    @After fun turnOff() = runBlocking {
        FakeFrame.fine()
        val api = owner ?: app.link.api
        if (api != null) runCatching { api.turnOffMailbox() }
        Unit
    }

    private fun copy(text: String) = ui.runOnUiThread {
        phone.getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("", text))
    }

    private fun joinWith(link: String) {
        tap("I have an invite")
        copy(link)
        tap("Paste the link")
        waitFor("Send photos to this frame?")
        tap("Yes, connect")
        waitFor("You're connected.")
        ui.onNodeWithText("Photos you send go to the frame by themselves.").assertIsDisplayed()
    }

    private fun send(vararg photos: File) {
        pick(*photos)
        tap(if (photos.size == 1) "Send" else "Send ${photos.size} photos")
    }

    /** The owner, from nothing to a photo sent from away and one sent at home again. */
    @Test fun theOwnerSetsItUp() {
        join()
        tap("Photos on the frame")
        tap("Sending from away")
        waitFor("Family can send photos from anywhere.")
        tap("Connect my mailbox")
        fun form(address: String, password: String) {
            ui.onNodeWithTag("mailbox address").performTextReplacement(address)
            ui.onNodeWithTag("mailbox password").performTextReplacement(password)
            ui.onNodeWithText("Connect").performScrollTo().performClick()
        }
        form("photo-mailbox", FakeFrame.PASSWORD)
        waitFor("That does not look like a mailbox address.")
        form(FakeFrame.mailbox, "too short")
        waitFor("The password has at least 16 characters.")
        form(FakeFrame.mailbox, "not the right password")
        waitFor("The mailbox says that this is not its password.")
        FakeFrame.away("""{"offline":true}""")
        form(FakeFrame.mailbox, FakeFrame.PASSWORD)
        waitFor("The mailbox did not answer.", 30)
        FakeFrame.away("""{"offline":false}""")
        form(" ${FakeFrame.mailbox}/ ", "${FakeFrame.PASSWORD}\n")
        waitFor("Sending from away is on.", 30)
        ui.waitUntil("how it is", 10_000) { ui.onAllNodesWithText("On.", substring = true).fetchSemanticsNodes().isNotEmpty() }

        // The code on the screen is the invite, read back with the app's own scanner.
        if (!model.away.toldAboutInvite) {
            tap("Show a code to scan")
            waitFor("Anyone with this invite can send photos to your frame.")
            tap("Continue")
        } else {
            tap("Show a code to scan")
        }
        waitForPicture("The invite as a code to scan")
        val seen = ui.onNodeWithContentDescription("The invite as a code to scan").captureToImage().asAndroidBitmap()
        val light = ByteArray(seen.width * seen.height)
        val software = seen.copy(android.graphics.Bitmap.Config.ARGB_8888, false)
        for (y in 0 until seen.height) for (x in 0 until seen.width) light[y * seen.width + x] = (software.getPixel(x, y) and 0xFF).toByte()
        val first = app.link.state.value.held!!.invite
        assertEquals(first, Invite.read(CodeReader().read(light, seen.width, seen.width, seen.height)!!, trial = true))
        tap("Close")

        // IN8: a new invite, and this phone goes on with it.
        ui.onNodeWithText("Make a new invite").performScrollTo().performClick()
        waitFor("every phone has to join again")
        ui.onNodeWithText("Cancel").performClick()
        assertEquals(first, app.link.state.value.held!!.invite)
        FakeFrame.away("""{"offline":true}""")
        newInvite()
        waitFor("Nothing has changed.", 30)
        FakeFrame.away("""{"offline":false}""")
        newInvite()
        waitFor("The new invite is ready.", 30)
        val second = app.link.state.value.held!!.invite
        assertTrue(second.sameBox(first))
        assertNotEquals(first.token, second.token)

        // AP2: the same button, away and at home.
        val before = FakeFrame.photos.size
        ui.runOnUiThread { model.only() }
        FakeFrame.set("""{"offline":true}""")
        waitFor("You can send photos from here", 20)
        send(photo(PixelSize(4032, 3024)))
        waitFor("On its way", 30)
        waitFor("The frame collects these by itself")
        assertEquals(1, FakeFrame.inMailbox)
        FakeFrame.set("""{"offline":false}""")
        assertEquals(1, FakeFrame.collect())
        assertEquals(before + 1, FakeFrame.photos.size)
        val got = File(phone.cacheDir, "got.jpg").also { files += it }
        FakeFrame.photo(FakeFrame.photos.first(), got)
        assertEquals(PixelSize(2560, 1600), JpegInfo.read(got.readBytes())!!.size)
        ui.waitUntil("home again", 20_000) { app.link.state.value.atHome }
        send(photo(PixelSize(2000, 1250)))
        waitFor("On the frame", 30)
        assertEquals("straight to the frame", 0, FakeFrame.inMailbox)
        assertEquals(before + 2, FakeFrame.photos.size)

        ui.runOnUiThread { model.only(Place.Away) }
        waitFor("On. Last checked")
        ui.onNodeWithText("Turn off").performScrollTo().performClick()
        waitFor("Nobody can send from away any more.")
        ui.onAllNodesWithButton("Turn off").let { it[it.fetchSemanticsNodes().lastIndex] }.performClick()
        waitFor("Sending from away is off.", 30)
        assertNull(app.link.state.value.held)
    }

    private fun newInvite() {
        ui.onNodeWithText("Make a new invite").performScrollTo().performClick()
        waitFor("every phone has to join again")
        ui.onAllNodesWithButton("Make a new invite").let { it[it.fetchSemanticsNodes().lastIndex] }.performClick()
    }

    /** IN6: no account, only the invite. And what happens when the owner makes a new one. */
    @Test fun familyJoinsWithAnInvite() {
        val link = invite()
        tap("I have an invite")
        copy("See you on Sunday!")
        tap("Paste the link")
        waitFor("There is no invite in what you copied.")
        copy("With this you can send photos to our picture frame. Open this link: $link")
        tap("Paste the link")
        waitFor("Send photos to this frame?")
        ui.onNodeWithText(FakeFrame.mailbox.substringAfter("://")).assertIsDisplayed()
        assertFalse("nothing happens before the person has agreed", app.link.state.value.connected)
        tap("No")
        waitFor("I have an invite")
        tap("Paste the link")
        tap("Yes, connect")
        waitFor("You're connected.")

        val before = FakeFrame.photos.size
        send(photo(PixelSize(4032, 3024)), photo(PixelSize(3024, 4032)))
        ui.waitUntil("sent", 40_000) { stages == List(2) { Stage.Done } }
        assertTrue(app.list.photos.value.all { it.onItsWay })
        assertEquals(2, FakeFrame.collect())
        assertEquals(before + 2, FakeFrame.photos.size)
        tap("Done")

        // The owner blocks old invites.
        val new = runBlocking {
            val old = owner!!
            owner = HomeApi(HomeApi.client(), old.address, old.resetInvite())
            owner!!.mailbox().invite!!
        }
        send(photo(PixelSize(2000, 1250)))
        waitFor("This invite does not work any more.", 40)
        assertEquals(listOf(Stage.Waiting), stages)
        tap("I have a new invite")
        copy(new)
        tap("Paste the link")
        waitFor("Your invite is up to date.")
        tap("OK")
        waitUntilSent(1)
        assertEquals("the frame can open it", 1, FakeFrame.collect())
        assertEquals(before + 3, FakeFrame.photos.size)

        ui.runOnUiThread { model.only(Place.Frame) }
        waitFor("This phone can send photos to the frame.")
        app.list.clearDone()
        tap("Leave this frame")
        waitFor("This phone forgets the invite.")
        tap("Leave")
        waitFor("Find your photo frame")
        assertNull(app.link.state.value.held)
    }

    /** A lost answer, the Wi-Fi of a hotel, and a full box. */
    @Test fun troubleAway() {
        joinWith(invite())
        val before = FakeFrame.photos.size
        FakeFrame.away("""{"loseAnswer":1}""")
        send(photo(PixelSize(2000, 1250)))
        waitUntilSent(1)
        assertEquals(2, FakeFrame.inMailbox)
        FakeFrame.collect()
        assertEquals("kept once", before + 1, FakeFrame.photos.size)
        tap("Done")

        FakeFrame.away("""{"wifiLogin":true}""")
        send(photo(PixelSize(2000, 1250)))
        waitFor("Waiting for the internet", 20)
        FakeFrame.away("""{"wifiLogin":false}""")
        waitUntilSent(1)
        tap("Done")

        FakeFrame.away("""{"full":true}""")
        send(photo(PixelSize(2000, 1250)))
        waitFor("The mailbox is full. We try again every 10 minutes.", 20)
        assertEquals(listOf(Stage.Waiting), stages)
    }

    /** AP4: never quietly shrunk, and smaller only when asked. */
    @Test fun fullSizeWhileAway() {
        join()
        runBlocking { app.link.setUpMailbox(FakeFrame.mailbox, FakeFrame.PASSWORD) }
        pick(photo(PixelSize(4032, 3024)))
        ui.onNodeWithTag("full size").performClick()
        FakeFrame.set("""{"offline":true}""")
        waitFor("They wait until your frame is in reach.", 20)
        tap("Send")
        waitFor("Waiting until you are home, because it keeps its full size", 20)
        assertEquals(0, FakeFrame.inMailbox)
        tap("Send a smaller one now")
        waitFor("On its way", 30)
        assertEquals(1, FakeFrame.inMailbox)
        FakeFrame.set("""{"offline":false}""")
        FakeFrame.collect()
        val got = File(phone.cacheDir, "got.jpg").also { files += it }
        FakeFrame.photo(FakeFrame.photos.first(), got)
        assertEquals(PixelSize(2560, 1600), JpegInfo.read(got.readBytes())!!.size)
    }

    private fun open(link: String) =
        phone.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(link)).setPackage(phone.packageName).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))

    /** Any web page can open such a link. And photos must never go to another frame than the one they were chosen for. */
    @Test fun openedLinksAlwaysAsk() {
        val link = invite()
        val portrait = link.replace("1280x800", "800x1280")
        open("photoframe://join#u=" + Uri.encode(FakeFrame.mailbox) + "&" + portrait.substringAfter("#"))
        waitFor("Send photos to this frame?")
        tap("Yes, connect")
        waitFor("You're connected.")
        assertEquals(FrameWay.Portrait, app.link.state.value.hangs)
        assertNull("the link is forgotten", ui.activity.intent.data)

        val other = "photoframe://join#u=mail.example.com&b=${"x".repeat(22)}&t=${"y".repeat(22)}&k=${"z".repeat(42)}w"
        open(other)
        waitFor("This phone sends to the frame. Send to the other frame instead?")
        tap("Keep this one")
        FakeFrame.away("""{"offline":true}""")
        ui.runOnUiThread { model.only() }
        send(photo(PixelSize(2000, 1250)))
        waitFor("Waiting for the internet", 20)
        open(other)
        waitFor("1 photo is still waiting for the frame. Send it or take it off the list first.")
        tap("See these photos")
        FakeFrame.away("""{"offline":false}""")
        waitUntilSent(1)
        tap("Done")
        open(other)
        tap("Use the other frame")
        waitFor("You're connected.")
        assertEquals("https://mail.example.com", app.link.state.value.held!!.invite.mailbox)
        open("photoframe://join#nothing")
        waitFor("That is not an invite for a photo frame.")
        tap("OK")
    }

    /** An invited phone joins at home later and can do both. The scanner takes either code. */
    @Test fun invitedFirstAndAtHomeLater() {
        val link = invite()
        ui.runOnUiThread { model.joining.saw(link) }
        tap("Yes, connect")
        waitFor("You're connected.")
        ui.runOnUiThread { model.only(Place.Frame) }
        tap("Join at home")
        typeAddress(FakeFrame.address)
        ui.onNodeWithTag("digits").performTextReplacement(FakeFrame.code)
        connected()
        val state = app.link.state.value
        assertTrue(state.joined != null && state.held!!.fromFrame)
        assertEquals(Invite.read(link, trial = true), state.held!!.invite)
    }
}
