package com.example.photoframe.ui

import androidx.annotation.DrawableRes
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.example.photoframe.R

/** Large text needs rows under each other where normal text fits side by side. */
@Composable
fun largeText() = LocalDensity.current.fontScale > 1.3f

/** A screen on the wall, with a bar above and room for one large button below. */
@Composable
fun ScreenFrame(
    title: String, onBack: (() -> Unit)?, action: (@Composable () -> Unit)? = null,
    bottom: (@Composable ColumnScope.() -> Unit)? = null, content: @Composable BoxScope.() -> Unit,
) {
    Column(
        Modifier.fillMaxSize().background(MaterialTheme.colorScheme.background)
            .windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Top + WindowInsetsSides.Horizontal)),
    ) {
        val words = @Composable { modifier: Modifier ->
            Text(
                title, modifier.semantics { heading() }, color = MaterialTheme.colorScheme.onBackground,
                style = MaterialTheme.typography.titleMedium, textAlign = TextAlign.Center, maxLines = 2, overflow = TextOverflow.Ellipsis,
            )
        }
        val large = largeText()
        Row(Modifier.fillMaxWidth().heightIn(min = 60.dp).padding(horizontal = 6.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.weight(1f)) {
                if (onBack != null) {
                    TextButton(onBack, Modifier.heightIn(min = 48.dp), contentPadding = PaddingValues(start = 8.dp, end = 12.dp)) {
                        Icon(painterResource(R.drawable.ic_back), null, Modifier.size(24.dp))
                        Spacer(Modifier.width(6.dp))
                        Text(stringResource(R.string.back), maxLines = 1)
                    }
                }
            }
            if (!large) words(Modifier.widthIn(max = 220.dp))
            Box(Modifier.weight(1f), contentAlignment = Alignment.CenterEnd) { action?.invoke() }
        }
        if (large && title.isNotEmpty()) words(Modifier.fillMaxWidth().padding(horizontal = 16.dp).padding(bottom = 8.dp))
        Box(Modifier.weight(1f).fillMaxWidth(), contentAlignment = Alignment.TopCenter, content = content)
        val bar = WindowInsets.safeDrawing.only(WindowInsetsSides.Bottom)
        if (bottom != null) {
            Surface(shape = RoundedCornerShape(topStart = 22.dp, topEnd = 22.dp), color = MaterialTheme.colorScheme.surface) {
                Column(
                    Modifier.fillMaxWidth().windowInsetsPadding(bar).padding(16.dp),
                    Arrangement.spacedBy(10.dp), Alignment.CenterHorizontally, content = bottom,
                )
            }
        }
    }
}

/** A column that scrolls and does not get too wide on a tablet. */
@Composable
fun Scrolling(content: @Composable ColumnScope.() -> Unit) {
    Column(
        Modifier.fillMaxSize().verticalScroll(rememberScrollState()).windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Bottom)),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Column(Modifier.widthIn(max = 560.dp).fillMaxWidth().padding(20.dp), Arrangement.spacedBy(16.dp), Alignment.CenterHorizontally, content)
    }
}

/** True when the phone lies on its side, so there is little height. */
@Composable
fun lowScreen() = LocalConfiguration.current.run { screenHeightDp < 480 && screenWidthDp > screenHeightDp }

/** The frame above and the rest below, or side by side when there is little height. */
@Composable
fun FrameAndMore(frame: @Composable (Modifier) -> Unit, more: @Composable ColumnScope.() -> Unit) {
    if (lowScreen()) {
        Row(Modifier.fillMaxSize()) {
            Box(Modifier.weight(1f).fillMaxHeight().padding(start = 24.dp, end = 8.dp, top = 4.dp, bottom = 36.dp), Alignment.Center) { frame(Modifier.fillMaxSize()) }
            Box(Modifier.weight(1f)) { Scrolling(more) }
        }
    } else {
        Scrolling {
            frame(Modifier.padding(bottom = 10.dp).fillMaxWidth().height(250.dp))
            more()
        }
    }
}

@Composable
fun Body(text: String, modifier: Modifier = Modifier, soft: Boolean = false) = Text(
    text, modifier, textAlign = TextAlign.Center, style = MaterialTheme.typography.bodyLarge,
    color = if (soft) MaterialTheme.colorScheme.onSurfaceVariant else MaterialTheme.colorScheme.onBackground,
)

