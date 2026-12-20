package com.example.photoframe

import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.security.NetworkSecurityPolicy
import androidx.test.ext.junit.runners.AndroidJUnit4
import com.example.photoframe.home.FrameFinder
import com.example.photoframe.home.TokenBox
import com.example.photoframe.kit.FrameAddress
import java.io.File
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.withTimeout
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class HomeTest {
    /** The phone calls out a frame itself, because an emulator cannot hear the computer. */
    @Test fun findsAFrameByItself() = runBlocking {
        val manager = phone.getSystemService(NsdManager::class.java)
        val service = NsdServiceInfo().apply {
            serviceName = "Test frame"
            serviceType = FrameFinder.KIND
            port = 8099
            setAttribute("id", "f3a9c1")
            setAttribute("name", "Living room")
            setAttribute("api", "1")
        }
        lateinit var listener: NsdManager.RegistrationListener
        suspendCancellableCoroutine { c ->
            listener = object : NsdManager.RegistrationListener {
                override fun onServiceRegistered(info: NsdServiceInfo) = c.resume(Unit)
                override fun onRegistrationFailed(info: NsdServiceInfo, error: Int) = c.resumeWithException(IllegalStateException("$error"))
                override fun onServiceUnregistered(info: NsdServiceInfo) = Unit
                override fun onUnregistrationFailed(info: NsdServiceInfo, error: Int) = Unit
            }
            manager.registerService(service, NsdManager.PROTOCOL_DNS_SD, listener)
        }
        val scope = CoroutineScope(Dispatchers.Default)
        val finder = FrameFinder(phone, scope)
        try {
            finder.start()
            val found = withTimeout(20_000) { finder.found.first { l -> l.any { it.id == "f3a9c1" } } }.first { it.id == "f3a9c1" }
            assertEquals("Living room", found.name)
            assertEquals(8099, found.address.port)
            assertTrue(found.address.host, found.address.host.isNotEmpty())
        } finally {
            finder.stop()
            manager.unregisterService(listener)
            scope.cancel()
        }
    }

    @Test fun theTokenIsNotReadableInTheFiles() {
        val box = TokenBox(phone)
        box.save("frame1", "very-secret-token")
        assertEquals("very-secret-token", TokenBox(phone).read("frame1"))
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
