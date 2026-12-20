package com.example.photoframe.screens

import android.graphics.Bitmap
import android.text.format.Formatter
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.itemsIndexed
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import com.example.photoframe.AppModel
import com.example.photoframe.Place
import com.example.photoframe.R
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FramePhoto
import com.example.photoframe.kit.FrameStatus
import com.example.photoframe.kit.HomeApi
import com.example.photoframe.kit.MailboxState
import com.example.photoframe.kit.PictureError
import com.example.photoframe.kit.PixelSize
import com.example.photoframe.kit.Recipe
import com.example.photoframe.photo.PhotoSource
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.FrameView
import com.example.photoframe.ui.Heading
import com.example.photoframe.ui.IconAndText
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.Plate
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling
import com.example.photoframe.ui.SmallPhoto
import java.io.File
import java.io.IOException
import java.text.DateFormat
import java.time.Instant
import java.util.Date
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** What is on the frame. Only works at home. */
@Composable
fun FrameScreen(app: AppModel, link: LinkState) {
    var open by remember { mutableStateOf<FramePhoto?>(null) }
    ScreenFrame(
        link.joined?.name?.ifEmpty { null } ?: stringResource(R.string.frame_title), app::back,
        action = if (link.joined == null) null else ({
            TextButton({ app.go(Place.Settings) }, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.settings), maxLines = 1) }
        }),
    ) {
        val status = link.status
        val api = app.link.api
        when {
            link.joined == null -> Invited(app, link)
            link.refused -> Scrolling { JoinAgainNotice(app) }
            status == null || api == null -> Scrolling {
                Heading(stringResource(R.string.away_title))
                Body(stringResource(R.string.away_frame))
                CircularProgressIndicator()
            }
            else -> {
                LaunchedEffect(status.card) { app.library.reload(api) }
                Photos(app, link, api, status) { open = it }
            }
        }
        val photo = open
        if (photo != null && api != null) PhotoDetail(app, link, photo, api) { open = null }
    }
}

/** On a phone that only has an invite. It can send, and nothing else. */
@Composable
private fun Invited(app: AppModel, link: LinkState) {
    var leaving by remember { mutableStateOf(false) }
    Scrolling {
        if (link.held?.refused == true) NewInviteNotice(app)
        Body(stringResource(R.string.invited_frame))
        LargeButton(stringResource(R.string.join_home), { app.go(Place.JoinAgain) }, icon = R.drawable.ic_frame, kind = Kind.Main)
        LargeButton(stringResource(R.string.leave_this), { leaving = true }, kind = Kind.Delete)
    }
    if (leaving) Leaving(app, link) { leaving = false }
}

@Composable
private fun Photos(app: AppModel, link: LinkState, api: HomeApi, status: FrameStatus, open: (FramePhoto) -> Unit) {
    val library = app.library
    val photos = library.photos
    LazyVerticalGrid(
        GridCells.Adaptive(108.dp), Modifier.fillMaxSize(), contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 8.dp, bottom = 40.dp),
        horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp),
    ) {
        item(span = { GridItemSpan(maxLineSpan) }) {
            Column(Modifier.fillMaxWidth().padding(bottom = 10.dp), Arrangement.spacedBy(16.dp), Alignment.CenterHorizontally) {
                val ready = status.card.state == "ok"
                if (!ready) CardPlate(status) // it needs somebody, so it comes first
                Text(
                    stringResource(R.string.turn_title), Modifier.semantics { heading() }, style = MaterialTheme.typography.titleMedium,
                    color = MaterialTheme.colorScheme.onBackground, textAlign = TextAlign.Center,
                )
                TwoWays(app.turning, link)
                if (ready) CardPlate(status)
                when (status.mailbox?.state) {
                    MailboxState.UNREACHABLE -> Notice(stringResource(R.string.mailbox_waits), icon = R.drawable.ic_warning)
                    MailboxState.WRONG_PASSWORD -> Notice(stringResource(R.string.mailbox_wrong_short), icon = R.drawable.ic_warning)
                }
                LargeButton(stringResource(R.string.away_part), { app.go(Place.Away) }, icon = R.drawable.ic_send)
                if (photos.isEmpty() && ready) {
                    if (library.loaded) Body(stringResource(R.string.no_photos), Modifier.padding(top = 30.dp)) else CircularProgressIndicator()
                }
            }
        }
        itemsIndexed(photos, key = { _, p -> p.id }) { i, photo ->
            if (i == photos.lastIndex) LaunchedEffect(photo.id) { library.more(api) }
            Small(library, api, photo, stringResource(R.string.photo_number, i + 1)) { open(photo) }
        }
        if (library.busy && photos.isNotEmpty()) {
            item(span = { GridItemSpan(maxLineSpan) }) { Box(Modifier.fillMaxWidth(), Alignment.Center) { CircularProgressIndicator() } }
        }
    }
}

@Composable
private fun Small(library: FrameLibrary, api: HomeApi, photo: FramePhoto, about: String, onClick: () -> Unit) {
    val image by produceState(library.ready(photo.id), photo.id) { if (value == null) value = library.thumb(photo.id, api) }
    Box(
        Modifier.aspectRatio(1f).clip(RoundedCornerShape(8.dp)).background(MaterialTheme.colorScheme.surfaceVariant)
            .clickable(role = Role.Button, onClick = onClick).semantics { contentDescription = about },
    ) { image?.let { Image(it.asImageBitmap(), null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop) } }
}

