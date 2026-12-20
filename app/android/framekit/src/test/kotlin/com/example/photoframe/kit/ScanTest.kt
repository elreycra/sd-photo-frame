package com.example.photoframe.kit

import java.awt.Color
import java.awt.RenderingHints
import java.awt.geom.AffineTransform
import java.awt.image.BufferedImage
import java.io.File
import kotlin.random.Random
import kotlinx.serialization.Serializable
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class ScanTest {
    @Serializable class Links(val good: List<Good>, val bad: List<Bad>)
    @Serializable class Good(val link: String, val host: String, val port: Int, val code: String)
    @Serializable class Bad(val link: String, val why: String)

    /** Every example of app/shared/links.json. */
    @Test fun `good and bad codes`() {
        val links = read<Links>("links.json")
        assertTrue(links.good.size >= 11 && links.bad.size >= 22)
        for (g in links.good) assertEquals(g.link, ScannedCode(FrameAddress(g.host, g.port), g.code), ScannedCode.read(g.link))
        for (b in links.bad) assertNull("${b.why}: ${b.link}", ScannedCode.read(b.link))
    }

    /** The code as the fake frame draws it: rows of 1 for black and 0 for white. */
    private fun drawn(text: String): List<String> {
        val folder = File(System.getProperty("shared"), "../fake-frame")
        val script = "import qr,sys\nfor r in qr.squares(sys.argv[1]): print(''.join('1' if x else '0' for x in r))"
        val p = ProcessBuilder("python3", "-B", "-c", script, text).directory(folder).redirectErrorStream(true).start()
        return p.inputStream.bufferedReader().readLines().also { assertEquals(it.joinToString("\n"), 0, p.waitFor()) }
    }

    /** What a camera would see: the code small, turned, on a grey wall, not quite sharp, with noise. */
    private fun photo(code: List<String>, pixels: Double, degrees: Double, stride: Int, random: Random): ByteArray {
        val image = BufferedImage(1280, 720, BufferedImage.TYPE_BYTE_GRAY)
        val g = image.createGraphics()
        g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON)
        g.color = Color(110, 110, 110)
        g.fillRect(0, 0, 1280, 720)
        g.transform(AffineTransform.getTranslateInstance(700 + random.nextDouble(-3.0, 3.0), 330 + random.nextDouble(-3.0, 3.0)))
        g.rotate(Math.toRadians(degrees + random.nextDouble(-1.5, 1.5)))
        g.scale(pixels, pixels)
        val half = code.size / 2.0
        g.translate(-half, -half)
        g.color = Color(215, 215, 215)
        g.fillRect(-4, -4, code.size + 8, code.size + 8)
        g.color = Color(45, 45, 45)
        code.forEachIndexed { y, row -> row.forEachIndexed { x, c -> if (c == '1') g.fillRect(x, y, 1, 1) } }
        g.dispose()
        return ByteArray(stride * 720) { i ->
            val x = i % stride
            if (x >= 1280) return@ByteArray 0
            val y = i / stride
            var sum = 0
            for (dy in -1..1) for (dx in -1..1) sum += image.raster.getSample((x + dx).coerceIn(0, 1279), (y + dy).coerceIn(0, 719), 0)
            (sum / 9 + random.nextInt(-12, 13)).coerceIn(0, 255).toByte()
        }
    }

    /** A camera gives many pictures a second and a hand is never still, so one of the first few has to do. */
    @Test fun `reads the code the fake frame shows`() {
        val text = "http://photoframe.local/#c=000042"
        val code = drawn(text)
        val reader = CodeReader()
        val random = Random(7)
        var most = 0
        for (pixels in listOf(4.0, 6.0, 8.0, 12.0, 16.0)) for (degrees in 0 until 360 step 30) {
            val stride = if (degrees == 0) 1344 else 1280 // some phones leave a gap after each row
            val needed = (1..5).firstOrNull { reader.read(photo(code, pixels, degrees.toDouble(), stride, random), stride, 1280, 720)?.also { got -> assertEquals(text, got) } != null }
            most = maxOf(most, needed ?: fail("not read: $pixels pixels per square, turned $degrees"))
        }
        println("At most $most pictures were needed")
        assertNull("only a wall", reader.read(ByteArray(1280 * 720) { 110 }, 1280, 1280, 720))
    }

    private fun fail(why: String): Nothing = throw AssertionError(why)
}
