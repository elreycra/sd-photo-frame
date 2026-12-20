package com.example.photoframe.screens

import android.content.ClipboardManager
import android.content.Intent
import android.content.pm.PackageManager
import android.provider.Settings
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.listSaver
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.example.photoframe.AppModel
import com.example.photoframe.Place
import com.example.photoframe.R
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.Box
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FrameAddress
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.QueuedPhoto
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Screen
import com.example.photoframe.kit.Stage
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.FrameAndMore
import com.example.photoframe.ui.FrameView
import com.example.photoframe.ui.Heading
import com.example.photoframe.ui.IconAndText
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.Plate
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling
import kotlinx.coroutines.delay

private enum class Page { Why, Look, Address, Digits, Scan, Invite, ScanInvite }

/** [address] is null until a frame was found, chosen or typed. */
private data class Step(val page: Page = Page.Why, val address: FrameAddress? = null, val name: String? = null) {
    val back: Step?
        get() = when (page) {
            Page.Why -> null
            Page.Look, Page.Invite -> Step()
            Page.ScanInvite -> Step(Page.Invite)
            Page.Address, Page.Digits -> Step(Page.Look)
            Page.Scan -> copy(page = if (address == null) Page.Look else Page.Digits)
        }
}

private val stepSaver = listSaver<Step, Any?>(
    save = { listOf(it.page.name, it.address?.host, it.address?.port, it.name) },
    restore = { (page, host, port, name) ->
        Step(Page.valueOf(page as String), (host as String?)?.let { FrameAddress(it, port as Int) }, name as String?)
    },
)

/**
 * Finds the frame and swaps the 6 digits it shows for a token. Nobody should need to know what
 * an address is, so the app looks by itself and typing one comes last.
 */
@Composable
fun JoinScreen(app: AppModel, again: Boolean, invite: Boolean = false, ready: Int = 0, cancel: () -> Unit = {}) {
    var step by rememberSaveable(stateSaver = stepSaver) { mutableStateOf(Step(if (invite) Page.Invite else Page.Why)) }
    // Straight on to the digits when there is one frame, but not again after going back from there.
    var goOn by rememberSaveable { mutableStateOf(true) }
    val joining = app.joining
    val camera = LocalContext.current.packageManager.run { remember { hasSystemFeature(PackageManager.FEATURE_CAMERA_ANY) } }
    val show = { to: Step ->
        joining.fresh()
        if (to.page == Page.Why) goOn = true
        if (to.page == Page.Digits) goOn = false
        step = to
    }
    val before = step.back.takeUnless { invite && step.page == Page.Invite }
    val back = { before?.let(show) ?: Unit }
    val scan = if (camera) ({
        joining.withoutCamera = false
        show(step.copy(page = if (step.page == Page.Invite) Page.ScanInvite else Page.Scan))
    }) else null

    BackHandler(enabled = before != null, onBack = back)
    ScreenFrame(
        "", onBack = if (before != null) back else null,
        action = if (again) ({ TextButton(cancel) { Text(stringResource(R.string.cancel)) } }) else null,
    ) {
        when (step.page) {
            Page.Why -> Why(ready, { show(Step(Page.Look)) }) { show(Step(Page.Invite)) }
            Page.Invite -> Scrolling { HaveInvite(joining, scan) }
            Page.Look -> Scrolling { Look(app, goOn, scan, { a, name -> show(Step(Page.Digits, a, name)) }) { show(Step(Page.Address)) } }
            Page.Address -> Scrolling { Address { show(Step(Page.Digits, it)) } }
            Page.Digits -> Scrolling { Digits(joining, step.address ?: return@Scrolling, step.name, scan) }
            Page.Scan, Page.ScanInvite -> Scan(joining, invite = step.page == Page.ScanInvite) {
                joining.withoutCamera = true
                back()
            }
        }
    }
}

