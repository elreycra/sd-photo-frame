package com.example.photoframe.home

import android.content.Context
import android.content.pm.ApplicationInfo
import android.os.Build
import android.os.SystemClock
import android.provider.Settings
import com.example.photoframe.kit.FrameAddress
import com.example.photoframe.kit.FrameRefused
import com.example.photoframe.kit.FrameSettings
import com.example.photoframe.kit.FrameStatus
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.HeldInvite
import com.example.photoframe.kit.HomeApi
import com.example.photoframe.kit.Invite
import com.example.photoframe.kit.JoinedFrame
import com.example.photoframe.kit.MailboxInfo
import com.example.photoframe.kit.MailboxState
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

/** The frame this phone has joined at home. The token is kept apart, in a [SafeBox]. */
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
    /** For sending through the mailbox. It came from the frame itself, or somebody invited this phone. */
    val held: HeldInvite? = null,
) {
    /** At home, with an invite, or both. */
    val connected: Boolean get() = joined != null || held != null
    val sendsAway: Boolean get() = held?.refused == false

    /** The frame answered a moment ago, with our token, over the local network. */
    val atHome: Boolean get() = status != null
    val hangs: FrameWay get() = joined?.hangs ?: held?.invite?.hangs ?: FrameWay.Landscape
    val screen: Screen get() = joined?.screen ?: Screen()
}

/** Photos are still waiting for the frame this phone has now. They must not go to another one. */
class OtherFrameException : IOException("Photos are waiting for another frame")

/** The frame this phone has joined, and whether it can be reached now. */
class FrameLink(private val context: Context, private val scope: CoroutineScope, private val http: OkHttpClient) {
    private val now = MutableStateFlow(LinkState())
    val state: StateFlow<LinkState> = now.asStateFlow()
    val finder = FrameFinder(context, scope)

    /** Called when the frame can be reached again, and whenever it tells how it hangs. */
    var back: () -> Unit = {}
    var told: (Screen, FrameWay) -> Unit = { _, _ -> }

    /** Debug builds also take the fake mailbox, which has no https. */
    val trial = context.applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE != 0

    private val prefs = context.getSharedPreferences("frame", Context.MODE_PRIVATE)
    private val tokens = SafeBox(context, "token")
    private val invites = SafeBox(context, "invite")
    @Volatile private var token: String? = null
    private val checking = Mutex()

    val api: HomeApi? get() = now.value.joined?.let { j -> token?.let { HomeApi(http, j.address, it) } }
    fun frame(): JoinedFrame? = now.value.joined?.let { j -> token?.let { JoinedFrame(j.id, HomeApi(http, j.address, it)) } }

    fun start() = scope.launch(Dispatchers.IO) {
        val joined = prefs.getString("joined", null)?.let { runCatching { Json.decodeFromString<Joined>(it) }.getOrNull() }
        token = joined?.let { tokens.read(it.id) }
        val held = invites.read(INVITE)?.let { runCatching { Json.decodeFromString<HeldInvite>(it) }.getOrNull() }
        // Without its token this is a new phone, filled from a backup.
        now.value = LinkState(loaded = true, joined = joined, refused = joined != null && token == null, held = held)
        tell()
        finder.found.collect { follow(it) }
    }

    @Synchronized // the waiting list tells about a refused invite while a status may come in
    private fun change(edit: (LinkState) -> LinkState) {
        val before = now.value
        now.update(edit)
        val (joined, held) = now.value.let { it.joined to it.held }
        if (joined != before.joined) prefs.edit().putString("joined", joined?.let { Json.encodeToString(it) }).apply()
        if (held != before.held) if (held == null) invites.clear() else invites.save(INVITE, Json.encodeToString(held))
    }

    private fun tell() = now.value.let { if (it.connected) told(it.screen, it.hangs) }

    // Joining

