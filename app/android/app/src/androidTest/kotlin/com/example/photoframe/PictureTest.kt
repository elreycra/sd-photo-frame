package com.example.photoframe

import android.graphics.Bitmap
import android.media.ExifInterface
import androidx.test.ext.junit.runners.AndroidJUnit4
import com.example.photoframe.kit.Box
import com.example.photoframe.kit.ColourMatrix
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.Geometry
import com.example.photoframe.kit.JpegInfo
import com.example.photoframe.kit.Light
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Screen
import com.example.photoframe.photo.PhotoSource
import com.example.photoframe.photo.PictureError
import com.example.photoframe.photo.PictureMaker
import java.io.File
import java.time.ZoneId
import org.json.JSONArray
import org.json.JSONObject
import org.junit.After
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

/** The promise of the editor: what you see is what the frame shows. */
@RunWith(AndroidJUnit4::class)
class PictureTest {
    private val screen = Screen()
    private val out = File(phone.cacheDir, "finished.jpg")
    private val plenty = 4_000_000_000L

    private class Crop(val name: String, val photo: PixelSize, val recipe: Recipe)

    private fun JSONArray.box() = Box(getDouble(0), getDouble(1), getDouble(2), getDouble(3))

    private val crops: List<Crop> by lazy {
        val all = JSONObject(asset("vectors.json").decodeToString()).getJSONArray("geometry")
        (0 until all.length()).map { all.getJSONObject(it) }.map { c ->
            val r = c.getJSONObject("recipe")
            Crop(
                c.getString("name"), PixelSize(c.getJSONArray("photo").getInt(0), c.getJSONArray("photo").getInt(1)),
                Recipe(
                    r.getInt("turns"), r.getDouble("tilt"), CropShape.entries.first { it.name.lowercase() == r.getString("shape") },
                    FrameWay.entries.first { it.name.lowercase() == r.getString("way") }, r.getJSONArray("box").box(),
                ),
            )
        }
    }

    @After fun tidy() {
        phone.cacheDir.listFiles()?.forEach { it.delete() }
    }

    /** Every example of the shared file, plus colour, drawn both ways and compared. */
    @Test fun finishedPictureMatchesThePreview() {
        val files = HashMap<PixelSize, File>()
        var compared = 0
        for (c in crops.filter { it.photo.width in 1000..4032 }) {
            val source = PhotoSource.open(files.getOrPut(c.photo) { TestPhoto.file(c.photo) })
            val small = source.load(2048)
            for (light in listOf(Light(), Light(10.0, 20.0, -30.0))) {
                val r = c.recipe.copy(light = light)
                val on = screen.size(r.way)
                val finished = PictureMaker.finish(source, r, screen, false, plenty, out)
                val real = showOnFrame(decode(out), on)

                // The editor draws from a small copy, straight at the size on the screen.
                val place = Geometry.place(finished.size, on)
                val preview = showOnFrame(PictureMaker.draw(small, c.photo, r, place.size), on)

                val a = real.content()
                val b = preview.content()
                for ((x, y) in listOf(a.left to b.left, a.top to b.top, a.left + a.width to b.left + b.width, a.top + a.height to b.top + b.height)) {
                    assertEquals("${c.name}: borders", x.toDouble(), y.toDouble(), 1.0)
                }
                assertEquals(c.name, place.left.toDouble(), b.left.toDouble(), 1.0)
                assertEquals(c.name, place.width.toDouble(), b.width.toDouble(), 2.0)

                val colours = TestPhoto.dots.map { ColourMatrix(light).apply(it.colour) }
                val p = real.dots(colours)
                val q = preview.dots(colours)
                assertTrue("${c.name}: no dots seen", q.isNotEmpty())
                assertEquals(c.name, q.keys, p.keys)
                for (k in q.keys) {
                    assertEquals("${c.name}: dot $k", q.getValue(k).x, p.getValue(k).x, 1.0)
                    assertEquals("${c.name}: dot $k", q.getValue(k).y, p.getValue(k).y, 1.0)
                }
                val difference = real.difference(preview)
                assertTrue("${c.name}: average difference $difference of 255", difference < 2)
                compared++
            }
        }
        assertTrue("only $compared compared", compared >= 26)
    }

    /** Dots land where the shared maths says, so a mirrored or upside down picture cannot pass. */
    @Test fun dotsAreWhereTheyShouldBe() {
        val size = PixelSize(3000, 2000)
        val photo = TestPhoto.image(size)
        for (turns in 0..3) {
            val r = Recipe(turns, 5.0, CropShape.Whole, FrameWay.Landscape, Box.whole)
            val to = Geometry.pictureSize(size, r, screen, 1280)
            val found = Pixels(PictureMaker.draw(photo, size, r, to)).dots(TestPhoto.dots.map { it.colour })
            assertTrue(found.size > 3)
            val t = Geometry.transform(size, r, to.width.toDouble(), to.height.toDouble())
            for ((k, p) in found) {
                val want = t.apply(TestPhoto.dots[k].x * 3000, TestPhoto.dots[k].y * 2000)
                if (want.x < 60 || want.y < 60 || want.x > to.width - 60 || want.y > to.height - 60) continue
                assertEquals("turns $turns", want.x, p.x, 1.0)
                assertEquals("turns $turns", want.y, p.y, 1.0)
            }
        }
    }