@Composable
private fun EmptyFrame(modifier: Modifier, link: LinkState? = null) =
    FrameView(null, Recipe(shape = CropShape.Whole, way = link?.hangs ?: FrameWay.Landscape, box = Box.whole), link?.screen ?: Screen(), modifier)

@Composable
private fun Why(ready: Int, next: () -> Unit, invite: () -> Unit) = FrameAndMore({ EmptyFrame(it) }) {
    Heading(stringResource(R.string.join_title))
    if (ready > 0) Notice(pluralStringResource(R.plurals.ready_photos, ready, ready), icon = R.drawable.ic_photos)
    Body(stringResource(R.string.join_why))
    LargeButton(stringResource(R.string.look), next, kind = Kind.Main)
    LargeButton(stringResource(R.string.have_invite), invite)
}

/** For somebody who is not at the frame's home. The button on the mailbox page works too, but these do not need that page. */
@Composable
private fun HaveInvite(joining: JoinModel, scan: (() -> Unit)?) {
    val context = LocalContext.current
    Heading(stringResource(R.string.have_invite))
    Body(stringResource(R.string.invite_where))
    if (joining.withoutCamera) Body(stringResource(R.string.invite_without_camera), soft = true)
    if (scan != null) LargeButton(stringResource(R.string.scan_code), scan, icon = R.drawable.ic_scan, kind = Kind.Main)
    LargeButton(stringResource(R.string.paste_link), {
        // Read only now, because somebody asked for it. It is not kept.
        val copied = context.getSystemService(ClipboardManager::class.java).primaryClip?.takeIf { it.itemCount > 0 }?.getItemAt(0)
        joining.pasted(copied?.coerceToText(context)?.toString().orEmpty())
    }, kind = if (scan == null) Kind.Main else Kind.Plain)
    joining.problem?.let { Notice(stringResource(it), icon = R.drawable.ic_warning) }
}

/** The end of joining. */
@Composable
fun ConnectedScreen(app: AppModel, link: LinkState, photos: List<QueuedPhoto>, pick: () -> Unit) = ScreenFrame("", onBack = null) {
    FrameAndMore({ EmptyFrame(it, link) }) {
        if (link.joined == null) {
            Heading(stringResource(R.string.connected_invite))
            Body(stringResource(R.string.connected_invite_about))
        } else {
            Heading(stringResource(R.string.connected, link.joined.name))
        }
        val ready = photos.count { it.stage == Stage.Choosing } // shared from another app before there was a frame
        if (ready > 0) LargeButton(stringResource(R.string.to_send_count, ready), { app.only(Place.ToSend) }, icon = R.drawable.ic_photos, kind = Kind.Main)
        LargeButton(stringResource(R.string.choose_photos), pick, icon = R.drawable.ic_photos, kind = if (ready > 0) Kind.Plain else Kind.Main)
    }
}

@Composable
private fun Look(app: AppModel, goOn: Boolean, scan: (() -> Unit)?, chosen: (FrameAddress, String) -> Unit, type: () -> Unit) {
    val all by app.link.finder.found.collectAsStateWithLifecycle()
    val onWifi by app.onWifi.collectAsStateWithLifecycle()
    var slow by rememberSaveable { mutableStateOf(false) }
    LaunchedEffect(Unit) {
        delay(app.joining.patience)
        slow = true
    }
    LaunchedEffect(all) {
        val one = all.singleOrNull() ?: return@LaunchedEffect
        if (!goOn) return@LaunchedEffect
        delay(1_500) // another one may answer a little later
        chosen(one.address, one.name)
    }
    val found = if (goOn && all.size == 1) emptyList() else all
    Heading(stringResource(if (found.isNotEmpty()) R.string.choose_frame else if (slow) R.string.look_slow else R.string.looking))
    if (found.isEmpty()) CircularProgressIndicator(Modifier.padding(8.dp))
    for (frame in found) LargeButton(frame.name, { chosen(frame.address, frame.name) }, icon = R.drawable.ic_frame)
    if (app.joining.withoutCamera) Body(stringResource(R.string.without_camera), soft = true)
    if (scan != null) LargeButton(stringResource(R.string.scan), scan, icon = R.drawable.ic_scan, kind = if (found.isEmpty()) Kind.Main else Kind.Plain)
    if (slow && found.isEmpty()) {
        Plate {
            IconAndText(R.drawable.ic_frame, stringResource(R.string.check_on))
            IconAndText(R.drawable.ic_away, stringResource(R.string.check_wifi))
        }
        if (!onWifi) {
            val context = LocalContext.current
            Notice(stringResource(R.string.check_no_wifi), icon = R.drawable.ic_warning, button = stringResource(R.string.open_wifi)) {
                context.startActivity(Intent(Settings.ACTION_WIFI_SETTINGS))
            }
        }
        TextButton(type, Modifier.heightIn(min = 48.dp)) { Text(stringResource(R.string.type_address)) }
    }
}

