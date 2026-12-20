package com.example.photoframe.screens

import android.icu.text.MeasureFormat
import android.icu.util.Measure
import android.icu.util.MeasureUnit
import android.text.format.DateFormat
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.selectableGroup
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.TimePicker
import androidx.compose.material3.rememberTimePickerState
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.unit.dp
import com.example.photoframe.AppModel
import com.example.photoframe.R
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.FrameSettings
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.Order
import com.example.photoframe.kit.Schedule
import com.example.photoframe.kit.Slideshow
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.Plate
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling
import java.io.IOException
import java.util.Locale
import java.util.TimeZone
import kotlin.math.roundToInt
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

@Composable
fun SettingsScreen(app: AppModel, link: LinkState) {
    /** What the frame has, and what is on the screen. */
    var saved by remember { mutableStateOf<FrameSettings?>(null) }
    var now by remember { mutableStateOf<FrameSettings?>(null) }
    var failed by remember { mutableStateOf(false) }
    var leaving by remember { mutableStateOf(false) }
    val scope = rememberCoroutineScope()

    LaunchedEffect(link.atHome) {
        val api = app.link.api
        if (now != null || api == null || !link.atHome) return@LaunchedEffect
        try {
            api.settings().let { saved = it; now = it }
        } catch (_: IOException) { // it tries again when the frame is back
        }
    }
    LaunchedEffect(now) {
        val wanted = now ?: return@LaunchedEffect
        val old = saved ?: return@LaunchedEffect
        val api = app.link.api ?: return@LaunchedEffect
        val name = wanted.name?.trim()
        if (wanted == old || name.isNullOrEmpty()) return@LaunchedEffect // an empty name: still typing
        delay(500) // so a moving slider is one change
        var new = wanted.copy(name = name)
        if (new.schedule != old.schedule) new = new.copy(timeZone = TimeZone.getDefault().id)
        try {
            val answer = api.change(new.changesFrom(old))
            saved = answer
            failed = false
            app.link.check()
        } catch (_: IOException) {
            failed = true
            now = old
        }
    }

    ScreenFrame(stringResource(R.string.settings), app::back) {
        Scrolling {
            if (!link.atHome) {
                Notice(stringResource(R.string.settings_away), icon = R.drawable.ic_away)
            } else if (failed) {
                Notice(stringResource(R.string.not_saved), icon = R.drawable.ic_warning)
            }
            val s = now
            if (s != null) Fields(s, link.atHome) { now = it } else if (link.atHome) CircularProgressIndicator()
            LargeButton(stringResource(R.string.leave_frame), { leaving = true }, Modifier.padding(top = 12.dp), kind = Kind.Delete)
            Body(stringResource(R.string.leave_frame_about), soft = true)
        }
    }
    if (leaving) {
        AlertDialog(
            onDismissRequest = { leaving = false },
            title = { Text(stringResource(R.string.leave_frame_title)) }, text = { Text(stringResource(R.string.leave_frame_text)) },
            dismissButton = { TextButton({ leaving = false }) { Text(stringResource(R.string.cancel)) } },
            confirmButton = {
                TextButton({
                    scope.launch {
                        app.link.leave()
                        app.library.forget()
                        app.only()
                    }
                }) { Text(stringResource(R.string.disconnect), color = MaterialTheme.colorScheme.error) }
            },
        )
    }
}

@Composable
private fun Section(title: String, content: @Composable () -> Unit) {
    Text(
        title, Modifier.fillMaxWidth().padding(start = 4.dp, top = 6.dp).semantics { heading() },
        style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.onBackground,
    )
    Plate { content() }
}

@Composable
private fun Label(text: String, modifier: Modifier = Modifier) =
    Text(text, modifier, style = MaterialTheme.typography.bodyLarge, color = MaterialTheme.colorScheme.onSurface)

