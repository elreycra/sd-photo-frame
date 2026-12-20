package com.example.photoframe.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.Button
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.example.photoframe.AppModel
import com.example.photoframe.R
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.QueuedPhoto
import com.example.photoframe.kit.SendProblem
import com.example.photoframe.kit.Sending
import com.example.photoframe.kit.Stage
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.IconAndText
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.Plate
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.largeText

/** One row per photo, with a clear end. */
@Composable
fun SendingScreen(app: AppModel, link: LinkState, all: List<QueuedPhoto>, sending: Sending) {
    val photos = all.filter { it.stage != Stage.Choosing }
    val waiting = photos.any { it.stage == Stage.Waiting }
    val finished = photos.all { it.stage == Stage.Done }
    ScreenFrame(
        stringResource(R.string.sending_title), app::back,
        bottom = if (finished) ({ LargeButton(stringResource(R.string.done), app::finished, kind = Kind.Main) }) else null,
    ) {
        LazyColumn(
            Modifier.widthIn(max = 560.dp).fillMaxSize(), contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 8.dp, bottom = 40.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp), horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            item {
                Column(verticalArrangement = Arrangement.spacedBy(12.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                    if (link.refused || sending.needsJoin) JoinAgainNotice(app, link.sendsAway)
                    when {
                        photos.isEmpty() -> Body(stringResource(R.string.nothing_sending), Modifier.padding(top = 60.dp), soft = true)
                        !waiting -> {}
                        link.held?.refused == true && link.joined == null -> NewInviteNotice(app)
                        link.held?.refused == true && !link.atHome -> Notice(stringResource(R.string.away_stopped), icon = R.drawable.ic_away)
                        sending.boxFull -> Notice(stringResource(R.string.box_full), icon = R.drawable.ic_clock)
                        sending.id != null -> Body(stringResource(R.string.keep_open), soft = true)
                    }
                }
            }
            items(photos, key = { it.id }) { Row(app, it, if (sending.id == it.id) sending.part else null, link, sending) }
            if (photos.any { it.onItsWay }) item { Body(stringResource(R.string.on_way_about), soft = true) }
        }
    }
}

@Composable
private fun Row(app: AppModel, photo: QueuedPhoto, part: Double?, link: LinkState, sending: Sending) = Plate {
    val content = @Composable { modifier: Modifier ->
        QueuedPicture(app, photo, link.screen, Modifier.size(104.dp, 88.dp))
        Column(modifier, Arrangement.spacedBy(8.dp)) {
            val waitsForHome = photo.stage == Stage.Waiting && photo.fullSize && !link.atHome && part == null
            val (icon, words) = if (photo.stage == Stage.Waiting && part == null) R.drawable.ic_clock to waitingFor(waitsForHome, link, sending) else describe(photo, part)
            val colours = MaterialTheme.colorScheme
            IconAndText(
                icon, stringResource(words),
                tint = if (photo.stage == Stage.Failed) colours.error else if (photo.stage == Stage.Done) colours.primary else colours.onSurfaceVariant,
            )
            if (part != null) LinearProgressIndicator({ part.toFloat() }, Modifier.fillMaxWidth())
            if (photo.stage == Stage.Done && photo.reduced) {
                Text(stringResource(R.string.row_reduced), style = MaterialTheme.typography.bodyMedium, color = colours.onSurfaceVariant)
            }
            if (waitsForHome && link.sendsAway) {
                Button({ app.list.sendSmaller(photo.id) }, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.smaller_now)) }
            }
            Buttons(app, photo, underway = part != null)
        }
    }
    if (largeText()) Column(verticalArrangement = Arrangement.spacedBy(10.dp)) { content(Modifier) } else {
        Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) { content(Modifier.weight(1f)) }
    }
}

@Composable
private fun Buttons(app: AppModel, photo: QueuedPhoto, underway: Boolean) {
    if (photo.stage == Stage.Failed) {
        val large = photo.problem == SendProblem.TooLarge
        if (large && photo.fullSize) {
            Button({ app.list.tryAgain(photo.id, smaller = true) }, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.send_smaller)) }
        } else if (!large) {
            Button({ app.list.tryAgain(photo.id) }, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.try_again)) }
        }
    }
    if (photo.stage == Stage.Failed || (photo.stage == Stage.Waiting && !underway)) {
        TextButton({ app.list.remove(photo.id) }, Modifier.heightIn(min = 48.dp), contentPadding = PaddingValues(horizontal = 4.dp)) {
            Text(stringResource(R.string.do_not_send))
        }
    }
}

/** Why a photo has to wait, in the words of sending-from-away.md. */
private fun waitingFor(home: Boolean, link: LinkState, sending: Sending): Int = when {
    home -> R.string.wait_full_size
    !sending.outOfReach -> R.string.row_waiting
    link.sendsAway -> R.string.wait_internet
    link.joined != null && link.held == null -> R.string.wait_home
    else -> R.string.row_waiting
}

private fun describe(photo: QueuedPhoto, part: Double?): Pair<Int, Int> = when (photo.stage) {
    Stage.Done -> if (photo.onItsWay) R.drawable.ic_send to R.string.row_on_way else R.drawable.ic_check to R.string.row_done
    Stage.Choosing, Stage.Waiting -> when (part) {
        null -> R.drawable.ic_clock to R.string.row_waiting
        0.0 -> R.drawable.ic_photos to R.string.row_drawing
        else -> R.drawable.ic_send to R.string.row_sending
    }
    Stage.Failed -> R.drawable.ic_warning to when (photo.problem) {
        SendProblem.CardFull -> R.string.card_full
        SendProblem.CardMissing -> R.string.card_missing
        SendProblem.TooLarge -> R.string.too_large
        SendProblem.Refused -> R.string.refused
        SendProblem.Unreadable, null -> R.string.unreadable
    }
}
