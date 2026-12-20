package com.example.photoframe.screens

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.itemsIndexed
import androidx.compose.foundation.selection.toggleable
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.produceState
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import com.example.photoframe.AppModel
import com.example.photoframe.R
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.QueuedPhoto
import com.example.photoframe.kit.Screen
import com.example.photoframe.kit.Stage
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.FrameView
import com.example.photoframe.ui.IconAndText
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.largeText
import com.example.photoframe.ui.lowScreen

/** A photo of the waiting list, drawn as it will look on the frame. */
@Composable
fun QueuedPicture(app: AppModel, photo: QueuedPhoto, screen: Screen, modifier: Modifier = Modifier) {
    val small by produceState(app.smallPhotos.ready(photo.id), photo.id) {
        if (value == null) value = app.smallPhotos.get(photo.id, app.list.store.photo(photo.id))
    }
    FrameView(small, photo.recipe, screen, modifier)
}

/** Each photo as it will look on the frame, the suggested crop already applied. */
@Composable
fun ToSendScreen(app: AppModel, link: LinkState, all: List<QueuedPhoto>, pick: () -> Unit, sendAll: () -> Unit) {
    val photos = all.filter { it.stage == Stage.Choosing }
    val copying = app.copying
    ScreenFrame(
        stringResource(R.string.to_send_title), app::back,
        action = { TextButton(pick, Modifier.heightIn(min = 48.dp), enabled = copying == null) { Text(stringResource(R.string.add), maxLines = 1) } },
        bottom = {
            val size = @Composable { modifier: Modifier ->
                if (link.atHome) {
                    FullSizeSwitch(app, modifier)
                } else if (app.fullSize) {
                    IconAndText(R.drawable.ic_info, stringResource(R.string.full_size_waits), modifier)
                }
            }
            val send = @Composable { modifier: Modifier ->
                LargeButton(
                    pluralStringResource(R.plurals.send, photos.size.coerceAtLeast(1), photos.size), sendAll, modifier,
                    icon = R.drawable.ic_send, kind = Kind.Main, enabled = photos.isNotEmpty() && copying == null,
                )
            }
            if (lowScreen()) {
                Row(Modifier.fillMaxWidth(), Arrangement.spacedBy(20.dp), Alignment.CenterVertically) {
                    size(Modifier.weight(1f))
                    send(Modifier.weight(1f))
                }
            } else {
                size(Modifier.fillMaxWidth())
                send(Modifier)
            }
        },
    ) {
        LazyVerticalGrid(
            GridCells.Adaptive(if (largeText()) 280.dp else 150.dp), Modifier.fillMaxSize(), contentPadding = PaddingValues(16.dp),
            horizontalArrangement = Arrangement.spacedBy(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            item(span = { GridItemSpan(maxLineSpan) }) {
                Column(Modifier.fillMaxWidth(), Arrangement.spacedBy(14.dp), Alignment.CenterHorizontally) {
                    if (link.refused) JoinAgainNotice(app, link.sendsAway)
                    if (copying != null) {
                        Body(stringResource(R.string.getting, minOf(copying.done + 1, copying.total), copying.total))
                        LinearProgressIndicator({ copying.done.toFloat() / copying.total }, Modifier.fillMaxWidth())
                    }
                    if (app.unreadable > 0) {
                        Notice(
                            pluralStringResource(R.plurals.not_read, app.unreadable, app.unreadable), icon = R.drawable.ic_warning, button = stringResource(R.string.ok),
                        ) { app.unreadable = 0 }
                    }
                    if (photos.isNotEmpty()) {
                        Body(stringResource(R.string.tap_to_change), soft = true)
                    } else if (copying == null) {
                        Body(stringResource(R.string.none_chosen), Modifier.padding(top = 60.dp), soft = true)
                    }
                }
            }
            itemsIndexed(photos, key = { _, p -> p.id }) { i, photo -> Cell(app, photo, i + 1, link.screen) }
        }
    }
}

@Composable
private fun Cell(app: AppModel, photo: QueuedPhoto, number: Int, screen: Screen) {
    val change = stringResource(R.string.change_photo, number)
    val remove = stringResource(R.string.remove_photo, number)
    Column(horizontalAlignment = Alignment.CenterHorizontally) {
        Box(
            Modifier.testTag("photo $number").clickable(role = Role.Button) { app.edit(photo) }.semantics { contentDescription = change }
                .fillMaxWidth().aspectRatio(1.1f).padding(6.dp),
        ) { QueuedPicture(app, photo, screen, Modifier.fillMaxSize()) }
        Row(Modifier.fillMaxWidth(), Arrangement.SpaceEvenly) {
            val tight = PaddingValues(horizontal = 6.dp, vertical = 8.dp)
            // The picture itself already says this to somebody who listens to the screen.
            TextButton({ app.edit(photo) }, Modifier.heightIn(min = 48.dp).clearAndSetSemantics { }, contentPadding = tight) {
                Text(stringResource(R.string.change), maxLines = 1)
            }
            TextButton({ app.list.remove(photo.id) }, Modifier.heightIn(min = 48.dp).semantics { contentDescription = remove }, contentPadding = tight) {
                Text(stringResource(R.string.remove), Modifier.clearAndSetSemantics { }, maxLines = 1)
            }
        }
    }
}

@Composable
private fun FullSizeSwitch(app: AppModel, modifier: Modifier) {
    Row(
        modifier.heightIn(min = 48.dp).testTag("full size").toggleable(app.fullSize, role = Role.Switch, onValueChange = app::setKeepFullSize),
        Arrangement.spacedBy(12.dp), Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(stringResource(R.string.full_size), style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.onSurface)
            Text(stringResource(R.string.full_size_about), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        Switch(app.fullSize, onCheckedChange = null)
    }
}
