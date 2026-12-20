package com.example.photoframe.kit

import kotlin.random.Random
import kotlinx.serialization.json.Json
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class EditingTest {
    private val photo = PixelSize(4032, 3024)
    private val screen = Screen()

    private fun corners(r: Recipe): List<Point> {
        val back = Geometry.transform(photo, r, 1.0, 1.0).inverted()
        return listOf(back.apply(0.0, 0.0), back.apply(1.0, 0.0), back.apply(1.0, 1.0), back.apply(0.0, 1.0))
    }

    @Test fun `nothing ever shows outside the photo`() {
        val seed = Random.nextInt()
        val rng = Random(seed)
        fun way() = if (rng.nextBoolean()) FrameWay.Landscape else FrameWay.Portrait
        repeat(300) {
            var r = Geometry.suggest(photo, way(), screen)
            repeat(12) {
                r = when (rng.nextInt(8)) {
                    0 -> Geometry.turn(photo, r, screen)
                    1 -> r.copy(tilt = rng.nextDouble(-20.0, 20.0))
                    2 -> Geometry.pan(photo, r, rng.nextDouble(-2.0, 2.0), rng.nextDouble(-2.0, 2.0))
                    3 -> Geometry.setZoom(photo, r, rng.nextDouble(0.5, 12.0), screen)
                    4 -> Geometry.setWay(photo, r, way(), screen)
                    5 -> Geometry.setShape(photo, r, CropShape.entries.random(rng), screen)
                    else -> Geometry.resize(photo, r, rng.nextInt(-1, 2), rng.nextInt(-1, 2), rng.nextDouble(-3000.0, 3000.0), rng.nextDouble(-3000.0, 3000.0))
                }
            }
            for (p in corners(r)) {
                assertTrue("seed $seed: $r $p", p.x > -0.01 && p.y > -0.01 && p.x < 4032.01 && p.y < 3024.01)
            }
            if (r.shape == CropShape.Fill) {
                val s = Geometry.pictureSize(photo, r, screen, 2560)
                val f = screen.size(r.way)
                assertEquals("seed $seed", s.width * f.height, s.height * f.width)
                val b = Geometry.fitBox(photo, r)
                assertEquals("seed $seed", f.width.toDouble() / f.height, b.w / b.h, 1e-9)
            }
        }
    }

    @Test fun `straightening and going back gives the first crop`() {
        val r = Geometry.suggest(photo, FrameWay.Landscape, screen)
        val before = Geometry.fitBox(photo, r)
        assertTrue(Geometry.fitBox(photo, r.copy(tilt = 12.0)).w < before.w)
        assertEquals(before, Geometry.fitBox(photo, r.copy(tilt = 12.0).copy(tilt = 0.0)))
    }

    @Test fun `four turns come back to the same picture`() {
        val r = Recipe(shape = CropShape.Free, way = FrameWay.Landscape, box = Box(0.3, 0.6, 0.2, 0.5))
        var t = r
        repeat(4) { t = Geometry.turn(photo, t, screen) }
        assertEquals(0, t.turns)
        assertEquals(r.box.cx, t.box.cx, 1e-12)
        assertEquals(r.box.cy, t.box.cy, 1e-12)
        assertEquals(r.box.w, t.box.w, 1e-12)
    }

    @Test fun `pan follows the finger`() {
        val r = Geometry.setZoom(photo, Geometry.suggest(photo, FrameWay.Landscape, screen), 3.0, screen).copy(tilt = 8.0)
        val before = Geometry.transform(photo, r, 1280.0, 800.0).apply(2000.0, 1400.0)
        val after = Geometry.transform(photo, Geometry.pan(photo, r, 100.0 / 1280, -50.0 / 800), 1280.0, 800.0).apply(2000.0, 1400.0)
        assertEquals(100.0, after.x - before.x, 1e-6)
        assertEquals(-50.0, after.y - before.y, 1e-6)
    }

    @Test fun `resize keeps the opposite corner`() {
        val r = Recipe(tilt = 10.0, shape = CropShape.Free, way = FrameWay.Landscape, box = Box(0.5, 0.5, 0.4, 0.4))
        val before = corners(r)[0]
        val after = corners(Geometry.resize(photo, r, 1, 1, 300.0, 9000.0))[0]
        assertEquals(before.x, after.x, 0.01)
        assertEquals(before.y, after.y, 0.01)
    }

    @Test fun `undo and start again`() {
        val start = Geometry.suggest(photo, FrameWay.Landscape, screen)
        var h = History(start)
        assertFalse(h.canUndo || h.canReset)
        h = h.commit(start)
        assertFalse("no change, nothing to undo", h.canUndo)
        val turned = Geometry.turn(photo, start, screen)
        val bright = turned.copy(light = Light(brightness = 30.0))
        h = h.commit(turned).commit(bright).undo()
        assertEquals(turned, h.current)
        h = h.commit(bright).reset()
        assertEquals(start, h.current)
        assertFalse(h.canReset)
        assertEquals("start again can be undone", bright, h.undo().current)
    }

    @Test fun `a recipe is saved with the words of the rules`() {
        val r = Recipe(1, 2.5, CropShape.Free, FrameWay.Portrait, Box(0.1, 0.2, 0.3, 0.4), Light(1.0, 2.0, 3.0))
        val text = Json.encodeToString(Recipe.serializer(), r)
        assertTrue(text, text.contains("\"free\"") && text.contains("\"portrait\""))
        assertEquals(r, Json.decodeFromString(Recipe.serializer(), text))
    }

    @Test fun `something else is not a JPEG`() {
        assertEquals(null, JpegInfo.read("not a photo".toByteArray()))
        assertEquals(null, JpegInfo.read(ByteArray(0)))
    }
}
