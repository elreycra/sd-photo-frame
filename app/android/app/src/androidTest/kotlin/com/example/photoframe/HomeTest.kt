package com.example.photoframe

import android.os.Build
import android.security.NetworkSecurityPolicy
import androidx.test.ext.junit.runners.AndroidJUnit4
import com.example.photoframe.home.FoundFrame
import com.example.photoframe.home.FrameFinder
import com.example.photoframe.home.SafeBox
import com.example.photoframe.home.whereIs
import com.example.photoframe.kit.FrameAddress
import java.io.File
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class HomeTest {
    @Test fun findsAFrameByItself() = runBlocking {
        val scope = CoroutineScope(Dispatchers.Default)
        val finder = FrameFinder(phone, scope)
        Announced("f3a9c1", "Living room").use {
            try {
                finder.start()
                val found = withTimeout(20_000) { finder.found.first { l -> l.any { it.id == "f3a9c1" } } }.first { it.id == "f3a9c1" }
                assertEquals("Living room", found.name)
                assertEquals(8099, found.address.port)
                assertTrue(found.address.host, found.address.host.isNotEmpty())
                if (Build.VERSION.SDK_INT >= 36) assertTrue("${found.host}", found.host!!.matches(Regex("[^.]+\\.local")))
            } finally {
                finder.stop()
                scope.cancel()
            }
        }
    }

    /** A scanned name is looked up with what the search found, because not every phone knows such names. */
    @Test fun whereAScannedFrameIs() {
        val living = FoundFrame("1", "Living room", FrameAddress("192.168.1.20"), "photoframe.local")
        val kitchen = FoundFrame("2", "Kitchen", FrameAddress("192.168.1.21", 81), "photoframe-2.local")
        val unnamed = FoundFrame("3", "Hall", FrameAddress("192.168.1.22")) // what Android 15 and older tell
        val name = FrameAddress("photoframe.local")
        fun where(wanted: FrameAddress, vararg found: FoundFrame, known: Boolean = false) = whereIs(wanted, found.toList()) { known }
        assertEquals(living.address, where(name, kitchen, living))
        assertEquals(kitchen.address, where(FrameAddress("photoframe-2.local"), kitchen, living))
        assertEquals(unnamed.address, where(name, unnamed))
        assertEquals("the phone knows best", name, where(name, unnamed, known = true))
        assertEquals("not a guess between two", name, where(name, unnamed, unnamed.copy(id = "4")))
        assertEquals("not another frame", name, where(name, kitchen))
        assertEquals(FrameAddress("10.0.0.5"), where(FrameAddress("10.0.0.5"), living))
    }

    @Test fun theTokenIsNotReadableInTheFiles() {
        val box = SafeBox(phone, "token")
        box.save("frame1", "very-secret-token")
        assertEquals("very-secret-token", SafeBox(phone, "token").read("frame1"))
        assertNull(box.read("frame2"))
        val files = File(phone.dataDir, "shared_prefs").listFiles()!!
        assertTrue(files.any { it.name == "token.xml" })
        assertTrue(files.none { it.readText().contains("very-secret-token") })
        box.clear()
        assertNull(box.read("frame1"))
    }

    @Test fun plainHttpOnlyForTheFrame() {
        val policy = NetworkSecurityPolicy.getInstance()
        assertTrue(policy.isCleartextTrafficPermitted("photoframe.local"))
        for (other in listOf("example.com", "192.168.1.1", "other.local", "photoframe.local.example.com")) {
            assertFalse(other, policy.isCleartextTrafficPermitted(other))
        }
        assertEquals("[fe80::1]:81", FrameAddress("fe80::1", 81).toString())
    }
}
