package com.example.photoframe.editor

import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.example.photoframe.kit.FrameWay
import com.example.photoframe.kit.Geometry
import com.example.photoframe.kit.History
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Screen
import com.example.photoframe.ui.SmallPhoto

enum class Tool { Crop, Turn, Light }

/** What the frame on the wall will do with a picture that was made for another way of hanging. */
enum class Black { None, Sides, AboveAndBelow }

/**
 * One photo in the editor.
 *
 * @param hangs how the real frame hangs, or null when that is not known yet
 */
@Stable
class EditorState(val photo: SmallPhoto, val screen: Screen, val hangs: FrameWay?, history: History) {
    var history by mutableStateOf(history)
        private set

    /** What is on the screen now. It runs ahead of [history] while a finger is moving. */
    var recipe by mutableStateOf(history.current)
        private set
    var tool by mutableStateOf(Tool.Crop)
    var straightening by mutableStateOf(false)

    /** While a finger moves. */
    fun show(r: Recipe) {
        recipe = r
    }

    /** The finger is up: this counts as one change. */
    fun keep() {
        history = history.commit(recipe)
        straightening = false
    }

    fun change(r: Recipe) {
        show(r)
        keep()
    }

    fun undo() = go(history.undo())
    fun startAgain() = go(history.reset())

    private fun go(to: History) {
        history = to
        recipe = to.current
    }

    /** What to warn about, or null when the preview hangs like the real frame. */
    fun blackOnRealFrame(): Black? {
        val real = hangs ?: return null
        if (real == recipe.way) return null
        val place = Geometry.place(Geometry.pictureSize(photo.size, recipe, screen, Geometry.LONGEST_SIDE), screen.size(real))
        return if (place.left > 0) Black.Sides else if (place.top > 0) Black.AboveAndBelow else Black.None
    }
}
