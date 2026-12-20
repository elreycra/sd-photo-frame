package com.example.photoframe.kit

import java.io.File
import kotlinx.serialization.KSerializer
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json
import kotlinx.serialization.serializer

/** The worked examples both apps share. */
@Serializable
class Vectors(
    val screen: List<Int>, val limit: Int,
    val geometry: List<Crop>, val suggestions: List<Suggestion>, val colours: List<Colour>, val placing: List<Placing>,
) {
    @Serializable class Spot(val picture: List<Double>, val photo: List<Double>)
    @Serializable class Edit(val turns: Int, val tilt: Double, val shape: CropShape, val way: FrameWay, val box: List<Double>)
    @Serializable class Crop(
        val name: String, val photo: List<Int>, val recipe: Edit, val box: List<Double>, val points: List<Spot>,
        val size: List<Int>, val fullSize: List<Int>, val placed: List<Int>,
    )
    @Serializable class Suggestion(val photo: List<Int>, val way: FrameWay, val shape: CropShape, val box: List<Double>)
    @Serializable class Sample(@SerialName("in") val input: List<Int>, val out: List<Int>)
    @Serializable class Colour(val light: Light, val matrix: List<List<Double>>, val samples: List<Sample>)
    @Serializable class Placing(val size: List<Int>, val screen: List<Int>, val placed: List<Int>)

    companion object {
        val shared: Vectors by lazy { read("vectors.json") }
    }
}

/** How the frame is drawn, in frame-look.json. */
@Serializable
class SharedLook(val layers: List<Layer>, val window: Opening, val picture: List<Double>) {
    @Serializable class Layer(val name: String, val size: List<Double>, val corner: Double, val light: String, val dark: String)
    @Serializable class Opening(val size: List<Double>, val corner: Double)
}

private val json = Json { ignoreUnknownKeys = true }
inline fun <reified T> read(name: String): T = read(name, serializer<T>())
fun <T> read(name: String, kind: KSerializer<T>): T = json.decodeFromString(kind, File(System.getProperty("shared"), name).readText())

fun List<Int>.size2() = PixelSize(this[0], this[1])
fun List<Double>.box() = Box(this[0], this[1], this[2], this[3])
fun List<Int>.rect() = PixelRect(this[0], this[1], this[2], this[3])
fun Vectors.Edit.recipe(light: Light = Light()) = Recipe(turns, tilt, shape, way, box.box(), light)
