package com.example.photoframe.screens

import androidx.annotation.StringRes
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import com.example.photoframe.AppModel
import com.example.photoframe.Place
import com.example.photoframe.R
import com.example.photoframe.home.FrameLink
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.Box as PhotoBox
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.Recipe
import com.example.photoframe.ui.FrameView
import com.example.photoframe.ui.Heading
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.launch

/** Turning the picture on the frame between landscape and portrait. */
@Stable
class TurnModel(private val link: FrameLink, private val scope: CoroutineScope) {
    /** The way that was tapped, until the frame has answered. */
    var asked by mutableStateOf<FrameWay?>(null)
        private set

    /** What came of it. */
    @get:StringRes var said by mutableStateOf<Int?>(null)
        private set

    /** Whether to add what happens to the photos that are on the frame already. Said once. */
    var tellAboutPhotos by mutableStateOf(false)
        private set
    private var toldAboutPhotos = false

    fun choose(way: FrameWay) {
        val state = link.state.value
        if (asked != null || state.hangs == way) return
        asked = way
        forget()
        scope.launch {
            val turned = link.turn(way)
            tellAboutPhotos = turned && !toldAboutPhotos && (state.status?.card?.photos ?: 0) > 0
            if (tellAboutPhotos) toldAboutPhotos = true
            said = if (!turned) R.string.turn_no_answer else if (way == FrameWay.Portrait) R.string.turned_portrait else R.string.turned_landscape
            asked = null
        }
    }

    fun forget() {
        said = null
        tellAboutPhotos = false
    }
}

/** Two pictures to tap: a frame on its long side, and one upright. */
@Composable
fun TwoWays(turning: TurnModel, link: LinkState) {
    DisposableEffect(Unit) { onDispose(turning::forget) }
    Column(Modifier.fillMaxWidth(), Arrangement.spacedBy(12.dp)) {
        Row(Modifier.fillMaxWidth(), Arrangement.spacedBy(12.dp)) {
            for (way in FrameWay.entries) Way(way, link, turning.asked == way, Modifier.weight(1f)) { turning.choose(way) }
        }
        turning.said?.let {
            val words = stringResource(it) + if (turning.tellAboutPhotos) " " + stringResource(R.string.turned_photos) else ""
            Notice(words, icon = if (it == R.string.turn_no_answer) R.drawable.ic_warning else R.drawable.ic_info)
        }
    }
}

@Composable
private fun Way(way: FrameWay, link: LinkState, waiting: Boolean, modifier: Modifier, choose: () -> Unit) {
    val colours = MaterialTheme.colorScheme
    val chosen = link.hangs == way
    val name = stringResource(if (way == FrameWay.Portrait) R.string.portrait else R.string.landscape)
    val about = if (chosen) stringResource(R.string.way_chosen, name) else name
    Surface(
        choose, modifier.semantics(mergeDescendants = true) {
            contentDescription = about
            role = Role.Button
        },
        shape = RoundedCornerShape(16.dp), color = colours.surface, border = if (chosen) BorderStroke(4.dp, colours.primary) else BorderStroke(1.dp, colours.outlineVariant),
    ) {
        Column(Modifier.padding(horizontal = 4.dp, vertical = 14.dp).clearAndSetSemantics { }, Arrangement.spacedBy(10.dp), Alignment.CenterHorizontally) {
            Box(contentAlignment = Alignment.Center) {
                FrameView(null, Recipe(shape = CropShape.Whole, way = way, box = PhotoBox.whole), link.screen, Modifier.fillMaxWidth().padding(horizontal = 4.dp).height(120.dp))
                if (waiting) CircularProgressIndicator(color = Color.White)
                if (chosen) {
                    Icon(
                        painterResource(R.drawable.ic_check), null,
                        Modifier.size(38.dp).background(colours.primary, CircleShape).padding(6.dp), tint = colours.onPrimary,
                    )
                }
            }
            Text(name, style = MaterialTheme.typography.titleMedium, color = colours.onSurface, maxLines = 1)
        }
    }
}

/** Asked once, right after joining. The way the frame uses already is chosen, so nobody turns it by accident. */
@Composable
fun TurnScreen(app: AppModel, link: LinkState) = ScreenFrame("", onBack = null) {
    Scrolling {
        Heading(stringResource(R.string.turn_title))
        if (link.atHome) TwoWays(app.turning, link) else CircularProgressIndicator()
        LargeButton(stringResource(R.string.go_on), { app.only(Place.Connected) }, kind = Kind.Main, enabled = app.turning.asked == null)
    }
}