@Composable
fun Heading(text: String) = Text(
    text, Modifier.semantics { heading() }, textAlign = TextAlign.Center,
    style = MaterialTheme.typography.headlineMedium, color = MaterialTheme.colorScheme.onBackground,
)

enum class Kind { Main, Plain, Delete }

@Composable
fun LargeButton(
    text: String, onClick: () -> Unit, modifier: Modifier = Modifier, @DrawableRes icon: Int? = null, kind: Kind = Kind.Plain, enabled: Boolean = true,
) {
    val c = MaterialTheme.colorScheme
    val (back, ink) = when (kind) {
        Kind.Main -> c.primary to c.onPrimary
        Kind.Plain -> c.surface to c.primary
        Kind.Delete -> c.surface to c.error
    }
    Button(
        onClick, modifier.fillMaxWidth().heightIn(min = 58.dp), enabled, shape = RoundedCornerShape(16.dp),
        colors = ButtonDefaults.buttonColors(containerColor = back, contentColor = ink),
        contentPadding = PaddingValues(horizontal = 16.dp, vertical = 12.dp),
    ) {
        if (icon != null) {
            Icon(painterResource(icon), null, Modifier.size(26.dp))
            Spacer(Modifier.width(12.dp))
        }
        Text(text, style = MaterialTheme.typography.titleMedium, textAlign = TextAlign.Center)
    }
}

/** A light box on the wall. */
@Composable
fun Plate(modifier: Modifier = Modifier, content: @Composable ColumnScope.() -> Unit) = Surface(
    modifier.fillMaxWidth(), shape = RoundedCornerShape(16.dp), color = MaterialTheme.colorScheme.surface,
) { Column(Modifier.padding(14.dp), Arrangement.spacedBy(10.dp), content = content) }

@Composable
fun IconAndText(@DrawableRes icon: Int, text: String, modifier: Modifier = Modifier, tint: Color = MaterialTheme.colorScheme.onSurface) =
    Row(modifier, Arrangement.spacedBy(10.dp)) {
        // Level with the first line, however large the text is.
        val line = with(LocalDensity.current) { MaterialTheme.typography.bodyLarge.lineHeight.toDp() }
        Icon(painterResource(icon), null, Modifier.padding(top = ((line - 24.dp) / 2).coerceAtLeast(0.dp)).size(24.dp), tint = tint)
        Text(text, style = MaterialTheme.typography.bodyLarge, color = MaterialTheme.colorScheme.onSurface)
    }

/** Something the person should know, in plain words, with a way to fix it if there is one. */
@Composable
fun Notice(text: String, modifier: Modifier = Modifier, @DrawableRes icon: Int = R.drawable.ic_info, button: String? = null, onClick: () -> Unit = {}) =
    Plate(modifier) {
        IconAndText(icon, text, tint = if (icon == R.drawable.ic_warning) MaterialTheme.colorScheme.error else MaterialTheme.colorScheme.primary)
        if (button != null) {
            Button(onClick, Modifier.align(Alignment.End).heightIn(min = 48.dp)) { Text(button) }
        }
    }

/** A slider with a round knob that is easy to grab, coloured from zero. Zero is the middle for most. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun RoundSlider(
    value: Float, onChange: (Float) -> Unit, modifier: Modifier, range: ClosedFloatingPointRange<Float>,
    onFinished: () -> Unit, enabled: Boolean = true,
) {
    val c = MaterialTheme.colorScheme
    val used = if (enabled) c.primary else c.outline
    val zero = 0f.coerceIn(range)
    Slider(
        value, onChange, modifier, enabled, onFinished, valueRange = range,
        thumb = { Box(Modifier.size(28.dp).background(used, CircleShape)) },
        track = {
            Canvas(Modifier.fillMaxWidth().height(20.dp)) {
                fun x(v: Float) = size.width * (v - range.start) / (range.endInclusive - range.start)
                val y = center.y
                val thick = 8.dp.toPx()
                drawLine(c.surfaceVariant, Offset(0f, y), Offset(size.width, y), thick, StrokeCap.Round)
                if (range.start < 0) drawLine(c.outline, Offset(x(0f), 0f), Offset(x(0f), size.height), 2.dp.toPx(), StrokeCap.Round)
                if (value != zero) drawLine(used, Offset(x(zero), y), Offset(x(value), y), thick, StrokeCap.Round)
            }
        },
    )
}
