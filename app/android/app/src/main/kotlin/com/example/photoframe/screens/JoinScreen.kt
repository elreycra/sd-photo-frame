package com.example.photoframe.screens

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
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
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.listSaver
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.platform.testTag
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
import com.example.photoframe.R
import com.example.photoframe.kit.Box
import com.example.photoframe.kit.CropShape
import com.example.photoframe.kit.FrameAddress
import com.example.photoframe.kit.FrameLook
import com.example.photoframe.kit.FrameRefused
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.NotAtHomeException
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Screen
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.FrameView
import com.example.photoframe.ui.Heading
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling
import java.io.IOException
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

/** [address] is null until a frame was chosen or typed. */
private data class Step(val looking: Boolean = false, val address: FrameAddress? = null, val name: String? = null)

private val stepSaver = listSaver<Step, Any?>(
    save = { listOf(it.looking, it.address?.host, it.address?.port, it.name) },
    restore = { (looking, host, port, name) -> Step(looking as Boolean, (host as String?)?.let { FrameAddress(it, port as Int) }, name as String?) },
)

/** Finds the frame and swaps the 6 digits it shows for a token. */
@Composable
fun JoinScreen(app: AppModel, again: Boolean, joined: () -> Unit, cancel: () -> Unit = {}) {
    var step by rememberSaveable(stateSaver = stepSaver) { mutableStateOf(Step()) }
    val back = { step = if (step.address != null) Step(looking = true) else Step() }
    BackHandler(enabled = step.looking, onBack = back)
    ScreenFrame(
        "", onBack = if (step.looking) back else null,
        action = if (again) ({ TextButton(cancel) { Text(stringResource(R.string.cancel)) } }) else null,
    ) {
        Scrolling {
            val address = step.address
            when {
                address != null -> Digits(app, address, step.name, joined)
                step.looking -> Look(app) { a, name -> step = Step(true, a, name) }
                else -> Why { step = Step(looking = true) }
            }
        }
    }
}

@Composable
private fun Why(next: () -> Unit) {
    FrameView(
        null, Recipe(shape = CropShape.Whole, way = FrameWay.Landscape, box = Box.whole), Screen(),
        Modifier.padding(bottom = 12.dp).height(220.dp).aspectRatio(FrameLook.shape(FrameWay.Landscape).toFloat()),
    )
    Heading(stringResource(R.string.join_title))
    Body(stringResource(R.string.join_why))
    LargeButton(stringResource(R.string.look), next, kind = Kind.Main)
}

@Composable
private fun Look(app: AppModel, chosen: (FrameAddress, String?) -> Unit) {
    val found by app.link.finder.found.collectAsStateWithLifecycle()
    var typing by rememberSaveable { mutableStateOf(false) }
    var typed by rememberSaveable { mutableStateOf("") }
    var wrong by rememberSaveable { mutableStateOf(false) }
    var slow by remember { mutableStateOf(false) }
    LaunchedEffect(Unit) {
        delay(6_000)
        slow = true
    }
    Heading(stringResource(if (found.isEmpty()) R.string.looking else R.string.choose_frame))
    if (found.isEmpty()) CircularProgressIndicator(Modifier.padding(8.dp))
    for (frame in found) LargeButton(frame.name, { chosen(frame.address, frame.name) }, icon = R.drawable.ic_frame)
    if (slow && found.isEmpty()) Body(stringResource(R.string.look_slow))
    if (wrong) Notice(stringResource(R.string.address_wrong), icon = R.drawable.ic_warning)
    if (!typing) {
        LargeButton(stringResource(R.string.type_address), { typing = true })
        return
    }
    val use = {
        val address = FrameAddress.parse(typed)
        wrong = address == null
        if (address != null) chosen(address, null)
    }
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { focus.requestFocus() }
    OutlinedTextField(
        typed, { typed = it }, Modifier.fillMaxWidth().focusRequester(focus).testTag("address"),
        textStyle = MaterialTheme.typography.titleLarge, label = { Text(stringResource(R.string.address)) },
        placeholder = { Text(stringResource(R.string.address_example), style = MaterialTheme.typography.titleLarge) }, singleLine = true,
        keyboardOptions = KeyboardOptions(KeyboardCapitalization.None, autoCorrectEnabled = false, keyboardType = KeyboardType.Uri, imeAction = ImeAction.Go),
        keyboardActions = KeyboardActions(onGo = { use() }),
    )
    LargeButton(stringResource(R.string.go_on), use, kind = Kind.Main, enabled = typed.isNotBlank())
}

@Composable
private fun Digits(app: AppModel, address: FrameAddress, name: String?, joined: () -> Unit) {
    var code by rememberSaveable { mutableStateOf("") }
    var problem by remember { mutableStateOf<Int?>(null) }
    var busy by remember { mutableStateOf(false) }
    val scope = rememberCoroutineScope()
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { focus.requestFocus() }

    fun join() {
        if (busy) return
        busy = true
        problem = null
        scope.launch {
            try {
                app.link.join(address, code)
                app.library.forget()
                app.list.wake()
                joined()
            } catch (e: FrameRefused) {
                problem = when (e.code) {
                    "wrong_code" -> R.string.digits_wrong
                    "code_changed" -> R.string.digits_changed
                    else -> R.string.something_else
                }
                if (problem != R.string.something_else) code = ""
            } catch (_: NotAtHomeException) {
                problem = R.string.address_wrong
            } catch (e: IOException) {
                // Without a cause it was a lost connection, with one an answer nobody could read.
                problem = if (e.cause is IllegalArgumentException) R.string.something_else else R.string.no_answer
            }
            busy = false
        }
    }

    Heading(stringResource(R.string.digits_title))
    Body(if (name == null) stringResource(R.string.digits_where) else stringResource(R.string.digits_where_named, name))
    val about = stringResource(R.string.digits)
    OutlinedTextField(
        code,
        { new ->
            val digits = new.filter { it in '0'..'9' }.take(6)
            val complete = digits.length == 6 && digits != code
            code = digits
            if (complete) join() // nobody should have to look for a button now
        },
        Modifier.fillMaxWidth().focusRequester(focus).testTag("digits").semantics { contentDescription = about },
        textStyle = MaterialTheme.typography.headlineMedium.copy(fontSize = 38.sp, lineHeight = 48.sp, letterSpacing = 6.sp, textAlign = TextAlign.Center),
        singleLine = true, readOnly = busy,
        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.NumberPassword, imeAction = ImeAction.Done),
    )
    problem?.let { Notice(if (it == R.string.something_else) stringResource(it, address.toString()) else stringResource(it), icon = R.drawable.ic_warning) }
    if (busy) {
        CircularProgressIndicator()
    } else if (code.length == 6) {
        LargeButton(stringResource(R.string.try_again), ::join, kind = Kind.Main)
    }
}
