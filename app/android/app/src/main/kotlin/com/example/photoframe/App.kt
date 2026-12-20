package com.example.photoframe

import android.Manifest
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.PickVisualMediaRequest
import androidx.activity.result.contract.ActivityResultContracts.PickMultipleVisualMedia
import androidx.activity.result.contract.ActivityResultContracts.PickVisualMedia
import androidx.activity.result.contract.ActivityResultContracts.RequestPermission
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.saveable.rememberSaveableStateHolder
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.repeatOnLifecycle
import com.example.photoframe.background.SendService
import com.example.photoframe.background.moving
import com.example.photoframe.editor.EditorScreen
import com.example.photoframe.kit.Stage
import com.example.photoframe.screens.AwayScreen
import com.example.photoframe.screens.ConnectedScreen
import com.example.photoframe.screens.FrameScreen
import com.example.photoframe.screens.InviteScreen
import com.example.photoframe.screens.JoinScreen
import com.example.photoframe.screens.SendingScreen
import com.example.photoframe.screens.SettingsScreen
import com.example.photoframe.screens.StartScreen
import com.example.photoframe.screens.ToSendScreen
import com.example.photoframe.screens.TurnScreen
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling

@Composable
fun App(app: AppModel) {
    val link by app.link.state.collectAsStateWithLifecycle()
    val photos by app.list.photos.collectAsStateWithLifecycle()
    val sending by app.list.sending.collectAsStateWithLifecycle()
    val picker = rememberLauncherForActivityResult(PickMultipleVisualMedia()) {
        if (app.place == Place.Connected) app.only() // it has done its work, also when nothing was picked
        app.add(it)
    }
    val pick = { picker.launch(PickVisualMediaRequest(PickVisualMedia.ImageOnly)) }

    val notes = rememberLauncherForActivityResult(RequestPermission()) { }
    val send = {
        app.send()
        if (app.shouldAskForNotes()) notes.launch(Manifest.permission.POST_NOTIFICATIONS)
    }
    val context = LocalContext.current
    val moving = moving(photos, sending)

    // Look for the frame while the app is open, and send what waits as soon as it is opened.
    val owner = LocalLifecycleOwner.current
    LaunchedEffect(owner, link.loaded) {
        if (!link.loaded) return@LaunchedEffect
        owner.repeatOnLifecycle(Lifecycle.State.STARTED) {
            app.list.wake()
            app.link.watch()
        }
    }
    // Started while the app is on the screen, so it may go on after that.
    LaunchedEffect(owner, moving) {
        if (moving) owner.repeatOnLifecycle(Lifecycle.State.RESUMED) { SendService.start(context) }
    }

    if (!link.loaded) {
        Box(Modifier.fillMaxSize().background(MaterialTheme.colorScheme.background))
        return
    }
    val screens = rememberSaveableStateHolder()
    val invitation = app.invitation
    if (invitation != null) {
        BackHandler(onBack = app::closeInvitation)
        InviteScreen(app, link, invitation)
        return
    }
    val place = if (link.connected) app.place else null
    BackHandler(enabled = place != null, onBack = app::back)
    val here = place ?: if (link.connected) "start" else "join"
    LaunchedEffect(here) { // joining starts at the beginning the next time
        for (join in listOf("join", Place.JoinAgain, Place.NewInvite)) if (here != join) screens.removeState(join)
    }
    screens.SaveableStateProvider(here) {
        when (place) {
            null -> if (!link.connected) JoinScreen(app, again = false, ready = photos.count { it.stage == Stage.Choosing }) else StartScreen(app, link, photos, sending, pick)
            Place.Turn -> TurnScreen(app, link)
            Place.Connected -> ConnectedScreen(app, link, photos, pick)
            Place.ToSend -> ToSendScreen(app, link, photos, pick, send)
            Place.Editor -> Editor(app)
            Place.Sending -> SendingScreen(app, link, photos, sending)
            Place.Frame -> FrameScreen(app, link)
            Place.Away -> AwayScreen(app, link)
            Place.Settings -> SettingsScreen(app, link)
            Place.JoinAgain -> JoinScreen(app, again = true, cancel = app::back)
            Place.NewInvite -> JoinScreen(app, again = true, invite = true, cancel = app::back)
        }
    }
}

@Composable
private fun Editor(app: AppModel) {
    val state = app.editor
    when {
        state != null -> EditorScreen(state, onCancel = { app.closeEditor(null) }, onDone = app::closeEditor)
        app.editorFailed -> ScreenFrame("", { app.closeEditor(null) }) { Scrolling { Body(stringResource(R.string.not_readable)) } }
        else -> Box(Modifier.fillMaxSize().background(MaterialTheme.colorScheme.background), Alignment.Center) { CircularProgressIndicator() }
    }
}
