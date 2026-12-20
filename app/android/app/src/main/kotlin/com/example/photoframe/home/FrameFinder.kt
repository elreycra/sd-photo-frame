package com.example.photoframe.home

import android.content.Context
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.os.Build
import com.example.photoframe.kit.FrameAddress
import com.example.photoframe.kit.isPrivate
import java.net.Inet4Address
import java.net.InetAddress
import kotlin.coroutines.resume
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import kotlinx.coroutines.suspendCancellableCoroutine

/** [host] is the frame's own name, such as photoframe.local. Only Android 16 and later tell it. */
data class FoundFrame(val id: String, val name: String, val address: FrameAddress, val host: String? = null)

/**
 * Where to ask for a frame whose name was scanned or typed. [known] says whether this phone can
 * look up such a name by itself, which not every phone can.
 */
fun whereIs(wanted: FrameAddress, found: List<FoundFrame>, known: (String) -> Boolean): FrameAddress {
    if (!wanted.host.endsWith(".local")) return wanted
    found.firstOrNull { it.host == wanted.host }?.let { return it.address }
    if (known(wanted.host)) return wanted
    return found.singleOrNull { it.host == null }?.address ?: wanted
}

/** Looks for frames on the home Wi-Fi, which call out `_photoframe._tcp`. */
class FrameFinder(context: Context, private val scope: CoroutineScope) {
    private val manager = context.getSystemService(NsdManager::class.java)
    private val byService = MutableStateFlow(emptyMap<String, FoundFrame>())
    private val list = MutableStateFlow(emptyList<FoundFrame>())
    val found: StateFlow<List<FoundFrame>> = list.asStateFlow()

    private var search: Search? = null

    @Synchronized fun start() {
        if (search == null) search = Search().also { it.begin() }
    }

    @Synchronized fun stop() {
        search?.end()
        search = null
        byService.value = emptyMap()
        publish()
    }

    /** Starts over, for example on another Wi-Fi. Does nothing when nobody is looking. */
    @Synchronized fun restart() {
        if (search == null) return
        stop()
        start()
    }

    private fun publish() {
        list.value = byService.value.values.distinctBy { it.id }.sortedWith(compareBy({ it.name }, { it.id }))
    }

    private inner class Search : NsdManager.DiscoveryListener {
        private val toResolve = Channel<NsdServiceInfo>(Channel.UNLIMITED)
        private var worker: Job? = null
        @Volatile private var over = false

        fun begin() {
            // Older phones can only ask for one address at a time.
            worker = scope.launch {
                for (service in toResolve) {
                    val frame = resolve(service) ?: continue
                    if (!over) byService.update { it + (service.serviceName to frame) }.also { publish() }
                }
            }
            manager.discoverServices(KIND, NsdManager.PROTOCOL_DNS_SD, this)
        }

        fun end() {
            over = true
            worker?.cancel()
            runCatching { manager.stopServiceDiscovery(this) } // it throws when the search never started
        }

        override fun onServiceFound(service: NsdServiceInfo) {
            toResolve.trySend(service)
        }

        override fun onServiceLost(service: NsdServiceInfo) {
            if (!over) byService.update { it - service.serviceName }.also { publish() }
        }

        override fun onStartDiscoveryFailed(kind: String, error: Int) {
            synchronized(this@FrameFinder) { if (search === this) search = null }
        }

        override fun onDiscoveryStarted(kind: String) = Unit
        override fun onDiscoveryStopped(kind: String) = Unit
        override fun onStopDiscoveryFailed(kind: String, error: Int) = Unit
    }

    private suspend fun resolve(service: NsdServiceInfo): FoundFrame? {
        repeat(4) { turn ->
            if (turn > 0) delay(400L * turn)
            val answer = suspendCancellableCoroutine { c ->
                @Suppress("DEPRECATION") // the new way needs Android 14
                manager.resolveService(service, object : NsdManager.ResolveListener {
                    override fun onServiceResolved(info: NsdServiceInfo) = c.resume(info)
                    override fun onResolveFailed(info: NsdServiceInfo, error: Int) = c.resume(null)
                })
            }
            if (answer != null) return read(answer)
        }
        return null
    }

    private fun read(info: NsdServiceInfo): FoundFrame? {
        fun text(key: String) = info.attributes[key]?.decodeToString().orEmpty()
        val id = text("id").ifEmpty { return null }
        @Suppress("DEPRECATION")
        val hosts: List<InetAddress> = if (Build.VERSION.SDK_INT >= 34) info.hostAddresses else listOfNotNull(info.host)
        val host = hosts.filter(::isPrivate).let { all -> all.firstOrNull { it is Inet4Address } ?: all.firstOrNull() } ?: return null
        val own = if (Build.VERSION.SDK_INT >= 36) info.hostname?.lowercase()?.removeSuffix(".")?.removeSuffix(".local")?.plus(".local") else null
        return FoundFrame(id, text("name").ifEmpty { info.serviceName }, FrameAddress(host.hostAddress ?: return null, info.port), own)
    }

    companion object {
        const val KIND = "_photoframe._tcp"
    }
}
