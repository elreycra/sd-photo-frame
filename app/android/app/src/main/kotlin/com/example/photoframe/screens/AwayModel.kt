package com.example.photoframe.screens

import android.content.Context
import androidx.annotation.StringRes
import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.example.photoframe.R
import com.example.photoframe.home.FrameLink
import com.example.photoframe.kit.FrameRefused
import com.example.photoframe.kit.MailboxAddress
import com.example.photoframe.kit.MailboxInfo
import com.example.photoframe.kit.MailboxState
import com.example.photoframe.kit.TypedPassword
import java.io.IOException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

/** "Sending from away" on the Frame screen: setting up the mailbox of the owner, and its invite. */
@Stable
class AwayModel(private val link: FrameLink, private val scope: CoroutineScope, context: Context) {
    private val notes = context.getSharedPreferences("notes", Context.MODE_PRIVATE)

    /** What the frame said last. Null until it has told. */
    var info by mutableStateOf<MailboxInfo?>(null)
        private set

    /** The frame's software does not know mailboxes yet. */
    var tooOld by mutableStateOf(false)
        private set
    var busy by mutableStateOf(false)
        private set
    @get:StringRes var problem by mutableStateOf<Int?>(null)
    @get:StringRes var done by mutableStateOf<Int?>(null)
        private set

    /** Once, before the invite is shown or shared for the first time. */
    var toldAboutInvite: Boolean
        get() = notes.getBoolean("toldAboutInvite", false)
        set(value) = notes.edit().putBoolean("toldAboutInvite", value).apply()

    /** For as long as the screen is open. */
    suspend fun watch() {
        while (true) {
            if (!busy && link.state.value.atHome) {
                try {
                    val new = link.mailbox()
                    if (!busy) {
                        tooOld = new == null
                        info = new
                    }
                } catch (_: IOException) {
                    // The whole screen says when the frame is out of reach.
                }
            }
            delay(3_000)
        }
    }

    /** The password goes to the frame and is kept nowhere in the app. */
    fun connect(address: String, password: String) {
        done = null
        val url = MailboxAddress.parse(address, link.trial)
        val read = TypedPassword.read(password)
        problem = when {
            url == null -> R.string.mailbox_bad_address
            read is TypedPassword.Good -> null
            read is TypedPassword.TooShort -> R.string.mailbox_short
            read is TypedPassword.TooLong -> R.string.mailbox_long
            else -> R.string.mailbox_signs
        }
        if (url == null || read !is TypedPassword.Good) return
        work(R.string.mailbox_unreachable, R.string.mailbox_password, R.string.away_is_on) { link.setUpMailbox(url, read.password) }
    }

    fun reset() = work(R.string.reset_unreachable, R.string.reset_unreachable, R.string.reset_done) { link.resetInvite() }

    fun turnOff() = work(R.string.turn_no_answer, R.string.turn_no_answer, R.string.away_is_off) {
        link.turnOffMailbox()
        MailboxInfo(MailboxState.OFF)
    }

    private fun work(unreachable: Int, password: Int, worked: Int, what: suspend () -> MailboxInfo): Job? {
        if (busy) return null
        busy = true
        problem = null
        done = null
        return scope.launch {
            try {
                info = what()
                done = worked
            } catch (e: FrameRefused) {
                problem = when (e.code) {
                    "mailbox_unreachable" -> unreachable
                    "mailbox_password" -> password
                    "bad_request" -> R.string.mailbox_bad_address
                    else -> R.string.turn_no_answer
                }
            } catch (_: IOException) {
                problem = R.string.turn_no_answer
            }
            busy = false
        }
    }

    /** When the screen is left. */
    fun fresh() {
        problem = null
        done = null
    }

    fun forget() {
        fresh()
        info = null
        tooOld = false
    }
}
