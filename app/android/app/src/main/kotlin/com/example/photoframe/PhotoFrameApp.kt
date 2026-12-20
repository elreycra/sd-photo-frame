package com.example.photoframe

import android.app.Application
import com.example.photoframe.home.FrameLink
import com.example.photoframe.home.HomeNetwork
import com.example.photoframe.kit.HomeApi
import com.example.photoframe.kit.HomeRoute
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

    override fun onCreate() {
        super.onCreate()
        network = HomeNetwork(this) { networkChanged() }
        link = FrameLink(this, scope, HomeApi.client().newBuilder().socketFactory(network).build())
        // The copies of photos are not backed up. The phone has the originals.
        val store = QueueStore(File(noBackupFilesDir, "waiting"))
        list = WaitingList(store, listOf(HomeRoute(link::frame)), AndroidPhotoWork(this), scope)
        link.back = list::wake
        link.told = { list.frameIs(it.screen, it.hangs) }
        scope.launch {
            link.start()
            link.state.first { it.loaded } // before that it would look as if no frame was joined
            list.start()
        }
        network.watch()
    }

    private fun networkChanged() {
        scope.launch {
            link.finder.restart()
            link.check()
            list.wake()
        }
    }
}
