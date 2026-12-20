package com.example.photoframe.screens

import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.example.photoframe.AppModel
import com.example.photoframe.Place
import com.example.photoframe.R
import com.example.photoframe.home.LinkState
import com.example.photoframe.kit.Invite
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.Heading
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.ScreenFrame
import com.example.photoframe.ui.Scrolling

/** An invite that was scanned, pasted or opened, and what the app has to say about it. */
sealed interface Invitation {
    /** Any web page can open such a link, so the app always asks. */
    class Ask(val invite: Invite) : Invitation

    /** This phone sends to another frame already. */
    class Other(val invite: Invite) : Invitation

    /** A newer one for the same frame. It is in use already. */
    data object UpToDate : Invitation

    /** A link that no invite is in. */
    data object Bad : Invitation
}

/** The name of the frame, when this phone knows it. An invite does not say it. */
@Composable
fun frameName(link: LinkState) = link.joined?.name?.ifEmpty { null } ?: stringResource(R.string.the_frame)

@Composable
fun InviteScreen(app: AppModel, link: LinkState, now: Invitation) = ScreenFrame("", onBack = null) {
    Scrolling {
        val close = app::closeInvitation
        when (now) {
            is Invitation.Ask -> {
                Heading(stringResource(R.string.invite_ask))
                Body(now.invite.name, soft = true)
                LargeButton(stringResource(R.string.invite_yes), { app.accept(now.invite) }, Modifier.padding(top = 12.dp), kind = Kind.Main)
                LargeButton(stringResource(R.string.no), close)
            }
            is Invitation.Other -> {
                val unsent = app.list.unsent
                if (unsent > 0) {
                    Heading(pluralStringResource(R.plurals.unsent, unsent, unsent, frameName(link)))
                    LargeButton(stringResource(R.string.see_unsent), {
                        close()
                        app.only(Place.Sending)
                    }, kind = Kind.Main)
                    LargeButton(stringResource(R.string.close), close)
                } else {
                    Heading(stringResource(R.string.invite_other, frameName(link)))
                    Body(now.invite.name, soft = true)
                    LargeButton(stringResource(R.string.invite_keep), close, Modifier.padding(top = 12.dp), kind = Kind.Main)
                    LargeButton(stringResource(R.string.invite_use), { app.accept(now.invite) })
                }
            }
            Invitation.UpToDate -> {
                Heading(stringResource(R.string.invite_same))
                LargeButton(stringResource(R.string.ok), close, kind = Kind.Main)
            }
            Invitation.Bad -> {
                Heading(stringResource(R.string.invite_bad))
                LargeButton(stringResource(R.string.ok), close, kind = Kind.Main)
            }
        }
    }
}
