package com.example.photoframe

import android.content.ContentResolver
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import androidx.core.content.IntentCompat
import com.example.photoframe.ui.PhotoFrameTheme

class MainActivity : ComponentActivity() {
    private val app: AppModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)
        // After being closed by Android, or from the list of recent apps, the old intent comes once more.
        if (savedInstanceState == null && intent.flags and Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY == 0) take(intent)
        // A link holds a key, so the activity does not keep it.
        if (intent.action != Intent.ACTION_MAIN) intent = Intent(Intent.ACTION_MAIN)
        setContent { PhotoFrameTheme { App(app) } }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        take(intent)
    }

    private fun take(new: Intent) {
        val link = new.data
        when (new.action) {
            Intent.ACTION_VIEW -> if (link != null) app.opened(link.toString())
            Intent.ACTION_SEND, Intent.ACTION_SEND_MULTIPLE -> {
                // Only what another app offers. A "file:" address could point into this app's own storage.
                val shared = IntentCompat.getParcelableArrayListExtra(new, Intent.EXTRA_STREAM, Uri::class.java)
                    ?: listOfNotNull(IntentCompat.getParcelableExtra(new, Intent.EXTRA_STREAM, Uri::class.java))
                app.add(shared.filter { it.scheme == ContentResolver.SCHEME_CONTENT })
            }
        }
    }
}
