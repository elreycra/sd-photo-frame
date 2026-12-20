package com.example.photoframe.screens

import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.example.photoframe.AppModel
import com.example.photoframe.Place
import com.example.photoframe.R
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.Box
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FrameLook
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.QueuedPhoto
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Sending
import com.example.photoframe.kit.Stage
import com.example.photoframe.ui.FrameView
import com.example.photoframe.ui.IconAndText
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling
import com.example.photoframe.ui.SmallPhoto
import java.io.IOException

/** The first screen once a frame is joined: choose photos, or look at the frame. */
@Composable
fun StartScreen(app: AppModel, link: LinkState, photos: List<QueuedPhoto>, sending: Sending, pick: () -> Unit) {
    var newest by remember { mutableStateOf<SmallPhoto?>(null) }
    LaunchedEffect(link.status?.card?.photos) {
        val api = app.link.api ?: return@LaunchedEffect
        val count = link.status?.card?.photos ?: return@LaunchedEffect // keep the last one while the frame is away
        newest = try {
            val first = if (count == 0) null else api.photos(limit = 1).photos.firstOrNull()
            first?.let { p -> app.library.thumb(p.id, api)?.let { SmallPhoto(it, PixelSize(p.width.coerceAtLeast(1), p.height.coerceAtLeast(1))) } }
        } catch (_: IOException) {
            newest
        }
    }
    ScreenFrame(link.joined?.name.orEmpty(), onBack = null) {
        Scrolling {
            FrameView(
                newest, Recipe(shape = CropShape.Whole, way = link.hangs, box = Box.whole), link.screen,
                Modifier.padding(bottom = 10.dp).height(250.dp).aspectRatio(FrameLook.shape(link.hangs).toFloat()),
            )
            if (link.refused || sending.needsJoin) JoinAgainNotice(app) else Reach(link.atHome)

            LargeButton(stringResource(R.string.choose_photos), pick, icon = R.drawable.ic_photos, kind = Kind.Main)
            val choosing = photos.count { it.stage == Stage.Choosing }
            if (choosing > 0) LargeButton(stringResource(R.string.to_send_count, choosing), { app.go(Place.ToSend) }, icon = R.drawable.ic_photos)
            val sent = photos.filter { it.stage != Stage.Choosing }
            if (sent.isNotEmpty()) {
                val waiting = sent.count { it.stage == Stage.Waiting }
                val words = when {
                    waiting > 0 -> stringResource(R.string.sending_count, waiting)
                    sent.all { it.stage == Stage.Done } -> stringResource(R.string.all_sent)
                    else -> stringResource(R.string.some_not_sent)
                }
                LargeButton(words, { app.go(Place.Sending) }, icon = R.drawable.ic_send)
            }
            LargeButton(stringResource(R.string.on_frame_title), { app.go(Place.Frame) }, icon = R.drawable.ic_frame)
        }
    }
}

@Composable
private fun Reach(atHome: Boolean) =
    if (atHome) IconAndText(R.drawable.ic_check, stringResource(R.string.ready)) else Notice(stringResource(R.string.away_start), icon = R.drawable.ic_away)

@Composable
fun JoinAgainNotice(app: AppModel) = Notice(
    stringResource(R.string.join_again_text), icon = R.drawable.ic_warning, button = stringResource(R.string.join_again),
) { app.go(Place.JoinAgain) }
