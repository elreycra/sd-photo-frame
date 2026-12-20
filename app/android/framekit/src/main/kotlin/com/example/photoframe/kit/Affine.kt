package com.example.photoframe.kit

import kotlin.math.cos
import kotlin.math.sin

data class Point(val x: Double, val y: Double)

/** x' = a x + c y + tx and y' = b x + d y + ty. */
data class Affine(val a: Double, val b: Double, val c: Double, val d: Double, val tx: Double, val ty: Double) {
    fun apply(x: Double, y: Double) = Point(a * x + c * y + tx, b * x + d * y + ty)

    /** This one first, then [o]. */
    fun then(o: Affine) = Affine(
        a = a * o.a + b * o.c, b = a * o.b + b * o.d,
        c = c * o.a + d * o.c, d = c * o.b + d * o.d,
        tx = tx * o.a + ty * o.c + o.tx, ty = tx * o.b + ty * o.d + o.ty,
    )

    fun inverted(): Affine {
        val det = a * d - b * c
        return Affine(
            a = d / det, b = -b / det, c = -c / det, d = a / det,
            tx = (c * ty - d * tx) / det, ty = (b * tx - a * ty) / det,
        )
    }

    companion object {
        val identity = Affine(1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
        fun move(x: Double, y: Double) = Affine(1.0, 0.0, 0.0, 1.0, x, y)
        fun scale(x: Double, y: Double) = Affine(x, 0.0, 0.0, y, 0.0, 0.0)

        /** Clockwise on a screen, where y goes down. */
        fun rotate(degrees: Double): Affine {
            val r = Math.toRadians(degrees)
            return Affine(cos(r), sin(r), -sin(r), cos(r), 0.0, 0.0)
        }
    }
}
