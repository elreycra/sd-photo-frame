package com.example.photoframe.background

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.app.job.JobInfo
import android.app.job.JobParameters
import android.app.job.JobScheduler
import android.app.job.JobService
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.Build
import android.os.IBinder
import com.example.photoframe.MainActivity
import com.example.photoframe.PhotoFrameApp
import com.example.photoframe.R
import com.example.photoframe.kit.QueuedPhoto
import com.example.photoframe.kit.Sending
import com.example.photoframe.kit.Stage
import com.example.photoframe.kit.WaitingList
import java.util.concurrent.TimeUnit
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.transformLatest
import kotlinx.coroutines.launch

/** Photos are waiting and nothing stands in their way, as far as the last try could tell. */
fun moving(photos: List<QueuedPhoto>, now: Sending) =
    photos.any { it.stage == Stage.Waiting } && (now.id != null || !(now.outOfReach || now.boxFull || now.needsJoin))

/** Ends when nothing is left to send, or when nothing has moved for [patience]. True when photos are still waiting. */
@OptIn(kotlinx.coroutines.ExperimentalCoroutinesApi::class)
private suspend fun WaitingList.untilStuck(patience: Long): Boolean {
    val state: Flow<Pair<Boolean, Boolean>> = combine(photos, sending) { p, s -> p.any { it.stage == Stage.Waiting } to moving(p, s) }
    return state.distinctUntilChanged().transformLatest { (waiting, moving) ->
        if (!waiting) emit(false)
        if (waiting && !moving) {
            delay(patience)
            emit(true)
        }
    }.first()
}

/**
 * Keeps the app running while photos are on their way, also when the person has left it (AP8).
 * The waiting list does the work. This only shows Android's note, "Sending 3 of 12 photos".
 * When there is no way to the frame for a minute it stops, and [SendJob] tries again later.
 */
class SendService : Service() {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main)
    private var work: Job? = null

    /** Every photo that was waiting since the note appeared, so it can say "3 of 12". */
    private val batch = mutableSetOf<String>()

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val list = (application as PhotoFrameApp).list
        try {
            val first = note(list.photos.value)
            if (Build.VERSION.SDK_INT >= 29) startForeground(NOTE, first, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC) else startForeground(NOTE, first)
        } catch (_: IllegalStateException) { // the person has left the app a moment ago, so Android does not allow it
            SendJob.later(this)
            stopSelf()
            return START_NOT_STICKY
        }
        if (work == null) {
            work = scope.launch {
                val notes = launch {
                    val manager = getSystemService(NotificationManager::class.java)
                    list.photos.collect { // only the newest, while this one waits
                        manager.notify(NOTE, note(it))
                        delay(500) // Android drops notes that change too often
                    }
                }
                val left = list.untilStuck(patience = 60_000)
                notes.cancel()
                if (left) SendJob.later(this@SendService)
                stopSelf()
            }
        }
        return START_NOT_STICKY
    }

    /** Android 15 and later give such a service six hours a day. */
    override fun onTimeout(startId: Int, fgsType: Int) {
        SendJob.later(this)
        stopSelf()
    }

    override fun onDestroy() {
        scope.cancel()
        super.onDestroy()
    }

    private fun note(photos: List<QueuedPhoto>): Notification {
        val waiting = photos.filter { it.stage == Stage.Waiting }.map { it.id }
        batch += waiting
        val total = batch.size.coerceAtLeast(1)
        val number = (total - waiting.size + 1).coerceIn(1, total)
        val manager = getSystemService(NotificationManager::class.java)
        manager.createNotificationChannel(NotificationChannel(CHANNEL, getString(R.string.sending_title), NotificationManager.IMPORTANCE_LOW))
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        return Notification.Builder(this, CHANNEL).setSmallIcon(R.drawable.ic_send).setContentTitle(resources.getQuantityString(R.plurals.note, total, number, total))
            .setProgress(total, number - 1, false).setOngoing(true).setOnlyAlertOnce(true).setContentIntent(open).build()
    }

    companion object {
        private const val NOTE = 1
        private const val CHANNEL = "sending"

        /** Only while the app is on the screen. Android does not allow it from the background. */
        fun start(context: Context) {
            try {
                context.startForegroundService(Intent(context, SendService::class.java))
            } catch (_: IllegalStateException) {
                SendJob.later(context)
            }
        }
    }
}

/** Another try later, when Android finds it a good moment and there is a network. */
class SendJob : JobService() {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main)

    override fun onStartJob(params: JobParameters): Boolean {
        val list = (application as PhotoFrameApp).list
        list.wake()
        scope.launch {
            delay(1_000) // until the list has looked again
            jobFinished(params, list.untilStuck(patience = 20_000))
        }
        return true
    }

    /** Android needs the time for something else. True asks for another one. */
    override fun onStopJob(params: JobParameters): Boolean {
        scope.cancel()
        return true
    }

    override fun onDestroy() {
        scope.cancel()
        super.onDestroy()
    }

    companion object {
        fun later(context: Context) {
            val job = JobInfo.Builder(1, ComponentName(context, SendJob::class.java)).setRequiredNetworkType(JobInfo.NETWORK_TYPE_ANY)
                .setMinimumLatency(TimeUnit.MINUTES.toMillis(10)).setBackoffCriteria(TimeUnit.MINUTES.toMillis(30), JobInfo.BACKOFF_POLICY_LINEAR).build()
            context.getSystemService(JobScheduler::class.java).schedule(job)
        }
    }
}
