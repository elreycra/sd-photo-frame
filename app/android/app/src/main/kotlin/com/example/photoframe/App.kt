package com.example.photoframe

import android.net.Uri
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.PickVisualMediaRequest
import androidx.activity.result.contract.ActivityResultContracts.PickVisualMedia
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.material3.Button
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.example.photoframe.editor.EditorScreen
import com.example.photoframe.editor.EditorState
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.Geometry
import com.example.photoframe.kit.History
import com.example.photoframe.kit.Screen
import com.example.photoframe.photo.PhotoSource
import com.example.photoframe.ui.SmallPhoto
import java.io.File
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** Only enough to try the editor. The real screens come next. */
@Composable
fun App() {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    var editor by remember { mutableStateOf<EditorState?>(null) }
    val pick = rememberLauncherForActivityResult(PickVisualMedia()) { uri: Uri? ->
        if (uri != null) scope.launch {
            editor = withContext(Dispatchers.IO) {
                val copy = File(context.cacheDir, "photo")
                context.contentResolver.openInputStream(uri)!!.use { from -> copy.outputStream().use { from.copyTo(it) } }
                val source = PhotoSource.open(copy)
                EditorState(SmallPhoto(source.load(2048), source.size), Screen(), FrameWay.Landscape, History(Geometry.suggest(source.size, FrameWay.Landscape, Screen())))
            }
        }
    }
    val open = editor
    if (open != null) {
        EditorScreen(open, onCancel = { editor = null }, onDone = { editor = null })
    } else {
        Column(
            Modifier.fillMaxSize().background(MaterialTheme.colorScheme.background).safeDrawingPadding().padding(24.dp),
            Arrangement.Center, Alignment.CenterHorizontally,
        ) {
            Button({ pick.launch(PickVisualMediaRequest(PickVisualMedia.ImageOnly)) }, Modifier.fillMaxWidth().heightIn(min = 56.dp)) {
                Text(stringResource(R.string.edit_title))
            }
        }
    }
}
