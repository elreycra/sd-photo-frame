package com.example.photoframe.screens

import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.example.photoframe.home.FrameLink
import com.example.photoframe.kit.FrameRefused
import com.example.photoframe.kit.FrameSettings
import java.io.IOException
import java.util.TimeZone
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

/** The settings of the frame. Saving goes on when the person leaves the screen right after a change. */
@Stable
class SettingsModel(private val link: FrameLink, private val scope: CoroutineScope) {
    /** What is on the screen. Null until the frame has told. */
    var now by mutableStateOf<FrameSettings?>(null)
        private set
    var failed by mutableStateOf(false)
        private set
    /** The frame does not know the name of this phone's time zone, so it kept the one it had. */
    var unknownTimeZone by mutableStateOf(false)
        private set

    /** What the frame has. */
    private var saved: FrameSettings? = null
    private var saving: Job? = null

    /** Asks the frame, unless a change is on its way there. */
    fun load() {
        if (saving?.isActive == true) return
        scope.launch {
            val answer = try {
                link.api?.settings()
            } catch (_: IOException) { // it is asked again when the frame is back
                null
            } ?: return@launch
            if (saving?.isActive == true) return@launch
            saved = answer
            now = answer
        }
    }

    fun change(to: FrameSettings) {
        now = to
        saving?.cancel()
        saving = scope.launch {
            delay(500) // so typing a name is one change
            save(to)
        }
    }

    private suspend fun save(wanted: FrameSettings) {
        val old = saved ?: return
        val name = wanted.name?.trim()
        if (name.isNullOrEmpty()) return // still typing
        var new = wanted.copy(name = name)
        if (new.schedule != old.schedule) new = new.copy(timeZone = TimeZone.getDefault().id)
        if (new == old) return
        try {
            // Counted from what the frame last said, so a change that was cut off is sent again.
            val changes = new.changesFrom(old)
            val api = link.api ?: return
            unknownTimeZone = false
            saved = try {
                api.change(changes)
            } catch (e: FrameRefused) {
                if (e.code != "bad_request" || changes.timeZone == null) throw e
                api.change(changes.copy(timeZone = null)).also { unknownTimeZone = true }
            }
            failed = false
            link.check()
        } catch (_: IOException) {
            failed = true
            now = old
        }
    }

    fun forget() {
        saving?.cancel()
        saved = null
        now = null
        failed = false
        unknownTimeZone = false
    }
}