@Composable
private fun Address(chosen: (FrameAddress) -> Unit) {
    var typed by rememberSaveable { mutableStateOf("") }
    var wrong by rememberSaveable { mutableStateOf(false) }
    val use = {
        val address = FrameAddress.parse(typed)
        wrong = address == null
        if (address != null) chosen(address)
    }
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { focus.requestFocus() }
    Heading(stringResource(R.string.address_title))
    Body(stringResource(R.string.address_where))
    val about = stringResource(R.string.address)
    OutlinedTextField(
        typed, { typed = it }, Modifier.fillMaxWidth().focusRequester(focus).testTag("address").semantics { contentDescription = about },
        textStyle = MaterialTheme.typography.titleLarge, singleLine = true,
        keyboardOptions = KeyboardOptions(KeyboardCapitalization.None, autoCorrectEnabled = false, keyboardType = KeyboardType.Uri, imeAction = ImeAction.Go),
        keyboardActions = KeyboardActions(onGo = { use() }),
    )
    if (wrong) Notice(stringResource(R.string.address_wrong), icon = R.drawable.ic_warning)
    LargeButton(stringResource(R.string.go_on), use, kind = Kind.Main, enabled = typed.isNotBlank())
}

@Composable
private fun Digits(joining: JoinModel, address: FrameAddress, name: String?, scan: (() -> Unit)?) {
    var code by rememberSaveable { mutableStateOf("") }
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { focus.requestFocus() }
    val problem = joining.problem
    LaunchedEffect(problem) { if (problem == R.string.digits_wrong || problem == R.string.digits_changed) code = "" }

    Heading(stringResource(R.string.digits_title))
    if (name != null) Body(stringResource(R.string.digits_where_named, name))
    if (joining.withoutCamera) Body(stringResource(R.string.without_camera), soft = true)
    val about = stringResource(R.string.digits)
    OutlinedTextField(
        code,
        { new ->
            val digits = new.filter { it in '0'..'9' }.take(6)
            val complete = digits.length == 6 && digits != code
            code = digits
            if (complete) joining.typed(address, digits) // nobody should have to look for a button now
        },
        Modifier.fillMaxWidth().focusRequester(focus).testTag("digits").semantics { contentDescription = about },
        textStyle = MaterialTheme.typography.headlineMedium.copy(fontSize = 38.sp, lineHeight = 48.sp, letterSpacing = 6.sp, textAlign = TextAlign.Center),
        singleLine = true, readOnly = joining.busy,
        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.NumberPassword, imeAction = ImeAction.Done),
    )
    if (problem != null) Notice(stringResource(problem), icon = R.drawable.ic_warning)
    if (joining.busy) {
        CircularProgressIndicator()
        return
    }
    if (code.length == 6) LargeButton(stringResource(R.string.try_again), { joining.typed(address, code) }, kind = Kind.Main)
    if (scan != null) {
        Spacer(Modifier.padding(top = 4.dp))
        LargeButton(stringResource(R.string.scan), scan, icon = R.drawable.ic_scan)
    }
}
