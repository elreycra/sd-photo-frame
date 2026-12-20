package com.example.photoframe.screens

import androidx.annotation.StringRes
import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.example.photoframe.R
import com.example.photoframe.kit.FrameAddress
import com.example.photoframe.home.OtherFrameException
import com.example.photoframe.kit.FrameRefused
import com.example.photoframe.kit.Invite
import com.example.photoframe.kit.NotAtHomeException
import com.example.photoframe.kit.ScannedCode
import java.io.IOException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.launch

/** Joining a frame, with typed or scanned digits. [join] throws what FrameLink.join throws. */
@Stable
class JoinModel(
    private val scope: CoroutineScope, private val trial: Boolean, private val join: suspend (FrameAddress, String) -> Unit, private val invited: (Invite) -> Unit,
) {
    var busy by mutableStateOf(false)
        private set

    /** What went wrong, in words that say what to do next. */
    @get:StringRes var problem by mutableStateOf<Int?>(null)
        private set

    /** Set when the camera was refused or does not work. Said once, so nobody is nagged. */
    var withoutCamera by mutableStateOf(false)

    /** How long to look before the app asks whether the frame is on. */
    var patience = 8_000L

    /** The last code the camera saw. It is not tried over and over. */
    private var seen: String? = null

    /** For another screen or another try. */
    fun fresh() {
        problem = null
        seen = null
    }

    fun typed(address: FrameAddress, digits: String) = start(address, digits) {
        if (it == "wrong_code") R.string.digits_wrong else R.string.digits_changed
    }

    /**
     * The camera sees a code. It says so many times a second. The code on the frame and the one
     * of an invite both work, whichever of them somebody was looking for.
     */
    fun saw(text: String, wantInvite: Boolean = false) {
        if (busy || text == seen) return
        seen = text
        val code = ScannedCode.read(text)
        val invite = Invite.read(text, trial)
        when {
            code != null -> start(code.address, code.digits) { R.string.scan_old }
            invite != null -> found(invite)
            else -> problem = if (wantInvite) R.string.invite_bad else R.string.scan_not_ours
        }
    }

    /** [text] is what somebody copied. It may be the whole message around the link. */
    fun pasted(text: String) = Invite.find(text, trial)?.let(::found) ?: run { problem = R.string.invite_not_copied }

    private fun found(invite: Invite) {
        problem = null
        invited(invite)
    }

    private fun start(address: FrameAddress, digits: String, refused: (String) -> Int) {
        if (busy) return
        busy = true
        problem = null
        scope.launch {
            problem = try {
                join(address, digits)
                null
            } catch (e: FrameRefused) {
                if (e.code == "wrong_code" || e.code == "code_changed") refused(e.code) else R.string.something_else
            } catch (_: OtherFrameException) {
                R.string.unsent_here
            } catch (_: NotAtHomeException) {
                R.string.address_wrong
            } catch (e: IOException) {
                // Without a cause it was a lost connection, with one an answer nobody could read.
                if (e.cause is IllegalArgumentException) R.string.something_else else R.string.no_answer
            }
            busy = false
        }
    }
}