@Composable
private fun CardPlate(status: FrameStatus) = Plate(Modifier.testTag("card")) {
    val problem = when (status.card.state) {
        "ok" -> null
        "wrong_format" -> R.string.card_format
        "unreadable" -> R.string.card_unreadable
        "waiting_for_button" -> R.string.card_button
        "erasing" -> R.string.card_erasing
        else -> R.string.card_none
    }
    val colours = MaterialTheme.colorScheme
    if (problem != null) {
        IconAndText(R.drawable.ic_warning, stringResource(problem), tint = colours.error)
    } else {
        val context = LocalContext.current
        val card = status.card
        val total = card.totalBytes.coerceAtLeast(1)
        val about = stringResource(R.string.how_full)
        Text(pluralStringResource(R.plurals.photos, card.photos, card.photos), style = MaterialTheme.typography.titleLarge, color = colours.onSurface)
        LinearProgressIndicator(
            { ((total - card.freeBytes).toFloat() / total).coerceIn(0f, 1f) }, Modifier.fillMaxWidth().height(8.dp).semantics { contentDescription = about }, gapSize = 0.dp,
        )
        Text(
            stringResource(R.string.card_free, Formatter.formatShortFileSize(context, card.freeBytes), Formatter.formatShortFileSize(context, card.totalBytes)),
            style = MaterialTheme.typography.bodyLarge, color = colours.onSurface,
        )
    }
    val skipped = status.skipped.filter { it.count > 0 }
    if (skipped.isNotEmpty()) {
        val count = skipped.sumOf { it.count }
        IconAndText(R.drawable.ic_info, pluralStringResource(R.plurals.skipped, count, count), tint = colours.primary)
        for (s in skipped) {
            Text(stringResource(reason(s.why), s.count), Modifier.padding(start = 34.dp), style = MaterialTheme.typography.bodyMedium, color = colours.onSurface)
        }
    }
}

private fun reason(why: String) = when (why) {
    "heic" -> R.string.skipped_heic
    "png" -> R.string.skipped_png
    "other_type" -> R.string.skipped_type
    "damaged" -> R.string.skipped_damaged
    "unsupported_jpeg" -> R.string.skipped_jpeg
    "too_large" -> R.string.skipped_large
    "name_too_long" -> R.string.skipped_name
    "unreadable" -> R.string.skipped_unreadable
    else -> R.string.skipped_other
}

@Composable
private fun PhotoDetail(app: AppModel, link: LinkState, photo: FramePhoto, api: HomeApi, close: () -> Unit) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    var asking by remember { mutableStateOf(false) }
    var busy by remember { mutableStateOf(false) }
    var failed by remember { mutableStateOf(false) }
    val image by produceState(app.library.ready(photo.id), photo.id) {
        if (value == null) value = app.library.thumb(photo.id, api)
        sharp(photo.id, api, context.cacheDir)?.let { value = it }
    }
    Dialog(close, DialogProperties(usePlatformDefaultWidth = false, decorFitsSystemWindows = false)) {
        ScreenFrame("", onBack = null, action = { TextButton(close, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.close)) } }) {
            Scrolling {
                val about = stringResource(R.string.photo_on_frame)
                val recipe = Recipe(shape = CropShape.Whole, way = link.hangs, box = com.example.photoframe.kit.Box.whole)
                FrameView(
                    image?.let { SmallPhoto(it, PixelSize(photo.width.coerceAtLeast(1), photo.height.coerceAtLeast(1))) }, recipe, link.screen,
                    Modifier.fillMaxWidth().aspectRatio(1.1f).padding(bottom = 8.dp).semantics { contentDescription = about },
                )
                date(photo)?.let { Body(it) }
                if (failed) Notice(stringResource(R.string.not_deleted), icon = R.drawable.ic_warning)
                LargeButton(stringResource(R.string.delete_from_frame), { asking = true }, icon = R.drawable.ic_delete, kind = Kind.Delete, enabled = !busy)
            }
        }
        if (asking) {
            AlertDialog(
                onDismissRequest = { asking = false },
                title = { Text(stringResource(R.string.delete_title)) }, text = { Text(stringResource(R.string.delete_text)) },
                dismissButton = { TextButton({ asking = false }) { Text(stringResource(R.string.keep_it)) } },
                confirmButton = {
                    TextButton({
                        asking = false
                        busy = true
                        failed = false
                        scope.launch {
                            try {
                                app.library.delete(photo, api)
                                close()
                                app.link.check()
                            } catch (_: IOException) {
                                failed = true
                                busy = false
                            }
                        }
                    }) { Text(stringResource(R.string.delete), color = MaterialTheme.colorScheme.error) }
                },
            )
        }
    }
}

/** The real photo, shrunk while it is read, because a photo at full size can be very large. */
private suspend fun sharp(id: String, api: HomeApi, folder: File): Bitmap? = withContext(Dispatchers.IO) {
    val file = File.createTempFile("frame", ".jpg", folder)
    try {
        api.photo(id, file)
        PhotoSource.open(file).load(1600)
    } catch (_: IOException) {
        null
    } catch (_: PictureError) {
        null
    } finally {
        file.delete()
    }
}

private fun date(photo: FramePhoto): String? =
    listOfNotNull(photo.takenAt, photo.receivedAt).firstNotNullOfOrNull { text -> runCatching { Instant.parse(text) }.getOrNull()?.takeIf { it.epochSecond > 0 } }
        ?.let { DateFormat.getDateInstance(DateFormat.LONG).format(Date.from(it)) }
