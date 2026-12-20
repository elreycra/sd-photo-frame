package com.example.photoframe.screens

import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.text.format.DateUtils
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.input.VisualTransformation
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import com.example.photoframe.AppModel
import com.example.photoframe.R
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.MailboxInfo
import com.example.photoframe.kit.MailboxState
import com.example.photoframe.kit.codeFor
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.Heading
import com.example.photoframe.ui.IconAndText
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.Plate
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling
import java.time.Instant

private const val GUIDE = "https://github.com/elreycra/sd-photo-frame/blob/main/mailbox/README.md"

private enum class Ask { Share, Show, Reset, Off }

/** The owner's mailbox, so that family can send photos from anywhere. Only works at home. */
@Composable
fun AwayScreen(app: AppModel, link: LinkState) {
    val away = app.away
    var form by rememberSaveable { mutableStateOf(false) }
    var ask by remember { mutableStateOf<Ask?>(null) }
    var code by remember { mutableStateOf(false) }
    val context = LocalContext.current
    LaunchedEffect(Unit) { away.watch() }
    DisposableEffect(Unit) { onDispose(away::fresh) }
    LaunchedEffect(away.done) { if (away.done != null) form = false }

    val info = away.info
    val invite = info?.invite
    val share = { if (invite != null) share(context, invite) }
    ScreenFrame(stringResource(R.string.away_part), app::back) {
        Scrolling {
            when {
                link.refused -> JoinAgainNotice(app)
                !link.atHome && !away.busy -> {
                    Heading(stringResource(R.string.away_title))
                    Body(stringResource(R.string.away_frame))
                    CircularProgressIndicator()
                }
                away.tooOld -> Body(stringResource(R.string.mailbox_too_old))
                info == null -> CircularProgressIndicator()
                else -> {
                    away.done?.let { IconAndText(R.drawable.ic_check, stringResource(it), Modifier.fillMaxWidth(), tint = MaterialTheme.colorScheme.primary) }
                    when {
                        info.state == MailboxState.WRONG_PASSWORD -> {
                            Notice(stringResource(R.string.mailbox_wrong), icon = R.drawable.ic_warning)
                            Form(away, info.url.orEmpty())
                            if (!away.busy) LargeButton(stringResource(R.string.turn_off), { ask = Ask.Off }, kind = Kind.Delete)
                        }
                        info.state == MailboxState.OFF && form -> Form(away, "")
                        info.state == MailboxState.OFF -> {
                            Body(stringResource(R.string.mailbox_about))
                            LargeButton(stringResource(R.string.mailbox_connect), { form = true }, kind = Kind.Main)
                            LargeButton(stringResource(R.string.mailbox_how), { open(context, GUIDE) })
                        }
                        else -> {
                            State(info)
                            Problem(away)
                            if (away.busy) {
                                CircularProgressIndicator()
                            } else {
                                LargeButton(stringResource(R.string.share_invite), { if (away.toldAboutInvite) share() else ask = Ask.Share }, icon = R.drawable.ic_send, kind = Kind.Main)
                                LargeButton(stringResource(R.string.show_code), { if (away.toldAboutInvite) code = true else ask = Ask.Show }, icon = R.drawable.ic_scan)
                                LargeButton(stringResource(R.string.new_invite), { ask = Ask.Reset })
                                LargeButton(stringResource(R.string.turn_off), { ask = Ask.Off }, kind = Kind.Delete)
                            }
                        }
                    }
                }
            }
        }
    }
    when (ask) {
        null -> {}
        Ask.Share, Ask.Show -> Question(R.string.invite_about, R.string.go_on, danger = false, { ask = null }) {
            away.toldAboutInvite = true
            if (ask == Ask.Share) share() else code = true
        }
        Ask.Reset -> Question(R.string.reset_about, R.string.new_invite, danger = true, { ask = null }, away::reset)
        Ask.Off -> Question(R.string.off_about, R.string.turn_off, danger = true, { ask = null }, away::turnOff)
    }
    if (code && invite != null) CodeOnScreen(invite) { code = false }
}

@Composable
private fun State(info: MailboxInfo) {
    if (info.state == MailboxState.UNREACHABLE) return Notice(stringResource(R.string.mailbox_waits), icon = R.drawable.ic_warning)
    val checked = info.lastCheck?.let { runCatching { Instant.parse(it) }.getOrNull() }?.toEpochMilli()
    val now = System.currentTimeMillis()
    Plate {
        IconAndText(
            R.drawable.ic_check,
            when {
                checked == null -> stringResource(R.string.away_on)
                now - checked < 60_000 -> stringResource(R.string.away_on_now)
                else -> stringResource(R.string.away_on_checked, DateUtils.getRelativeTimeSpanString(checked, now, DateUtils.MINUTE_IN_MILLIS))
            },
            tint = MaterialTheme.colorScheme.primary,
        )
    }
}

