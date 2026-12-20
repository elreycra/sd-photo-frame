package com.example.photoframe.editor

import androidx.activity.compose.BackHandler
import androidx.annotation.DrawableRes
import androidx.annotation.StringRes
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.selectableGroup
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.example.photoframe.R
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.Geometry
import com.example.photoframe.kit.Light
import com.example.photoframe.kit.Recipe
import java.text.DecimalFormat
import kotlin.math.abs
import kotlin.math.exp
import kotlin.math.ln
import kotlin.math.roundToInt

/** Large text needs rows under each other where normal text fits side by side. */
@Composable
private fun largeText() = LocalDensity.current.fontScale > 1.3f

@Composable
fun EditorScreen(state: EditorState, onCancel: () -> Unit, onDone: (Recipe) -> Unit) {
    // The back gesture is easy to make by accident, so it asks before a change is lost.
    var asking by rememberSaveable { mutableStateOf(false) }
    BackHandler { if (state.history.canUndo) asking = true else onCancel() }
    if (asking) {
        AlertDialog(
            onDismissRequest = { asking = false },
            title = { Text(stringResource(R.string.leave_title)) },
            text = { Text(stringResource(R.string.leave_text)) },
            confirmButton = { TextButton({ asking = false }) { Text(stringResource(R.string.leave_no)) } },
            dismissButton = { TextButton(onCancel) { Text(stringResource(R.string.leave_yes)) } },
        )
    }
    // The panel goes on behind the bar at the bottom of the phone.
    val sides = WindowInsets.safeDrawing.only(WindowInsetsSides.Top + WindowInsetsSides.Horizontal)
    BoxWithConstraints(Modifier.fillMaxSize().background(MaterialTheme.colorScheme.background).windowInsetsPadding(sides)) {
        val panelHeight = maxHeight * 0.62f
        val panelWidth = (maxWidth * 0.46f).coerceAtMost(440.dp)
        if (maxWidth > maxHeight && maxWidth > 560.dp) {
            Row(Modifier.fillMaxSize()) {
                Picture(state, Modifier.weight(1f).fillMaxHeight())
                Column(Modifier.width(panelWidth).fillMaxHeight()) {
                    TopBar(state, onCancel, onDone)
                    Panel(state, Modifier.weight(1f).fillMaxWidth())
                }
            }
        } else {
            Column(Modifier.fillMaxSize()) {
                TopBar(state, onCancel, onDone)
                Picture(state, Modifier.weight(1f).fillMaxWidth())
                Panel(state, Modifier.fillMaxWidth().heightIn(max = panelHeight))
            }
        }
    }
}

@Composable
private fun TopBar(state: EditorState, onCancel: () -> Unit, onDone: (Recipe) -> Unit) {
    Row(Modifier.fillMaxWidth().padding(horizontal = 8.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
        TextButton(onCancel, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.cancel)) }
        Text(
            stringResource(R.string.edit_title),
            Modifier.weight(1f).semantics { heading() },
            color = MaterialTheme.colorScheme.onBackground, style = MaterialTheme.typography.titleMedium,
            textAlign = TextAlign.Center, maxLines = 1, overflow = TextOverflow.Ellipsis,
        )
        Button({ onDone(state.recipe) }, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.done)) }
    }
}

@Composable
private fun Picture(state: EditorState, modifier: Modifier) {
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
        Box(Modifier.weight(1f).fillMaxWidth(), contentAlignment = Alignment.Center) {
            if (state.recipe.shape == CropShape.Free) {
                OwnCropPicture(state, Modifier.fillMaxSize().padding(horizontal = 18.dp).padding(top = 4.dp, bottom = 16.dp))
            } else {
                FramePicture(state, Modifier.fillMaxSize().padding(horizontal = 18.dp).padding(top = 8.dp, bottom = 18.dp))
            }
        }
        val black = state.blackOnRealFrame()
        if (black != null) {
            val hangs = stringResource(if (state.hangs == FrameWay.Portrait) R.string.hangs_portrait else R.string.hangs_landscape)
            val what = when (black) {
                Black.None -> ""
                Black.Sides -> " " + stringResource(R.string.black_sides)
                Black.AboveAndBelow -> " " + stringResource(R.string.black_above)
            }
            Text(
                hangs + what, Modifier.padding(horizontal = 20.dp).padding(bottom = 12.dp),
                color = MaterialTheme.colorScheme.onBackground, style = MaterialTheme.typography.bodyMedium, textAlign = TextAlign.Center,
            )
        }
    }
}