    private fun check(name: String, file: File, size: PixelSize) {
        val before = file.readBytes()
        val source = PhotoSource.open(file)
        assertEquals(name, size, source.size)
        val r = Geometry.suggest(size, FrameWay.Landscape, screen)
        val finished = PictureMaker.finish(source, r, screen, false, plenty, out)
        val want = JpegInfo(finished.size, baseline = true, halfColour = true, hasLocation = false, rotation = 1)
        assertEquals(name, want, JpegInfo.read(out.readBytes()))
        assertTrue(finished.size.longest <= 2560)
        assertTrue(out.length() <= PictureMaker.NORMAL_BYTES)
        assertArrayEquals("the original must not change", before, file.readBytes())
        // Upright: the red dot is in the top left quarter.
        val red = Pixels(decode(out)).dots(listOf(TestPhoto.dots[0].colour)).getValue(0)
        val to = Geometry.transform(size, r, 1.0, 1.0).apply(0.2 * size.width, 0.25 * size.height)
        assertEquals(name, to.x, red.x / finished.size.width, 0.01)
        assertEquals(name, to.y, red.y / finished.size.height, 0.01)
    }

    @Test fun fileFollowsTheInterface() {
        val size = PixelSize(3024, 4032)
        for (rotation in listOf(ExifInterface.ORIENTATION_NORMAL, ExifInterface.ORIENTATION_ROTATE_90)) {
            check("JPEG $rotation", TestPhoto.file(size, rotation), size)
        }
        // Android never turns a PNG by its tag, and neither do the phone's own photo apps.
        check("PNG", TestPhoto.file(size, type = Bitmap.CompressFormat.PNG), size)
        val file = TestPhoto.file(size, ExifInterface.ORIENTATION_ROTATE_90)
        assertTrue("the test photo has a location", JpegInfo.read(file.readBytes())!!.hasLocation)
    }

    @Test fun heicFromAnIphoneWorks() = check("HEIC", TestPhoto.fromAsset("sideways.heic"), PixelSize(3024, 4032))

    @Test fun fortyEightMegapixelsAreShrunkWhileReading() {
        for (file in listOf(TestPhoto.fromAsset("48-megapixels.heic"), TestPhoto.file(PixelSize(8064, 6048)))) {
            check("48 megapixels", file, PixelSize(8064, 6048))
            val most = PhotoSource.open(file).load(3840) // what a normal picture needs
            assertEquals(3840, most.width)
            assertTrue("${most.allocationByteCount} bytes", most.allocationByteCount < 50_000_000)
        }
    }

    @Test fun fullSizeKeepsThePixels() {
        val size = PixelSize(8064, 6048)
        val source = PhotoSource.open(TestPhoto.fromAsset("48-megapixels.heic"))
        val r = Geometry.setShape(size, Geometry.suggest(size, FrameWay.Landscape, screen), CropShape.Whole, screen)
        val all = PictureMaker.finish(source, r, screen, true, plenty, out)
        assertEquals(PictureMaker.Finished(size, reduced = false), all)
        assertTrue(out.length() <= PictureMaker.FULL_BYTES)
        assertEquals(JpegInfo(size, true, true, false, 1), JpegInfo.read(out.readBytes()))

        val tight = PictureMaker.finish(source, r, screen, true, 300_000_000, out)
        assertTrue("a phone with little memory shrinks it and says so", tight.reduced)
        assertTrue(tight.size.longest in 2560 until 8064)
    }

    @Test fun dateIsRead() {
        val date = PhotoSource.open(TestPhoto.file(PixelSize(400, 300))).takenAt
        assertNotNull(date)
        assertEquals(18, date!!.atZone(ZoneId.systemDefault()).hour)
    }

    @Test fun somethingElseIsRefused() {
        val file = File.createTempFile("test", ".jpg", phone.cacheDir).apply { writeText("not a photo") }
        assertThrows(PictureError.NotAPhoto::class.java) { PhotoSource.open(file) }
        val cut = TestPhoto.file(PixelSize(1000, 800))
        cut.writeBytes(cut.readBytes().copyOf(600))
        assertThrows(PictureError.NotAPhoto::class.java) { PhotoSource.open(cut).load(500) }
        assertFalse(out.exists())
    }
}
