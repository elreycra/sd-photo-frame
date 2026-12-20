package com.example.photoframe.kit

import java.io.File
import java.io.IOException
import java.time.Instant
import java.util.Base64
import java.util.concurrent.TimeUnit
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json
import okhttp3.Call
import okhttp3.Callback
import okhttp3.HttpUrl
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody
import okhttp3.RequestBody.Companion.toRequestBody
import okhttp3.Response
import okio.BufferedSink
import okio.Source
import okio.source

// The fields of docs/home-api.md

@Serializable data class FrameName(val id: String, val name: String = "")
/** Not a data class, so the token cannot end up in a log by accident. */
@Serializable class Paired(val token: String, val frame: FrameName)

@Serializable data class Card(val state: String = "ok", val totalBytes: Long = 0, val freeBytes: Long = 0, val photos: Int = 0)
@Serializable data class Skipped(val why: String, val count: Int)
@Serializable data class Display(val width: Int = 1280, val height: Int = 800, val hangs: FrameWay = FrameWay.Landscape) {
    val screen: Screen get() = Screen(width, height)
}

@Serializable
data class FrameStatus(
    val id: String, val name: String = "", val version: String = "",
    val card: Card = Card(), val skipped: List<Skipped> = emptyList(), val display: Display = Display(),
    /** Null when the frame's software does not know mailboxes yet. */
    val mailbox: MailboxState? = null,
)

@Serializable data class MailboxState(val state: String = OFF) {
    companion object {
        const val OFF = "off"
        const val OK = "ok"
        const val UNREACHABLE = "unreachable"
        const val WRONG_PASSWORD = "wrong_password"
    }
}

/** What the frame says about its mailbox. The invite in it is a key, so this is never printed. */
@Serializable class MailboxInfo(val state: String = MailboxState.OFF, val url: String? = null, val lastCheck: String? = null, val invite: String? = null)
@Serializable private class MailboxSetup(val url: String, val password: String)
@Serializable private class NewToken(val token: String)

@Serializable
data class FramePhoto(
    val id: String, val name: String = "", val album: String = "", val width: Int = 0, val height: Int = 0, val bytes: Long = 0,
    val receivedAt: String? = null, val takenAt: String? = null, val caption: String = "", val sender: String = "",
)

@Serializable data class PhotoPage(val photos: List<FramePhoto>, val next: String? = null)
@Serializable data class Added(val id: String, val duplicate: Boolean = false)

@Serializable
enum class Order {
    @SerialName("shuffled") Shuffled,
    @SerialName("in_order") InOrder,
}

@Serializable data class Slideshow(val seconds: Int? = null, val order: Order? = null)
@Serializable data class Schedule(val enabled: Boolean? = null, val on: String? = null, val off: String? = null)

/** All settings, or only the ones to change. Empty ones are not sent. */
@Serializable
data class FrameSettings(
    val name: String? = null, val hangs: FrameWay? = null, val slideshow: Slideshow? = null, val schedule: Schedule? = null,
    val timeZone: String? = null, val brightness: Int? = null,
) {
    /** Only what is different from [old], so two phones do not undo each other's changes. */
    fun changesFrom(old: FrameSettings) = FrameSettings(
        name = name.takeIf { it != old.name }, hangs = hangs.takeIf { it != old.hangs },
        slideshow = slideshow.takeIf { it != old.slideshow }, schedule = schedule.takeIf { it != old.schedule },
        timeZone = timeZone.takeIf { it != old.timeZone }, brightness = brightness.takeIf { it != old.brightness },
    )
}

/** The frame answered, and said no. */
class FrameRefused(val status: Int, val code: String) : IOException("$status $code")

/** Talks to one frame on the home network. Section 3 of the interfaces. */
class HomeApi(base: OkHttpClient, val address: FrameAddress, private val token: String? = null) {
    private val client = base.newBuilder().dns(HomeDns(address)).build()

    suspend fun pair(code: String, device: String): Paired =
        json(post("pair", format.encodeToString(mapOf("code" to code, "device" to device)).toRequestBody(JSON)))

    suspend fun status(seconds: Long = 6): FrameStatus = json(get("status"), seconds)

    suspend fun photos(after: String? = null, limit: Int = 100): PhotoPage =
        json(get("photos", "after" to after, "limit" to "$limit"))

    suspend fun add(picture: File, takenAt: Instant?, progress: (Double) -> Unit): Added {
        val header = Base64.getUrlEncoder().withoutPadding().encodeToString(fieldsOf(takenAt).toByteArray())
        val body = ProgressBody("image/jpeg", picture.length(), progress) { picture.source() }
        return json(post("photos", body).newBuilder().header("X-Photo-Meta", header).build(), seconds = 0)
    }