@Composable
private fun Problem(away: AwayModel) = away.problem?.let { Notice(stringResource(it), icon = R.drawable.ic_warning) }

/** The password is not saved with the screen, so Android never writes it anywhere either. */
@Composable
private fun Form(away: AwayModel, known: String) {
    var address by rememberSaveable { mutableStateOf(known) }
    var password by remember { mutableStateOf("") }
    var shown by remember { mutableStateOf(false) }
    val connect = { away.connect(address, password) }
    val style = MaterialTheme.typography.bodyLarge
    OutlinedTextField(
        address, { address = it }, Modifier.fillMaxWidth().testTag("mailbox address"), readOnly = away.busy, textStyle = style,
        label = { Text(stringResource(R.string.mailbox_address)) }, singleLine = true,
        keyboardOptions = KeyboardOptions(KeyboardCapitalization.None, autoCorrectEnabled = false, keyboardType = KeyboardType.Uri, imeAction = ImeAction.Next),
    )
    OutlinedTextField(
        password, { password = it }, Modifier.fillMaxWidth().testTag("mailbox password"), readOnly = away.busy, textStyle = style,
        label = { Text(stringResource(R.string.password)) }, singleLine = true,
        visualTransformation = if (shown) VisualTransformation.None else PasswordVisualTransformation(),
        trailingIcon = { TextButton({ shown = !shown }, Modifier.heightIn(min = 48.dp)) { Text(stringResource(if (shown) R.string.hide else R.string.show)) } },
        keyboardOptions = KeyboardOptions(KeyboardCapitalization.None, autoCorrectEnabled = false, keyboardType = KeyboardType.Password, imeAction = ImeAction.Go),
        keyboardActions = KeyboardActions(onGo = { connect() }),
    )
    if (away.busy) {
        CircularProgressIndicator()
        Body(stringResource(R.string.mailbox_connecting))
    } else {
        Problem(away)
        LargeButton(stringResource(R.string.connect), connect, kind = Kind.Main, enabled = address.isNotBlank() && password.isNotBlank())
    }
}

@Composable
private fun Question(text: Int, yes: Int, danger: Boolean, close: () -> Unit, agreed: () -> Unit) = AlertDialog(
    onDismissRequest = close, text = { Text(stringResource(text), style = MaterialTheme.typography.bodyLarge) },
    dismissButton = { TextButton(close) { Text(stringResource(R.string.cancel)) } },
    confirmButton = {
        TextButton({
            agreed()
            close()
        }) { Text(stringResource(yes), color = if (danger) MaterialTheme.colorScheme.error else MaterialTheme.colorScheme.primary) }
    },
)

/** Black on white, also in dark mode, so that every phone can read it. */
@Composable
private fun CodeOnScreen(invite: String, close: () -> Unit) =
    Dialog(close, DialogProperties(usePlatformDefaultWidth = false, decorFitsSystemWindows = false)) {
        Column(
            Modifier.fillMaxSize().background(Color.White).safeDrawingPadding().padding(16.dp), Arrangement.spacedBy(12.dp), Alignment.CenterHorizontally,
        ) {
            val code = remember(invite) { codeFor(invite) }
            val about = stringResource(R.string.code_seen)
            Box(Modifier.weight(1f).fillMaxWidth(), Alignment.Center) {
                Canvas(Modifier.fillMaxSize().semantics { contentDescription = about }) {
                    val side = kotlin.math.floor(size.minDimension / (code.size + 4)) // whole pixels, so there are no grey lines
                    val from = Offset((size.width - side * code.size) / 2, (size.height - side * code.size) / 2)
                    code.forEachIndexed { y, row ->
                        row.forEachIndexed { x, black -> if (black) drawRect(Color.Black, from + Offset(x * side, y * side), Size(side, side)) }
                    }
                }
            }
            Text(stringResource(R.string.code_how), style = MaterialTheme.typography.bodyLarge, color = Color.Black, textAlign = TextAlign.Center)
            TextButton(close, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.close), color = Color(0xFF1F5F5B)) }
        }
    }

private fun share(context: Context, invite: String) {
    val message = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, context.getString(R.string.invite_message, invite))
    context.startActivity(Intent.createChooser(message, null))
}

private fun open(context: Context, page: String) = try {
    context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(page)))
} catch (_: ActivityNotFoundException) {
    // A phone without a browser
}
