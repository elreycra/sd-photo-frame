package com.example.photoframe.kit

import java.nio.ByteBuffer
import java.security.SecureRandom
import java.time.Instant
import java.time.temporal.ChronoUnit
import java.util.Base64
import javax.crypto.Cipher
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.SecretKeySpec
import kotlinx.serialization.json.Json

/** What is sent along with a picture, at home and to the mailbox. Empty fields are left out. */
internal fun fieldsOf(takenAt: Instant?): String =
    Json.encodeToString(buildMap { if (takenAt != null) put("takenAt", takenAt.truncatedTo(ChronoUnit.SECONDS).toString()) })

/** Section 5 of docs/interfaces.md: AES-256-GCM, so that only the frame can open a photo. */
object Seal {
    private const val VERSION: Byte = 1
    private const val IV = 12
    private const val TAG = 16
    private val random = SecureRandom()

    /** Each call uses a new [iv]. Using one twice with the same key would break the encryption. */
    fun item(key: String, json: String, jpeg: ByteArray, iv: ByteArray = ByteArray(IV).also(random::nextBytes)): ByteArray {
        require(iv.size == IV)
        val fields = json.toByteArray()
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.ENCRYPT_MODE, SecretKeySpec(Base64.getUrlDecoder().decode(key), "AES"), GCMParameterSpec(TAG * 8, iv))
        cipher.updateAAD(byteArrayOf(VERSION))
        val plain = ByteBuffer.allocate(4 + fields.size + jpeg.size).putInt(fields.size).put(fields).put(jpeg).apply { flip() }
        val item = ByteBuffer.allocate(1 + IV + plain.remaining() + TAG).put(VERSION).put(iv)
        cipher.doFinal(plain, item)
        return item.array()
    }
}