@Composable
private fun Fields(s: FrameSettings, enabled: Boolean, change: (FrameSettings) -> Unit) {
    Section(stringResource(R.string.set_frame)) {
        OutlinedTextField(
            s.name.orEmpty(), { change(s.copy(name = it)) }, Modifier.fillMaxWidth().testTag("name"), enabled, singleLine = true,
            textStyle = MaterialTheme.typography.bodyLarge, label = { Text(stringResource(R.string.set_name)) },
            keyboardOptions = KeyboardOptions(KeyboardCapitalization.Sentences),
        )
        Label(stringResource(R.string.set_hangs))
        Options(
            listOf(FrameWay.Landscape to stringResource(R.string.landscape), FrameWay.Portrait to stringResource(R.string.portrait)), s.hangs, enabled,
        ) { change(s.copy(hangs = it)) }
        val name = stringResource(R.string.brightness)
        var bright by remember(s.brightness) { mutableFloatStateOf((s.brightness ?: 100).toFloat()) }
        Label(name)
        Slider(
            bright, { bright = it }, Modifier.semantics { contentDescription = name }, enabled, valueRange = 1f..100f,
            onValueChangeFinished = { change(s.copy(brightness = bright.roundToInt())) },
        )
    }
    val show = s.slideshow ?: Slideshow()
    Section(stringResource(R.string.set_slideshow)) {
        Line(stringResource(R.string.set_seconds)) {
            var open by remember { mutableStateOf(false) }
            val seconds = show.seconds ?: 30
            Box {
                FilledTonalButton({ open = true }, Modifier.heightIn(min = 48.dp).testTag("seconds"), enabled) { Text(duration(seconds)) }
                DropdownMenu(open, { open = false }) {
                    for (one in (listOf(10, 30, 60, 300, 900, 3600, 86400) + seconds).distinct().sorted()) {
                        DropdownMenuItem({ Label(duration(one)) }, {
                            open = false
                            change(s.copy(slideshow = show.copy(seconds = one)))
                        })
                    }
                }
            }
        }
        Label(stringResource(R.string.set_order))
        Options(
            listOf(Order.Shuffled to stringResource(R.string.shuffled), Order.InOrder to stringResource(R.string.in_order)), show.order, enabled,
        ) { change(s.copy(slideshow = show.copy(order = it))) }
    }
    val night = s.schedule ?: Schedule()
    Section(stringResource(R.string.set_night)) {
        val on = night.enabled == true
        Row(
            Modifier.fillMaxWidth().heightIn(min = 48.dp).toggleable(on, enabled, Role.Switch) { change(s.copy(schedule = night.copy(enabled = it))) },
            Arrangement.spacedBy(12.dp), Alignment.CenterVertically,
        ) {
            Label(stringResource(R.string.set_night_on), Modifier.weight(1f))
            Switch(on, onCheckedChange = null, enabled = enabled)
        }
        if (on) {
            Line(stringResource(R.string.set_off_at)) { Clock(night.off ?: "22:00", enabled) { change(s.copy(schedule = night.copy(off = it))) } }
            Line(stringResource(R.string.set_on_at)) { Clock(night.on ?: "07:00", enabled) { change(s.copy(schedule = night.copy(on = it))) } }
        }
    }
}

@Composable
private fun Line(label: String, control: @Composable () -> Unit) = Row(
    Modifier.fillMaxWidth().heightIn(min = 48.dp), Arrangement.spacedBy(12.dp), Alignment.CenterVertically,
) {
    Label(label, Modifier.weight(1f))
    control()
}

@Composable
private fun <T> Options(options: List<Pair<T, String>>, chosen: T?, enabled: Boolean, choose: (T) -> Unit) = Column(Modifier.selectableGroup()) {
    for ((value, words) in options) {
        Row(
            Modifier.fillMaxWidth().heightIn(min = 48.dp).selectable(value == chosen, enabled, Role.RadioButton) { choose(value) },
            Arrangement.spacedBy(12.dp), Alignment.CenterVertically,
        ) {
            RadioButton(value == chosen, onClick = null, enabled = enabled)
            Label(words)
        }
    }
}

/** A time such as "07:00". */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun Clock(time: String, enabled: Boolean, change: (String) -> Unit) {
    val context = LocalContext.current
    val (hour, minute) = time.split(":").map { it.toIntOrNull() ?: 0 }.let { (it.getOrNull(0) ?: 0) to (it.getOrNull(1) ?: 0) }
    var open by remember { mutableStateOf(false) }
    val shown = DateFormat.getTimeFormat(context).format(
        java.util.Calendar.getInstance().apply {
            set(java.util.Calendar.HOUR_OF_DAY, hour)
            set(java.util.Calendar.MINUTE, minute)
        }.time,
    )
    FilledTonalButton({ open = true }, Modifier.heightIn(min = 48.dp), enabled) { Text(shown) }
    if (open) {
        val state = rememberTimePickerState(hour, minute, DateFormat.is24HourFormat(context))
        AlertDialog(
            onDismissRequest = { open = false },
            text = { Column(Modifier.verticalScroll(rememberScrollState())) { TimePicker(state) } },
            dismissButton = { TextButton({ open = false }) { Text(stringResource(R.string.cancel)) } },
            confirmButton = {
                TextButton({
                    open = false
                    change(String.format(Locale.ROOT, "%02d:%02d", state.hour, state.minute))
                }) { Text(stringResource(R.string.ok)) }
            },
        )
    }
}

/** "5 minutes", in the phone's language. */
private fun duration(seconds: Int): String {
    val (count, unit) = when {
        seconds % 86400 == 0 -> seconds / 86400 to MeasureUnit.DAY
        seconds % 3600 == 0 -> seconds / 3600 to MeasureUnit.HOUR
        seconds % 60 == 0 -> seconds / 60 to MeasureUnit.MINUTE
        else -> seconds to MeasureUnit.SECOND
    }
    return MeasureFormat.getInstance(Locale.getDefault(), MeasureFormat.FormatWidth.WIDE).formatMeasures(Measure(count, unit))
}
