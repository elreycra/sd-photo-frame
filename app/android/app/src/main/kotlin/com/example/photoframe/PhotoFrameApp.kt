package com.example.photoframe

import android.app.Application
import com.example.photoframe.home.FrameLink
import com.example.photoframe.home.HomeNetwork
import com.example.photoframe.kit.HomeApi
import com.example.photoframe.kit.HomeRoute
import com.example.photoframe.kit.MailboxRoute
import com.example.photoframe.kit.QueueStore
import com.example.photoframe.kit.WaitingList
import com.example.photoframe.photo.AndroidPhotoWork
import com.example.photoframe.photo.SmallPhotos
import java.io.File
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch

/** What lives as long as the app, so sending goes on when the screen is turned. */
class PhotoFrameApp : Application() {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
    lateinit var link: FrameLink
        private set
    lateinit var list: WaitingList
        private set
    lateinit var network: HomeNetwork
        private set
    val smallPhotos = SmallPhotos()
    private var lookAgain: () -> Unit = {}

    override fun onCreate() {
        super.onCreate()
        network = HomeNetwork(this) { networkChanged() }
        link = FrameLink(this, scope, HomeApi.client().newBuilder().socketFactory(network).build())
        val version = packageManager.getPackageInfo(packageName, 0).versionName
        val home = HomeRoute(link::frame, near = { network.onWifi.value }, another = { link.state.value.sendsAway })
        val mailbox = MailboxRoute(
            MailboxRoute.client(), "SD-Photo-Frame/$version (Android)", { link.state.value.held }, online = network::online, refused = link::inviteRefused,
        )
        lookAgain = home::lookAgain
        // The copies of photos are not backed up. The phone has the originals.
        val store = QueueStore(File(noBackupFilesDir, "waiting"))
        list = WaitingList(store, listOf(home, mailbox), AndroidPhotoWork(this), scope)
        link.back = {
            lookAgain()
            list.wake()
        }
        link.told = list::frameIs
        scope.launch {
            link.start()
            link.state.first { it.loaded } // before that it would look as if no frame was joined
            list.start()
        }
        network.watch()
    }

    private fun networkChanged() {
        scope.launch {
            lookAgain()
            link.finder.restart()
            list.wake()
            link.check()
        }
    }
}
