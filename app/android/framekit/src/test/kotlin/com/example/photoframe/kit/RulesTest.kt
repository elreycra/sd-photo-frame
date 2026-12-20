package com.example.photoframe.kit

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** Every worked example of app/shared/vectors.json. */
class RulesTest {
    private val v = Vectors.shared
    private val screen = Screen()

    private fun assertBox(name: String, want: Box, got: Box, slack: Double) {
        assertEquals(name, want.cx, got.cx, slack)
        assertEquals(name, want.cy, got.cy, slack)
        assertEquals(name, want.w, got.w, slack)
        assertEquals(name, want.h, got.h, slack)
    }

    @Test fun `the file holds examples`() {
        assertTrue(v.geometry.size >= 17 && v.suggestions.size >= 16 && v.colours.size >= 9 && v.placing.size >= 16)
    }

    @Test fun `screen and limit`() {
        assertEquals(listOf(screen.width, screen.height), v.screen)
        assertEquals(Geometry.LONGEST_SIDE, v.limit)
    }

    /** If this fails, the shared look has changed: copy its numbers into FrameLook. */
    @Test fun `the frame is drawn as agreed`() {
        val look = read<SharedLook>("frame-look.json")
        fun shape(size: List<Double>, corner: Double = 0.0) = FrameLook.Shape(size[0], size[1], corner)
        fun colour(text: String) = text.removePrefix("#").toInt(16)
        assertEquals(look.layers.map { FrameLook.Layer(it.name, shape(it.size, it.corner), colour(it.light), colour(it.dark)) }, FrameLook.layers)
        assertEquals(shape(look.window.size, look.window.corner), FrameLook.window)
        assertEquals(shape(look.picture), FrameLook.picture)
    }

    @Test fun crops() {
        for (c in v.geometry) {
            val photo = c.photo.size2()
            val r = c.recipe.recipe()
            assertBox(c.name, c.box.box(), Geometry.fitBox(photo, r), 1e-6)
            val back = Geometry.transform(photo, r, 1.0, 1.0).inverted()
            for (p in c.points) {
                val q = back.apply(p.picture[0], p.picture[1])
                assertEquals(c.name, p.photo[0], q.x, 1e-4)
                assertEquals(c.name, p.photo[1], q.y, 1e-4)
            }
            val size = Geometry.pictureSize(photo, r, screen, Geometry.LONGEST_SIDE)
            assertEquals(c.name, c.size.size2(), size)
            assertEquals(c.name, c.fullSize.size2(), Geometry.pictureSize(photo, r, screen, null))
            assertEquals(c.name, c.placed.rect(), Geometry.place(size, screen.size(r.way)))
        }
    }

    @Test fun placing() {
        for (p in v.placing) assertEquals(p.placed.rect(), Geometry.place(p.size.size2(), p.screen.size2()))
    }

    @Test fun suggestions() {
        for (s in v.suggestions) {
            val r = Geometry.suggest(s.photo.size2(), s.way, screen)
            assertEquals(s.shape, r.shape)
            assertBox("${s.photo}", s.box.box(), r.box, 1e-9)
        }
    }

    @Test fun colours() {
        for (c in v.colours) {
            val m = ColourMatrix(c.light)
            m.rows.flatten().zip(c.matrix.flatten()).forEach { (mine, theirs) -> assertEquals(theirs, mine, 1e-9) }
            for (s in c.samples) assertEquals(s.out, m.apply(s.input))
        }
    }
}
