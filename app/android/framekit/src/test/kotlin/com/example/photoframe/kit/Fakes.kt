package com.example.photoframe.kit

import java.io.ByteArrayOutputStream
import java.io.File
import java.util.concurrent.TimeUnit
import kotlin.random.Random
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import org.junit.Assert.assertEquals

/** A fake frame and a fake mailbox of its own for one test, on ports that are free. */
class Fakes(folder: File) {
    private val process: Process
    val frame: FrameAddress
    val mailbox: String

    /** How many lines with PROBLEM are right, because the test caused them. */
    var expected = 0

    init {
        val script = File(System.getProperty("shared"), "../fake-frame/fake_frame.py")
        process = ProcessBuilder(
            "python3", script.path, "--port", "0", "--no-announce", "--code", "123456", "--card", File(folder, "card").path,
            "--mailbox", "0", "--mailbox-password", PASSWORD, "--check-every", "3600", // only when the test says so
        ).redirectErrorStream(true).start()
        val out = process.inputStream.bufferedReader()
        val lines = StringBuilder()
        fun port(of: String): String {
            val line = Regex("""$of ready at http://127\.0\.0\.1:(\d+)""")
            while (true) {
                line.find(lines)?.let { return it.groupValues[1] }
                lines.appendLine(out.readLine() ?: error("The fakes did not start: $lines"))
            }
        }
        frame = FrameAddress("127.0.0.1", port("Fake frame").toInt())
        mailbox = "http://127.0.0.1:" + port("Fake mailbox")
        Thread { out.forEachLine { } }.apply { isDaemon = true }.start()
    }

    private fun call(url: String, body: String?): JsonObject {
        val r = Request.Builder().url(url)
        if (body != null) r.post(body.toRequestBody("application/json".toMediaType()))
        return OkHttpClient().newCall(r.build()).execute().use { Json.parseToJsonElement(it.body.string()).jsonObject }
    }

    fun frame(path: String, body: String? = null) = call("http://127.0.0.1:${frame.port}/fake/$path", body)
    fun mailbox(path: String, body: String? = null) = call("$mailbox/fake/$path", body)

    /** The fakes write PROBLEM for mistakes that a real frame or mailbox would not notice. */
    fun stop() = try {
        val log = listOf(frame("state"), mailbox("state")).flatMap { it["log"]!!.jsonArray }.map { it.jsonPrimitive.content }
        assertEquals(log.joinToString("\n"), expected, log.count { "PROBLEM" in it })
    } finally {
        process.destroy()
        process.waitFor(5, TimeUnit.SECONDS)
    }

    companion object {
        const val PASSWORD = "only for this test 1234"
    }
}

/** A small baseline 4:2:0 JPEG. Extra bytes in a comment make each one different and as large as wanted. */
fun testJpeg(to: File, extra: Int = 1000): File {
    val out = ByteArrayOutputStream()
    javax.imageio.ImageIO.write(java.awt.image.BufferedImage(1280, 800, java.awt.image.BufferedImage.TYPE_INT_RGB), "jpg", out)
    val d = out.toByteArray()
    val notes = ByteArrayOutputStream()
    var left = extra
    while (left > 0) {
        val n = minOf(left, 60_000)
        notes.write(byteArrayOf(0xFF.toByte(), 0xFE.toByte(), ((n + 2) shr 8).toByte(), (n + 2).toByte()))
        notes.write(Random.nextBytes(n))
        left -= n
    }
    return to.apply { writeBytes(d.copyOfRange(0, 2) + notes.toByteArray() + d.copyOfRange(2, d.size)) }
}
