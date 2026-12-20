package com.example.photoframe

import android.content.Intent
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import com.example.photoframe.ui.PhotoFrameTheme

class MainActivity : ComponentActivity() {
    private val app: AppModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)
        // After being closed by Android, or from the list of recent apps, the old intent comes once more.
        if (savedInstanceState == null && intent.flags and Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY == 0) take(intent)
        setContent { PhotoFrameTheme { App(app) } }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        take(intent)
    }

    private fun take(new: Intent) {
        val link = new.data
        // The link holds a key, so the activity does not keep it.
        intent = Intent(Intent.ACTION_MAIN)
        if (new.action == Intent.ACTION_VIEW && link != null) app.opened(link.toString())
    }
}
