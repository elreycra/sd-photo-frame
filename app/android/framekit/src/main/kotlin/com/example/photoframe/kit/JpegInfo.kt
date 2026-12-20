package com.example.photoframe.kit

/** Reads the first part of a JPEG to check it against section 2 of the interfaces. */
data class JpegInfo(
    val size: PixelSize,
    val baseline: Boolean,
    /** 4:2:0, the only kind the frame promises to show. */
    val halfColour: Boolean,
    val hasLocation: Boolean,
    /** The rotation tag. 1 means nothing left to turn. */
    val rotation: Int,
) {
    companion object {
        private val sizeMarkers = setOf(0xC0, 0xC1, 0xC2, 0xC3, 0xC5, 0xC6, 0xC7, 0xC9, 0xCA, 0xCB, 0xCD, 0xCE, 0xCF)

        /** Null when this is not a JPEG. */
        fun read(d: ByteArray): JpegInfo? {
            fun at(i: Int) = d[i].toInt() and 0xFF
            fun two(i: Int) = at(i) shl 8 or at(i + 1)
            if (d.size <= 4 || at(0) != 0xFF || at(1) != 0xD8) return null
            var location = false
            var rotation = 1
            var i = 2
            while (i + 4 <= d.size && at(i) == 0xFF) {
                val marker = at(i + 1)
                val length = two(i + 2)
                val body = i + 4
                val end = i + 2 + length
                if (length < 2 || end > d.size) return null
                if (marker in sizeMarkers) {
                    if (length < 8) return null
                    val parts = at(body + 5)
                    if (end < body + 6 + parts * 3) return null
                    return JpegInfo(
                        size = PixelSize(two(body + 3), two(body + 1)),
                        baseline = marker == 0xC0,
                        halfColour = parts == 3 && (0..2).map { at(body + 7 + it * 3) } == listOf(0x22, 0x11, 0x11),
                        hasLocation = location, rotation = rotation,
                    )
                }
                if (marker == 0xE1) {
                    val exif = Exif(d.copyOfRange(body, end))
                    location = location || exif.hasLocation
                    rotation = exif.rotation ?: rotation
                }
                i = end
            }
            return null
        }
    }

    private class Exif(d: ByteArray) {
        var hasLocation = false
        var rotation: Int? = null

        init {
            if (d.size > 14 && d.copyOfRange(0, 6).contentEquals("Exif\u0000\u0000".toByteArray())) {
                val t = d.copyOfRange(6, d.size)
                val little = t[0].toInt() == 0x49
                fun n(at: Int, count: Int): Int {
                    if (at < 0 || at + count > t.size) return 0
                    val bytes = t.copyOfRange(at, at + count).let { if (little) it.reversedArray() else it }
                    return bytes.fold(0) { sum, b -> sum shl 8 or (b.toInt() and 0xFF) }
                }
                val table = n(4, 4)
                for (k in 0 until n(table, 2)) {
                    val entry = table + 2 + k * 12
                    if (n(entry, 2) == 0x8825) hasLocation = true
                    if (n(entry, 2) == 0x0112) rotation = n(entry + 8, 2)
                }
            }
        }
    }
}
