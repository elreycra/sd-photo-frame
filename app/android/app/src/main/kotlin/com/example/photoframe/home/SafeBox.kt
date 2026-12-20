package com.example.photoframe.home

import android.annotation.SuppressLint
import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import java.security.GeneralSecurityException
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/**
 * Keeps one secret, the token of the frame or the invite. It is encrypted with a key that the Android Keystore made and
 * never gives out, so a copy of the app's files is of no use on another phone.
 */
@SuppressLint("ApplySharedPref") // a token that is not on the disk yet could get lost, and nobody waits for this
class SafeBox(context: Context, private val name: String) {
    private val prefs = context.getSharedPreferences(name, Context.MODE_PRIVATE)

    /** [owner] is what the secret belongs to. It opens only with the same one. */
    fun save(owner: String, secret: String) {
        val c = Cipher.getInstance(KIND)
        c.init(Cipher.ENCRYPT_MODE, key() ?: newKey())
        c.updateAAD(owner.toByteArray())
        val bytes = c.iv + c.doFinal(secret.toByteArray())
        prefs.edit().clear().putString(owner, Base64.encodeToString(bytes, Base64.NO_WRAP)).commit()
    }

    /** Null when there is none, or when this phone was filled from a backup of another one. */
    fun read(owner: String): String? {
        val bytes = Base64.decode(prefs.getString(owner, null) ?: return null, Base64.NO_WRAP)
        return try {
            val c = Cipher.getInstance(KIND)
            c.init(Cipher.DECRYPT_MODE, key() ?: return null, GCMParameterSpec(128, bytes, 0, IV))
            c.updateAAD(owner.toByteArray())
            String(c.doFinal(bytes, IV, bytes.size - IV))
        } catch (_: GeneralSecurityException) {
            null
        }
    }

    fun clear() {
        prefs.edit().clear().commit()
        store().deleteEntry(alias)
    }

    private fun store() = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
    private val alias get() = "frame-$name"
    private fun key() = store().getKey(alias, null) as SecretKey?

    private fun newKey(): SecretKey = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore").run {
        init(
            KeyGenParameterSpec.Builder(alias, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256).build(),
        )
        generateKey()
    }

    private companion object {
        const val KIND = "AES/GCM/NoPadding"
        const val IV = 12
    }
}