@Composable
private fun Panel(state: EditorState, modifier: Modifier) {
    Surface(modifier, shape = RoundedCornerShape(topStart = 22.dp, topEnd = 22.dp), color = MaterialTheme.colorScheme.surface) {
        Column(Modifier.windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Bottom))) {
            Column(
                Modifier.weight(1f, fill = false).verticalScroll(rememberScrollState()).padding(horizontal = 14.dp).padding(top = 12.dp),
                verticalArrangement = Arrangement.spacedBy(6.dp),
            ) {
                WayAndUndo(state)
                // As high as the highest tool, so the frame does not jump when another one is chosen.
                Column(Modifier.fillMaxWidth().heightIn(min = 162.dp).padding(top = 6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    when (state.tool) {
                        Tool.Crop -> CropControls(state)
                        Tool.Turn -> TurnControls(state)
                        Tool.Light -> LightControls(state)
                    }
                }
            }
            Tools(state)
        }
    }
}

/** Narrow enough to leave room for Undo and Start again in the same row. */
@Composable
private fun WaySwitch(state: EditorState) {
    val colours = MaterialTheme.colorScheme
    Surface(shape = CircleShape, color = colours.surface, border = BorderStroke(1.dp, colours.outline)) {
        Row(Modifier.height(IntrinsicSize.Min).selectableGroup(), verticalAlignment = Alignment.CenterVertically) {
            for (way in FrameWay.entries) {
                val chosen = state.recipe.way == way
                if (way != FrameWay.entries.first()) Box(Modifier.width(1.dp).fillMaxHeight().background(colours.outline))
                Box(
                    Modifier.heightIn(min = 48.dp).fillMaxHeight()
                        .background(if (chosen) colours.secondaryContainer else colours.surface)
                        .selectable(chosen, role = Role.RadioButton) {
                            state.change(Geometry.setWay(state.photo.size, state.recipe, way, state.screen))
                        }
                        .padding(horizontal = 12.dp),
                    contentAlignment = Alignment.Center,
                ) {
                    Text(
                        stringResource(if (way == FrameWay.Landscape) R.string.landscape else R.string.portrait),
                        color = if (chosen) colours.onSecondaryContainer else colours.onSurface,
                        style = MaterialTheme.typography.labelLarge, maxLines = 1,
                    )
                }
            }
        }
    }
}

@Composable
private fun WayAndUndo(state: EditorState) {
    val tight = PaddingValues(horizontal = 10.dp, vertical = 8.dp)
    FlowRow(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, itemVerticalAlignment = Alignment.CenterVertically) {
        WaySwitch(state)
        Row {
            TextButton(state::undo, Modifier.heightIn(min = 48.dp), enabled = state.history.canUndo, contentPadding = tight) {
                Text(stringResource(R.string.undo), maxLines = 1)
            }
            TextButton(state::startAgain, Modifier.heightIn(min = 48.dp), enabled = state.history.canReset, contentPadding = tight) {
                Text(stringResource(R.string.start_again), maxLines = 1)
            }
        }
    }
}

// The tools

@Composable
private fun Tools(state: EditorState) {
    val big = largeText()
    Row(Modifier.fillMaxWidth().selectableGroup().padding(horizontal = 10.dp, vertical = 8.dp), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        ToolTab(state, Tool.Crop, R.drawable.ic_crop, R.string.tool_crop, big)
        ToolTab(state, Tool.Turn, R.drawable.ic_turn, R.string.tool_turn, big)
        ToolTab(state, Tool.Light, R.drawable.ic_light, R.string.tool_light, big)
    }
}

