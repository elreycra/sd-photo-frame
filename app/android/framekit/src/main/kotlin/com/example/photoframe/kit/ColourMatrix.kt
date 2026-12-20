package com.example.photoframe.kit

/** Brightness, contrast and colour as one matrix on sRGB values from 0 to 1. */
class ColourMatrix(light: Light) {
    /** Three rows of red, green, blue and a fixed part. */
    val rows: List<List<Double>>

    init {
        val b = light.brightness / 100
        val c = light.contrast / 100
        val s = light.colour / 100
        val sat = if (s < 0) 1 + s else 1 + 0.8 * s
        val con = if (c < 0) 1 + 0.5 * c else 1 + 0.6 * c
        val grey = listOf(0.2126, 0.7152, 0.0722)
        rows = List(3) { i ->
            List(3) { j -> con * ((1 - sat) * grey[j] + if (i == j) sat else 0.0) } + (0.5 * (1 - con) + 0.25 * b)
        }
    }

    fun apply(rgb: List<Int>): List<Int> = rows.map { row ->
        val x = row[3] + (0..2).sumOf { row[it] * rgb[it] / 255 }
        Geometry.round(x.coerceIn(0.0, 1.0) * 255)
    }

    /** The 20 numbers Android's ColorMatrix wants, where the fixed part counts from 0 to 255. */
    fun android(): FloatArray {
        val out = FloatArray(20)
        rows.forEachIndexed { i, row ->
            for (j in 0..2) out[i * 5 + j] = row[j].toFloat()
            out[i * 5 + 4] = (row[3] * 255).toFloat()
        }
        out[18] = 1f
        return out
    }
}