    /**
     * Throws a FrameRefused for wrong digits, an [OtherFrameException] when photos are [waiting]
     * for the frame this phone has now, and another IOException when no frame answers there.
     */
    suspend fun join(address: FrameAddress, code: String, waiting: () -> Boolean) = withContext(Dispatchers.IO) {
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
            val old = now.value
            val same = when {
                old.joined != null -> old.joined.id == answer.frame.id
                old.held != null -> belongsTo(HomeApi(http, at, answer.token), old.held.invite)
                else -> true
            }
            if (!same && waiting()) throw OtherFrameException()
            tokens.save(answer.frame.id, answer.token)
            token = answer.token
            // One app sends to one frame, so an invite for another one has to go.
            change { LinkState(loaded = true, joined = Joined(answer.frame.id, answer.frame.name, at), held = old.held.takeIf { same }) }
        }
        check()
    }

    private suspend fun belongsTo(api: HomeApi, invite: Invite) = try {
        api.mailbox().invite?.let { Invite.read(it, trial) }?.sameBox(invite) == true
    } catch (_: FrameRefused) { // a frame that does not know mailboxes cannot have made an invite
        false
    }

    /** The person said yes, or it is a newer invite for the frame this phone has already. */
    suspend fun accept(invite: Invite) = withContext(Dispatchers.IO) {
        checking.withLock {
            val old = now.value
            if (old.held?.invite?.sameBox(invite) == true) {
                change { it.copy(held = HeldInvite(invite, old.held.fromFrame)) }
            } else {
                tokens.clear()
                token = null
                change { LinkState(loaded = true, held = HeldInvite(invite, fromFrame = false)) }
            }
            tell()
        }
    }

    /** The mailbox did not take this invite. Maybe a newer one is here already. */
    fun inviteRefused(invite: Invite) = change { if (it.held?.invite == invite) it.copy(held = it.held.copy(refused = true)) else it }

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
        tell()
        true
    }

    // The mailbox of the frame. All of these throw what HomeApi throws.

    /** Null when the frame's software does not know mailboxes yet. */
    suspend fun mailbox(): MailboxInfo? = atHome { api ->
        try {
            api.mailbox().also(::keep)
        } catch (e: FrameRefused) {
            if (e.code == "not_found") null else throw e
        }
    }

    suspend fun setUpMailbox(url: String, password: String): MailboxInfo = atHome { api -> api.setUpMailbox(url, password).also(::keep) }

    suspend fun turnOffMailbox() = atHome { api ->
        api.turnOffMailbox()
        change { it.copy(held = null) }
    }

    /** Blocks all old invites and all other phones. This phone gets a new token and the new invite. */
    suspend fun resetInvite(): MailboxInfo = atHome { api ->
        val new = api.resetInvite()
        val joined = now.value.joined ?: throw IOException("Left in the meantime")
        tokens.save(joined.id, new)
        token = new
        HomeApi(http, joined.address, new).mailbox().also(::keep)
    }

    /** One at a time, so that no older answer can come in between. */
    private suspend fun <T> atHome(ask: suspend (HomeApi) -> T): T = withContext(Dispatchers.IO) {
        checking.withLock { ask(api ?: throw IOException("No frame")) }
    }

    @Volatile private var learnt = 0L

    /** A phone at home gets the invite by itself, so the owner never has to open their own one. */
    private suspend fun learn(api: HomeApi, state: String, wasAway: Boolean) {
        val held = now.value.held
        if (state == MailboxState.OFF) return change { it.copy(held = null) }
        // Another phone may have made a new one, so once a minute is enough.
        if (held?.refused == false && !wasAway && SystemClock.elapsedRealtime() - learnt < 60_000) return
        try {
            keep(api.mailbox())
        } catch (_: IOException) {
            // The next time
        }
    }

    private fun keep(info: MailboxInfo) {
        learnt = SystemClock.elapsedRealtime()
        val invite = info.invite?.let { Invite.read(it, trial) }
        change { s ->
            // A refused one works again once the owner has set the same mailbox up again.
            val refused = s.held?.refused == true && s.held.invite == invite && info.state != MailboxState.OK
            s.copy(held = invite?.let { HeldInvite(it, fromFrame = true, refused) })
        }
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

    suspend fun check() = withContext(Dispatchers.IO) { checking.withLock { look() } }

    private suspend fun look() {
        val joined = now.value.joined ?: return
        val api = api ?: return
        val status = try {
            api.status()
        } catch (e: FrameRefused) {
            val refused = e.code == "bad_token"
            change { it.copy(status = null, refused = refused || it.refused) }
            return
        } catch (_: IOException) {
            change { it.copy(status = null) }
            return
        }
        // Another frame can have the same address after the router was restarted.
        if (status.id != joined.id) {
            change { it.copy(status = null) }
            return
        }
        val wasAway = !now.value.atHome
        val new = joined.copy(
            name = status.name.ifEmpty { joined.name }, screen = status.display.screen, hangs = status.display.hangs,
            // Found again at a new address while we asked? Then that one counts.
            address = now.value.joined?.address ?: joined.address,
        )
        change { it.copy(joined = new, status = status, refused = false) }
        tell()
        status.mailbox?.let { learn(api, it.state, wasAway) }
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

    private companion object {
        const val INVITE = "invite"
    }
}
