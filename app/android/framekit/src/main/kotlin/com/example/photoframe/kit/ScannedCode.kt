package com.example.photoframe.kit

import com.google.zxing.Binarizer
import com.google.zxing.BinaryBitmap
import com.google.zxing.DecodeHintType
import com.google.zxing.PlanarYUVLuminanceSource
import com.google.zxing.ReaderException
import com.google.zxing.common.GlobalHistogramBinarizer
import com.google.zxing.common.HybridBinarizer
import com.google.zxing.qrcode.QRCodeReader
import com.google.zxing.qrcode.decoder.ErrorCorrectionLevel
import com.google.zxing.qrcode.encoder.Encoder

/** What the code on the frame holds: http://<host of the frame>/#c=<the 6 digits>. */
data class ScannedCode(val address: FrameAddress, val digits: String) {
    companion object {
        private val shape = Regex("""(?i:http)://([A-Za-z0-9.-]+)(?::([0-9]{1,5}))?/?#c=([0-9]{6})""")

        /** Null for every other code, and for addresses that are not inside a home. */
        fun read(text: String): ScannedCode? {
            val (host, port, digits) = shape.matchEntire(text)?.destructured ?: return null
            val address = FrameAddress.parse(if (port.isEmpty()) host else "$host:$port") ?: return null
            return if (address.isLocal) ScannedCode(address, digits) else null
        }
    }
}

/** Finds a code in a picture of the camera. For one thread at a time. */
class CodeReader {
    private val reader = QRCodeReader()
    private val hints = mapOf(DecodeHintType.TRY_HARDER to true)

    /** [light] is the brightness of every pixel, with [rowStride] bytes from one row to the next. */
    fun read(light: ByteArray, rowStride: Int, width: Int, height: Int): String? {
        val source = PlanarYUVLuminanceSource(light, rowStride, height, 0, 0, width, height, false)
        // Two ways to tell black from white: piece by piece, for uneven light, and for the picture as a whole.
        return find(HybridBinarizer(source)) ?: find(GlobalHistogramBinarizer(source))
    }

    private fun find(way: Binarizer): String? = try {
        reader.decode(BinaryBitmap(way), hints).text
    } catch (_: ReaderException) {
        null
    } finally {
        reader.reset()
    }
}

/** A code to scan, drawn by the app itself, so that an invite never goes to a website. True is black. */
fun codeFor(text: String): List<BooleanArray> {
    val code = Encoder.encode(text, ErrorCorrectionLevel.M).matrix
    return List(code.height) { y -> BooleanArray(code.width) { x -> code[x, y] == 1.toByte() } }
}