@Composable
private fun RowScope.ToolTab(state: EditorState, tool: Tool, @DrawableRes icon: Int, @StringRes word: Int, big: Boolean) {
    val chosen = state.tool == tool
    val colours = MaterialTheme.colorScheme
    val ink = if (chosen) colours.onSecondaryContainer else colours.onSurfaceVariant
    val modifier = Modifier.weight(1f).heightIn(min = 56.dp).clip(RoundedCornerShape(16.dp))
        .background(if (chosen) colours.secondaryContainer else colours.surface)
        .selectable(chosen, role = Role.Tab) { state.tool = tool }.padding(vertical = 6.dp)
    val content = @Composable {
        Icon(painterResource(icon), null, Modifier.size(26.dp), tint = ink)
        Spacer(Modifier.size(8.dp, 2.dp))
        Text(stringResource(word), color = ink, style = MaterialTheme.typography.titleMedium, maxLines = 1)
    }
    if (big) {
        Column(modifier, Arrangement.Center, Alignment.CenterHorizontally) { content() }
    } else {
        Row(modifier, Arrangement.Center, Alignment.CenterVertically) { content() }
    }
}

@Composable
private fun CropControls(state: EditorState) {
    val photo = state.photo.size
    val r = state.recipe
    val choose = { shape: CropShape -> if (shape != r.shape) state.change(Geometry.setShape(photo, r, shape, state.screen)) }
    val choices = listOf(
        Triple(CropShape.Fill, R.drawable.ic_fill, R.string.crop_fill),
        Triple(CropShape.Whole, R.drawable.ic_whole, R.string.crop_whole),
        Triple(CropShape.Free, R.drawable.ic_free, R.string.crop_free),
    )
    if (largeText()) {
        Column(Modifier.selectableGroup(), Arrangement.spacedBy(8.dp)) {
            for ((shape, icon, word) in choices) Choice(r.shape == shape, icon, word, Modifier.fillMaxWidth()) { choose(shape) }
        }
    } else {
        Row(Modifier.height(IntrinsicSize.Max).selectableGroup(), Arrangement.spacedBy(8.dp)) {
            for ((shape, icon, word) in choices) Choice(r.shape == shape, icon, word, Modifier.weight(1f).fillMaxHeight()) { choose(shape) }
        }
    }
    if (r.shape == CropShape.Fill) {
        val most = ln(Geometry.maxZoom(photo))
        val zoom = Geometry.zoom(photo, r, state.screen)
        Adjust(
            state, R.string.zoom, (ln(zoom) / most).toFloat(), 0f..1f, said = "${DecimalFormat("0.0").format(zoom)}×",
            middle = null,
        ) { state.show(Geometry.setZoom(photo, r, exp(it * most), state.screen)) }
    }
}

@Composable
private fun Choice(chosen: Boolean, @DrawableRes icon: Int, @StringRes word: Int, modifier: Modifier, onClick: () -> Unit) {
    val colours = MaterialTheme.colorScheme
    val ink = if (chosen) colours.onSecondaryContainer else colours.onSurface
    Surface(
        modifier.heightIn(min = 64.dp).selectable(chosen, role = Role.RadioButton, onClick = onClick),
        shape = RoundedCornerShape(14.dp),
        color = if (chosen) colours.secondaryContainer else colours.surface,
        border = BorderStroke(if (chosen) 2.dp else 1.dp, if (chosen) colours.primary else colours.outlineVariant),
    ) {
        Column(Modifier.padding(horizontal = 4.dp, vertical = 8.dp), Arrangement.Center, Alignment.CenterHorizontally) {
            Icon(painterResource(icon), null, Modifier.size(26.dp), tint = ink)
            Text(stringResource(word), color = ink, style = MaterialTheme.typography.labelLarge, textAlign = TextAlign.Center)
        }
    }
}

