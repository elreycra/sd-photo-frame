package com.example.photoframe

import android.Manifest
import android.app.Application
import android.content.Context
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.os.bundleOf
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.SavedStateHandle
import androidx.lifecycle.viewModelScope
import com.example.photoframe.editor.EditorState
import com.example.photoframe.kit.FrameAddress
import com.example.photoframe.kit.History
import com.example.photoframe.kit.Invite
import com.example.photoframe.kit.PictureError
import com.example.photoframe.kit.QueuedPhoto
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Stage
import com.example.photoframe.photo.PhotoSource
import com.example.photoframe.screens.AwayModel
import com.example.photoframe.screens.FrameLibrary
import com.example.photoframe.screens.Invitation
import com.example.photoframe.screens.JoinModel
import com.example.photoframe.screens.SettingsModel
import com.example.photoframe.screens.TurnModel
import com.example.photoframe.ui.SmallPhoto
import java.io.IOException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json

/** Where the person is. The start screen is below all of them and not in the list. */
enum class Place { Turn, Connected, ToSend, Editor, Sending, Frame, Away, Settings, JoinAgain, NewInvite }

/** Photos being copied from the phone's library. */
data class Copying(val done: Int, val total: Int)

class AppModel(app: Application, private val saved: SavedStateHandle) : AndroidViewModel(app) {
    private val home = app as PhotoFrameApp
    val link = home.link
    val list = home.list
    val smallPhotos = home.smallPhotos
    val library = FrameLibrary(viewModelScope)
    val settings = SettingsModel(link, viewModelScope)
    val turning = TurnModel(link, viewModelScope)
    val away = AwayModel(link, viewModelScope, app)
    val joining = JoinModel(viewModelScope, link.trial, ::join, ::invited)
    val onWifi get() = home.network.onWifi

    private val path = mutableStateListOf<Place>()
    val place: Place? get() = path.lastOrNull()

    /** Shown above everything else until the person has answered. It holds a key, so it is not saved. */
    var invitation by mutableStateOf<Invitation?>(null)
        private set

    var copying by mutableStateOf<Copying?>(null)
        private set

    /** How many photos could not be read the last time. */
    var unreadable by mutableIntStateOf(0)
    var fullSize by mutableStateOf(false)

    /** Null while its photo is being read. */
    var editor by mutableStateOf<EditorState?>(null)
        private set
    var editorFailed by mutableStateOf(false)
        private set
    private var editing: String? = null

    init {
        // Back to the same place when Android closed the app in the meantime.
        saved.get<ArrayList<String>>("path")?.mapTo(path) { Place.valueOf(it) }
        fullSize = saved["fullSize"] ?: false
        saved.get<String>("editing")?.let { id ->
            open(id, saved.get<android.os.Bundle>("history")?.getString("history")?.let { Json.decodeFromString<History>(it) })
        }
        saved.setSavedStateProvider("history") { bundleOf("history" to editor?.let { Json.encodeToString(it.history) }) }
    }

    fun go(to: Place) {
        if (place != to) path += to
        savePath()
    }

    fun back() {
        path.removeLastOrNull()
        savePath()
    }

    /** Straight to one place, or to the start screen. */
    fun only(to: Place? = null) {
        path.clear()
        to?.let(path::add)
        savePath()
    }

    private fun savePath() {
        saved["path"] = ArrayList(path.map { it.name })
    }

    // Joining

    private suspend fun join(address: FrameAddress, digits: String) {
        val before = link.state.value
        if (!before.connected) only(Place.Turn) // shows as soon as there is a frame
        link.join(address, digits) { list.unsent > 0 }
        forgetFrame()
        if (place == Place.JoinAgain) if (before.joined == null) only(Place.Turn) else back()
        list.wake()
    }

    private fun forgetFrame() {
        library.forget()
        settings.forget()
        away.forget()
    }

    fun leave() {
        only()
        viewModelScope.launch {
            link.leave()
            forgetFrame()
        }
    }

