package com.example.photoframe.home

import android.content.Context
import android.os.Build
import android.provider.Settings
import com.example.photoframe.kit.FrameAddress
import com.example.photoframe.kit.FrameRefused
import com.example.photoframe.kit.FrameSettings
import com.example.photoframe.kit.FrameStatus
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.HomeApi
import com.example.photoframe.kit.JoinedFrame
import com.example.photoframe.kit.Screen
import com.example.photoframe.kit.isPrivate
import java.io.IOException
import java.net.InetAddress
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json
import okhttp3.OkHttpClient

/** The frame this phone has joined. The token is kept apart, in [TokenBox]. */
@Serializable
data class Joined(
    val id: String, val name: String, val address: FrameAddress,
    val screen: Screen = Screen(), val hangs: FrameWay = FrameWay.Landscape,
)

data class LinkState(
    /** False for a moment after the app was started. */
    val loaded: Boolean = false,
    val joined: Joined? = null,
    /** The frame's last answer. Null while it is out of reach. */
    val status: FrameStatus? = null,
    /** The frame does not know our token any more. */
    val refused: Boolean = false,
) {
    /** The frame answered a moment ago, with our token, over the local network. */
    val atHome: Boolean get() = status != null
    val hangs: FrameWay get() = joined?.hangs ?: FrameWay.Landscape
    val screen: Screen get() = joined?.screen ?: Screen()
}

/** The frame this phone has joined, and whether it can be reached now. */
class FrameLink(private val context: Context, private val scope: CoroutineScope, private val http: OkHttpClient) {
    private val now = MutableStateFlow(LinkState())
    val state: StateFlow<LinkState> = now.asStateFlow()
    val finder = FrameFinder(context, scope)

    /** Called when the frame can be reached again, and whenever it tells how it hangs. */
    var back: () -> Unit = {}
    var told: (Joined) -> Unit = {}

    private val prefs = context.getSharedPreferences("frame", Context.MODE_PRIVATE)
    private val tokens = TokenBox(context)
    @Volatile private var token: String? = null
    private val checking = Mutex()

    val api: HomeApi? get() = now.value.joined?.let { j -> token?.let { HomeApi(http, j.address, it) } }
    fun frame(): JoinedFrame? = now.value.joined?.let { j -> token?.let { JoinedFrame(j.id, HomeApi(http, j.address, it)) } }

    fun start() = scope.launch(Dispatchers.IO) {
        val joined = prefs.getString("joined", null)?.let { runCatching { Json.decodeFromString<Joined>(it) }.getOrNull() }
        token = joined?.let { tokens.read(it.id) }
        joined?.let(told)
        // Without its token this is a new phone, filled from a backup.
        now.value = LinkState(loaded = true, joined = joined, refused = joined != null && token == null)
        finder.found.collect { follow(it) }
    }

    private fun change(edit: (LinkState) -> LinkState) {
        val before = now.value.joined
        now.update(edit)
        val after = now.value.joined
        if (after != before) prefs.edit().putString("joined", after?.let { Json.encodeToString(it) }).apply()
    }

    // Joining

    /** Throws a FrameRefused for wrong digits, and another IOException when no frame answers there. */
    suspend fun join(address: FrameAddress, code: String) = withContext(Dispatchers.IO) {
        val at = whereIs(address, finder.found.value) { name ->
            try {
                InetAddress.getAllByName(name).any(::isPrivate)
            } catch (_: IOException) {
                false
            }
        }
        val device = Settings.Global.getString(context.contentResolver, Settings.Global.DEVICE_NAME) ?: Build.MODEL
        val answer = HomeApi(http, at).pair(code, device)
        checking.withLock {
            tokens.save(answer.frame.id, answer.token)
            token = answer.token
            change { LinkState(loaded = true, joined = Joined(answer.frame.id, answer.frame.name, at)) }
        }
        check()
    }

    suspend fun leave() = withContext(Dispatchers.IO) {
        checking.withLock {
            tokens.clear()
            token = null
            change { LinkState(loaded = true) }
        }
    }

    /**
     * Asks the frame to turn its picture. True when its answer says that it did. Nothing can be
     * said when there is no answer: it may have turned all the same, and the next status will tell.
     */
    suspend fun turn(way: FrameWay): Boolean = checking.withLock { // so that an older status cannot come in between
        val api = api ?: return@withLock false
        val answer = try {
            api.change(FrameSettings(hangs = way))
        } catch (_: IOException) {
            return@withLock false
        }
        if (answer.hangs != way) return@withLock false
        change { it.copy(joined = it.joined?.copy(hangs = way)) }
        now.value.joined?.let(told)
        true
    }

    // Being at home

    /** Asks every few seconds for as long as the app is open. */
    suspend fun watch() {
        finder.start()
        try {
            while (true) {
                check()
                delay(if (now.value.atHome) 10_000 else 5_000)
            }
        } finally {
            finder.stop()
        }
    }

    suspend fun check() = checking.withLock {
        val joined = now.value.joined ?: return@withLock
        val api = api ?: return@withLock
        val status = try {
            api.status()
        } catch (e: FrameRefused) {
            val refused = e.code == "bad_token"
            change { it.copy(status = null, refused = refused || it.refused) }
            return@withLock
        } catch (_: IOException) {
            change { it.copy(status = null) }
            return@withLock
        }
        // Another frame can have the same address after the router was restarted.
        if (status.id != joined.id) {
            change { it.copy(status = null) }
            return@withLock
        }
        val wasAway = !now.value.atHome
        val new = joined.copy(
            name = status.name.ifEmpty { joined.name }, screen = status.display.screen, hangs = status.display.hangs,
            // Found again at a new address while we asked? Then that one counts.
            address = now.value.joined?.address ?: joined.address,
        )
        change { it.copy(joined = new, status = status, refused = false) }
        told(new)
        if (wasAway) back()
    }

    /** The frame called out. Its address may be a new one. */
    private suspend fun follow(found: List<FoundFrame>) {
        val joined = now.value.joined ?: return
        val address = found.firstOrNull { it.id == joined.id }?.address ?: return
        if (address == joined.address) return
        // An address that works is left alone, also when the frame calls out another one too.
        if (now.value.atHome) return
        change { it.copy(joined = it.joined?.copy(address = address)) }
        check()
    }
}