    /** A small copy, about 320 pixels. */
    suspend fun thumb(id: String): ByteArray = call(get("photos/$id", "size" to "thumb")) { it.body.bytes() }

    /** The file itself, which can be very large, so it goes straight into a file. */
    suspend fun photo(id: String, to: File) = call(get("photos/$id"), seconds = 0) { r ->
        to.outputStream().use { r.body.byteStream().copyTo(it) }
        Unit
    }

    suspend fun delete(id: String) = call(request("photos/$id").delete().build()) { }

    suspend fun settings(): FrameSettings = json(get("settings"))

    suspend fun change(settings: FrameSettings): FrameSettings =
        json(request("settings").put(format.encodeToString(settings).toRequestBody(JSON)).build())

    // The mailbox. The frame talks to it while the app waits, so these may take half a minute.

    suspend fun mailbox(): MailboxInfo = json(get("mailbox"))

    suspend fun setUpMailbox(url: String, password: String): MailboxInfo =
        json(request("mailbox").put(format.encodeToString(MailboxSetup(url, password)).toRequestBody(JSON)).build(), seconds = 30)

    suspend fun turnOffMailbox() = call(request("mailbox").delete().build(), seconds = 30) { }

    /** Blocks every old invite and every other phone. Answers the new token of this one. */
    suspend fun resetInvite(): String = json<NewToken>(post("invite/reset", "".toRequestBody()), seconds = 30).token

    private fun request(path: String, vararg query: Pair<String, String?>): Request.Builder {
        val url = HttpUrl.Builder().scheme("http").host(HomeDns.NAME).port(address.port).addPathSegments("api/v1/$path")
        for ((name, value) in query) if (value != null) url.addQueryParameter(name, value)
        return Request.Builder().url(url.build()).apply { if (token != null) header("Authorization", "Bearer $token") }
    }

    private fun get(path: String, vararg query: Pair<String, String?>) = request(path, *query).build()
    private fun post(path: String, body: RequestBody) = request(path).post(body).build()

    private suspend inline fun <reified T> json(request: Request, seconds: Long = 20): T = call(request, seconds) {
        try {
            format.decodeFromString<T>(it.body.string())
        } catch (e: SerializationException) {
            throw IOException("The frame gave an answer the app does not understand", e)
        }
    }

    private suspend fun <T> call(request: Request, seconds: Long = 20, read: (Response) -> T): T =
        client.ask(request, seconds) { if (it.isSuccessful) read(it) else throw refusal(it) }

    private fun refusal(r: Response): IOException {
        @Serializable class Inner(val code: String = "")
        @Serializable class Outer(val error: Inner = Inner())
        val code = runCatching { format.decodeFromString<Outer>(r.peekBody(10_000).string()).error.code }.getOrDefault("")
        return FrameRefused(r.code, code)
    }

    companion object {
        private val JSON = "application/json; charset=utf-8".toMediaType()

        /** One for the whole app. Straight to the frame: no proxy, and no following to another address. */
        fun client(): OkHttpClient = OkHttpClient.Builder()
            .proxy(java.net.Proxy.NO_PROXY).followRedirects(false)
            .connectTimeout(4, TimeUnit.SECONDS).writeTimeout(30, TimeUnit.SECONDS).readTimeout(60, TimeUnit.SECONDS)
            .build()
    }
}

internal val format = Json { ignoreUnknownKeys = true; explicitNulls = false; coerceInputValues = true }

/** [read] runs away from the screen's thread. No [seconds] means that only silence ends the call. */
internal suspend fun <T> OkHttpClient.ask(request: Request, seconds: Long, read: (Response) -> T): T = suspendCancellableCoroutine { c ->
    val call = newCall(request)
    call.timeout().timeout(seconds, TimeUnit.SECONDS)
    c.invokeOnCancellation { call.cancel() }
    call.enqueue(object : Callback {
        override fun onFailure(call: Call, e: IOException) = c.resumeWithException(e)

        override fun onResponse(call: Call, response: Response) {
            val result = runCatching { response.use(read) }
            result.fold({ c.resume(it) }, { c.resumeWithException(it) })
        }
    })
}

/** Tells how much of it has been sent, from 0 to 1. */
internal class ProgressBody(private val type: String, private val size: Long, private val progress: (Double) -> Unit, private val open: () -> Source) : RequestBody() {
    override fun contentType() = type.toMediaType()
    override fun contentLength() = size

    /** Otherwise OkHttp sends it again by itself, and nobody learns that this way does not work. */
    override fun isOneShot() = true

    override fun writeTo(sink: BufferedSink) {
        open().use { from ->
            var sent = 0L
            while (true) {
                val n = from.read(sink.buffer, 16_384)
                if (n < 0) break
                sink.flush() // so the number is what left the app, not what waits in memory
                sent += n
                progress(sent.toDouble() / size)
            }
        }
    }
}
