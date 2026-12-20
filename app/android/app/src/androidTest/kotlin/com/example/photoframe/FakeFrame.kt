package com.example.photoframe

import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import java.net.InetAddress
import okhttp3.Dns
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import org.json.JSONObject

/** The fake frame that test.sh starts on the computer. */
object FakeFrame {
    /** Such as 10.0.2.2:8091, as a person would type it. */
    val address: String = InstrumentationRegistry.getArguments().getString("frame")
        ?: error("These tests need the fake frame. Start them with app/android/test.sh")

    // The app may only use plain HTTP for this one name, and the tests live inside the app.
    private val client = OkHttpClient.Builder().dns(object : Dns {
        override fun lookup(hostname: String) = listOf(InetAddress.getByName(address.substringBefore(':'))) // the same computer for both
    }).build()

    /** The fake mailbox, as the owner would type it. */
    val mailbox: String = "http://" + InstrumentationRegistry.getArguments().getString("mailbox")
    const val PASSWORD = "only for these tests"

    private fun call(path: String, body: String? = null, at: String = "http://photoframe.local:${address.substringAfter(':')}"): ByteArray {
        val r = Request.Builder().url("$at/fake/$path")
        if (body != null) r.post(body.toRequestBody("application/json".toMediaType()))
        return client.newCall(r.build()).execute().use {
            check(it.isSuccessful) { "$path: ${it.code}" }
            it.body.bytes()
        }
    }

    fun set(json: String) {
        call("set", json)
    }

    /** Trouble with the mailbox. */
    fun away(json: String) {
        call("set", json, mailbox)
    }

    /** The frame looks into its mailbox now. Answers how many photos it found. */
    fun collect() = JSONObject(call("check", "{}").decodeToString()).getInt("collected")
    val inMailbox: Int get() = JSONObject(call("state", at = mailbox).decodeToString()).getInt("waiting")

    private fun lines(state: JSONObject) = state.getJSONArray("log").let { a -> List(a.length(), a::getString) }
    val problems: List<String>
        get() = (lines(state) + lines(JSONObject(call("state", at = mailbox).decodeToString()))).filter { "PROBLEM" in it }

    fun fine() {
        away("""{"offline":false,"bytesPerSecond":0,"dropNext":0,"loseAnswer":0,"busy":0,"full":false,"wifiLogin":false}""")
        frameFine()
    }

    private fun frameFine() = set("""{"offline":false,"bytesPerSecond":null,"dropNext":0,"loseAnswer":0,"freeBytes":null,"cardState":"ok"}""")

    private val state get() = JSONObject(call("state").decodeToString())
    val code: String get() = state.getString("code")
    val hangs: String get() = state.getString("hangs")

    /** How often someone has changed a setting. */
    val changes: Int get() = state.getJSONArray("log").let { a -> (0 until a.length()).count { "Settings changed" in a.getString(it) } }

    /** Newest first. */
    val photos: List<String> get() = state.getJSONArray("photos").let { a -> List(a.length(), a::getString) }
    fun photo(id: String, to: File) = to.writeBytes(call("photo?id=$id"))
}
