package com.example.photoframe.screens

import android.Manifest
import android.content.pm.PackageManager
import android.util.Size
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts.RequestPermission
import androidx.camera.core.Camera
import androidx.camera.core.CameraSelector
import androidx.camera.core.CameraState
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.ImageProxy
import androidx.camera.core.Preview
import androidx.camera.core.resolutionselector.ResolutionSelector
import androidx.camera.core.resolutionselector.ResolutionStrategy
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.lifecycle.awaitInstance
import androidx.camera.view.PreviewView
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.content.ContextCompat
import androidx.lifecycle.Observer
import androidx.lifecycle.compose.LocalLifecycleOwner
import com.example.photoframe.R
import com.example.photoframe.kit.CodeReader
import com.example.photoframe.ui.Body
import com.example.photoframe.ui.Heading
import com.example.photoframe.ui.Kind
import com.example.photoframe.ui.LargeButton
import com.example.photoframe.ui.Notice
import com.example.photoframe.ui.Scrolling
import com.example.photoframe.ui.lowScreen
import java.util.concurrent.Executors
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.awaitCancellation

/** Scans the code on the frame or the one of an [invite]. [noCamera] goes back to typing, when the camera is refused or does not work. */
@Composable
fun Scan(joining: JoinModel, invite: Boolean, noCamera: () -> Unit) {
    val context = LocalContext.current
    var allowed by remember {
        mutableStateOf(ContextCompat.checkSelfPermission(context, Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED)
    }
    val ask = rememberLauncherForActivityResult(RequestPermission()) { if (it) allowed = true else noCamera() }
    if (!allowed) {
        Scrolling {
            Icon(painterResource(R.drawable.ic_scan), null, Modifier.padding(top = 24.dp).size(72.dp), tint = MaterialTheme.colorScheme.primary)
            Heading(stringResource(if (invite) R.string.scan_code else R.string.scan))
            Body(stringResource(if (invite) R.string.scan_why_invite else R.string.scan_why))
            LargeButton(stringResource(R.string.use_camera), { ask.launch(Manifest.permission.CAMERA) }, kind = Kind.Main)
        }
        return
    }
    val about = stringResource(R.string.scan_seen)
    val picture = @Composable { modifier: Modifier ->
        Box(modifier.clip(RoundedCornerShape(22.dp)).background(Color.Black).semantics { contentDescription = about }, Alignment.Center) {
            CircularProgressIndicator(color = Color.White) // covered as soon as the camera has started
            CodeCamera({ joining.saw(it, invite) }, noCamera)
            if (joining.busy) Box(Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.6f)), Alignment.Center) { CircularProgressIndicator(color = Color.White) }
        }
    }
    val words: @Composable ColumnScope.() -> Unit = {
        Body(stringResource(if (joining.busy) R.string.connecting else if (invite) R.string.scan_how_invite else R.string.scan_how))
        joining.problem?.let {
            // Another code is read by itself. After silence the same one has to be tried again.
            val again = it !in listOf(R.string.scan_not_ours, R.string.scan_old, R.string.invite_bad, R.string.unsent_here)
            Notice(stringResource(it), icon = R.drawable.ic_warning, button = if (again) stringResource(R.string.try_again) else null, onClick = joining::fresh)
        }
    }
    if (lowScreen()) {
        Row(Modifier.fillMaxSize().padding(start = 20.dp, bottom = 28.dp)) {
            picture(Modifier.weight(1f).fillMaxHeight())
            Box(Modifier.weight(1f)) { Scrolling(words) }
        }
    } else {
        Column(Modifier.fillMaxSize().padding(horizontal = 20.dp), Arrangement.spacedBy(4.dp)) {
            picture(Modifier.fillMaxWidth().weight(1.2f))
            Box(Modifier.weight(1f)) { Scrolling(words) }
        }
    }
}

/** Shows what the camera sees and reads every code in it. No picture is kept or sent. */
@Composable
private fun CodeCamera(saw: (String) -> Unit, failed: () -> Unit) {
    val context = LocalContext.current
    val owner = LocalLifecycleOwner.current
    val nowSaw by rememberUpdatedState(saw)
    val nowFailed by rememberUpdatedState(failed)
    val view = remember {
        // Drawn inside the window, so its corners can be round.
        PreviewView(context).apply {
            implementationMode = PreviewView.ImplementationMode.COMPATIBLE
            setBackgroundColor(android.graphics.Color.TRANSPARENT)
        }
    }
    LaunchedEffect(owner) {
        val main = ContextCompat.getMainExecutor(context)
        val reading = Executors.newSingleThreadExecutor()
        val preview = Preview.Builder().build().apply { surfaceProvider = view.surfaceProvider }
        val size = ResolutionSelector.Builder()
            .setResolutionStrategy(ResolutionStrategy(Size(1280, 720), ResolutionStrategy.FALLBACK_RULE_CLOSEST_HIGHER_THEN_LOWER)).build()
        val pictures = ImageAnalysis.Builder().setResolutionSelector(size).setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST).build()
        val reader = CodeReader()
        pictures.setAnalyzer(reading) { image ->
            val text = image.use { reader.read(it) }
            if (text != null) main.execute { nowSaw(text) }
        }
        val troubles = Observer<CameraState> {
            if (it.error?.type == CameraState.ErrorType.CRITICAL) nowFailed() // switched off in the phone's settings, for example
        }
        var cameras: ProcessCameraProvider? = null
        var camera: Camera? = null
        try {
            cameras = ProcessCameraProvider.awaitInstance(context)
            val which = if (cameras.hasCamera(CameraSelector.DEFAULT_BACK_CAMERA)) CameraSelector.DEFAULT_BACK_CAMERA else CameraSelector.DEFAULT_FRONT_CAMERA
            camera = cameras.bindToLifecycle(owner, which, preview, pictures)
            camera.cameraInfo.cameraState.observe(owner, troubles)
            awaitCancellation()
        } catch (e: CancellationException) {
            throw e
        } catch (_: Exception) { // no camera after all, or it is broken
            nowFailed()
        } finally {
            camera?.cameraInfo?.cameraState?.removeObserver(troubles)
            cameras?.unbind(preview, pictures)
            pictures.clearAnalyzer()
            reading.shutdown()
        }
    }
    AndroidView({ view }, Modifier.fillMaxSize())
}

/** The first plane of a camera picture is its brightness. */
private fun CodeReader.read(image: ImageProxy): String? {
    val light = image.planes[0]
    val bytes = ByteArray(light.buffer.remaining()).also(light.buffer::get)
    return read(bytes, light.rowStride, image.width, image.height)
}
