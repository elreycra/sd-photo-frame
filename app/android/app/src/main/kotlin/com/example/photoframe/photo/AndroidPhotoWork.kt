package com.example.photoframe.photo

import android.app.ActivityManager
import android.content.Context
import com.example.photoframe.kit.PhotoFacts
import com.example.photoframe.kit.PhotoWork
import com.example.photoframe.kit.Recipe
import com.example.photoframe.kit.Screen
import java.io.File

class AndroidPhotoWork(context: Context) : PhotoWork {
    private val manager = context.getSystemService(ActivityManager::class.java)

    override fun look(photo: File): PhotoFacts = PhotoSource.open(photo).let { PhotoFacts(it.size, it.takenAt) }

    override fun finish(photo: File, recipe: Recipe, screen: Screen, fullSize: Boolean, to: File): Boolean {
        val free = ActivityManager.MemoryInfo().also(manager::getMemoryInfo).availMem
        return PictureMaker.finish(PhotoSource.open(photo), recipe, screen, fullSize, free, to).reduced
    }
}