    /** An invite was scanned, pasted or opened. */
    fun invited(invite: Invite) {
        viewModelScope.launch {
            link.state.first { it.loaded }
            // Another phone may have set up the mailbox of this very frame a moment ago.
            if (link.state.value.run { atHome && held == null }) link.check()
            val now = link.state.value
            invitation = when {
                !now.connected -> Invitation.Ask(invite)
                now.held?.invite?.sameBox(invite) == true -> {
                    link.accept(invite)
                    list.wake()
                    Invitation.UpToDate
                }
                else -> Invitation.Other(invite)
            }
        }
    }

    /** A link to this app was opened on the phone. */
    fun opened(link: String) = Invite.read(link, this.link.trial)?.let(::invited) ?: run { invitation = Invitation.Bad }

    /** The person said yes. */
    fun accept(invite: Invite) {
        viewModelScope.launch {
            link.accept(invite)
            forgetFrame()
            only(Place.Connected)
            invitation = null
            list.wake()
        }
    }

    fun closeInvitation() {
        if (invitation == Invitation.UpToDate && place == Place.NewInvite) back()
        invitation = null
    }

    // Picking

    private val toCopy = ArrayDeque<Uri>()

    /** Copies picked or shared photos one by one. A photo may have to come from the cloud first. */
    fun add(picked: List<Uri>) {
        if (picked.isEmpty()) return
        only(Place.ToSend)
        toCopy += picked
        copying?.let { // more were shared while the first ones are still being copied
            copying = it.copy(total = it.total + picked.size)
            return
        }
        copying = Copying(0, picked.size)
        unreadable = 0
        viewModelScope.launch {
            while (true) {
                val uri = toCopy.removeFirstOrNull() ?: break
                try {
                    list.add(link.state.value.hangs) { file ->
                        val from = home.contentResolver.openInputStream(uri) ?: throw IOException("Nothing to read")
                        from.use { input -> file.outputStream().use { input.copyTo(it) } }
                    }
                } catch (_: PictureError) {
                    unreadable++
                } catch (_: IOException) {
                    unreadable++
                } catch (_: SecurityException) { // it was deleted from the library in the meantime
                    unreadable++
                }
                copying = copying?.let { it.copy(done = it.done + 1) }
            }
            copying = null
        }
    }

    // Editing

    fun edit(photo: QueuedPhoto) {
        go(Place.Editor)
        open(photo.id, null)
    }

    private fun open(id: String, history: History?) {
        editing = id
        saved["editing"] = id
        editor = null
        editorFailed = false
        viewModelScope.launch {
            val photo = list[id]?.takeIf { it.stage == Stage.Choosing }
            val small = photo?.let {
                withContext(Dispatchers.IO) {
                    try {
                        SmallPhoto(PhotoSource.open(list.store.photo(id)).load(2048), it.size)
                    } catch (_: PictureError) {
                        null
                    }
                }
            }
            if (editing != id) return@launch
            if (small == null) {
                editorFailed = true
            } else {
                val state = link.state.value
                editor = EditorState(small, state.screen, if (state.connected) state.hangs else null, history ?: History(photo.suggested, photo.recipe))
            }
        }
    }

    /** Null means that nothing is kept. */
    fun closeEditor(result: Recipe?) {
        val id = editing
        if (id != null && result != null) list.edit(id, result)
        editing = null
        editor = null
        saved["editing"] = null
        back()
    }

    // Sending

    fun send() {
        list.sendChosen(fullSize)
        setKeepFullSize(false)
        only(Place.Sending)
    }

    private val notes = app.getSharedPreferences("notes", Context.MODE_PRIVATE)

    /** True once: the first time that somebody presses Send. Sending does not wait for the answer. */
    fun shouldAskForNotes(): Boolean {
        if (Build.VERSION.SDK_INT < 33 || notes.getBoolean("askedForNotes", false)) return false
        notes.edit().putBoolean("askedForNotes", true).apply()
        return home.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
    }

    fun setKeepFullSize(on: Boolean) {
        fullSize = on
        saved["fullSize"] = on
    }

    fun finished() {
        list.clearDone()
        only()
    }
}