@Composable
private fun TurnControls(state: EditorState) {
    val r = state.recipe
    FilledTonalButton(
        { state.change(Geometry.turn(state.photo.size, r, state.screen)) },
        Modifier.heightIn(min = 52.dp).fillMaxWidth(),
        contentPadding = ButtonDefaults.ButtonWithIconContentPadding,
    ) {
        Icon(painterResource(R.drawable.ic_turn), null, Modifier.size(24.dp))
        Spacer(Modifier.width(10.dp))
        Text(stringResource(R.string.tool_turn))
    }
    val degrees = DecimalFormat("0.#").format(r.tilt)
    val most = Recipe.MOST_TILT.toFloat()
    Adjust(
        state, R.string.straighten, r.tilt.toFloat(), -most..most, said = stringResource(R.string.degrees, degrees),
        shown = "$degrees°", middle = { state.change(r.copy(tilt = 0.0)) },
    ) {
        state.straightening = true
        // Half a degree around level counts as level.
        state.show(r.copy(tilt = if (abs(it) < 0.5) 0.0 else (it * 10).roundToInt() / 10.0))
    }
}

@Composable
private fun LightControls(state: EditorState) {
    val light = state.recipe.light
    val set = { l: Light -> state.recipe.copy(light = l) }

    @Composable
    fun one(@StringRes word: Int, value: Double, with: (Double) -> Light) = Adjust(
        state, word, value.toFloat(), -100f..100f, said = "${value.roundToInt()}", middle = { state.change(set(with(0.0))) },
    ) { state.show(set(with(if (abs(it) < 4) 0.0 else it.roundToInt().toDouble()))) }

    one(R.string.brightness, light.brightness) { light.copy(brightness = it) }
    one(R.string.contrast, light.contrast) { light.copy(contrast = it) }
    one(R.string.colour, light.colour) { light.copy(colour = it) }
}

/** A word, a slider and a button that puts it back to the middle. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun Adjust(
    state: EditorState, @StringRes word: Int, value: Float, range: ClosedFloatingPointRange<Float>,
    said: String, shown: String? = null, middle: (() -> Unit)?, onChange: (Float) -> Unit,
) {
    val name = stringResource(word)
    val label = @Composable { modifier: Modifier ->
        Column(modifier) {
            Text(name, color = MaterialTheme.colorScheme.onSurface, style = MaterialTheme.typography.bodyMedium, maxLines = 1)
            if (shown != null) Text(shown, color = MaterialTheme.colorScheme.onSurfaceVariant, style = MaterialTheme.typography.bodyMedium)
        }
    }
    val big = largeText()
    Column {
        if (big) label(Modifier.padding(top = 6.dp))
        Row(Modifier.heightIn(min = 48.dp), verticalAlignment = Alignment.CenterVertically) {
            if (!big) label(Modifier.width(96.dp))
            Slider(
                value, onChange, Modifier.weight(1f).semantics {
                    contentDescription = name
                    stateDescription = said
                },
                valueRange = range, onValueChangeFinished = state::keep,
                thumb = { Box(Modifier.size(28.dp).background(MaterialTheme.colorScheme.primary, CircleShape)) },
                track = { Track(value, range) },
            )
            if (middle != null) {
                IconButton(middle, enabled = value != 0f) {
                    Icon(painterResource(R.drawable.ic_middle), stringResource(R.string.to_middle, name), Modifier.size(22.dp))
                }
            }
        }
    }
}

/** A line that is coloured from zero to the thumb. Zero is the middle for most sliders. */
@Composable
private fun Track(value: Float, range: ClosedFloatingPointRange<Float>) {
    val rest = MaterialTheme.colorScheme.surfaceVariant
    val used = MaterialTheme.colorScheme.primary
    val mark = MaterialTheme.colorScheme.outline
    Canvas(Modifier.fillMaxWidth().height(20.dp)) {
        fun x(v: Float) = size.width * (v - range.start) / (range.endInclusive - range.start)
        val y = center.y
        val thick = 8.dp.toPx()
        drawLine(rest, Offset(0f, y), Offset(size.width, y), thick, StrokeCap.Round)
        if (range.start < 0) drawLine(mark, Offset(x(0f), 0f), Offset(x(0f), size.height), 2.dp.toPx(), StrokeCap.Round)
        if (value != 0f) drawLine(used, Offset(x(0f), y), Offset(x(value), y), thick, StrokeCap.Round)
    }
}
