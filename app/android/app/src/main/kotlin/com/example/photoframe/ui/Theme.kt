package com.example.photoframe.ui

import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

/** The colours of app/shared/app-design.md that are not for buttons and text. */
class FrameColours(val moulding: Color, val mouldingEdge: Color, val mat: Color)

private val lightFrame = FrameColours(Color(0xFF2E2824), Color(0xFF453D37), Color(0xFFF8F5EE))
private val darkFrame = FrameColours(Color(0xFF15120F), Color(0xFF57504A), Color(0xFFF8F5EE))
val LocalFrameColours = staticCompositionLocalOf { lightFrame }

private val light = lightColorScheme(
    primary = Color(0xFF1F5F5B), onPrimary = Color.White,
    primaryContainer = Color(0xFFCFE3E0), onPrimaryContainer = Color(0xFF0C3330),
    secondary = Color(0xFF1F5F5B), onSecondary = Color.White,
    secondaryContainer = Color(0xFFCFE3E0), onSecondaryContainer = Color(0xFF0C3330),
    background = Color(0xFFE9E4DB), onBackground = Color(0xFF2A2622),
    surface = Color(0xFFFBF9F4), onSurface = Color(0xFF2A2622),
    surfaceVariant = Color(0xFFEBE6DD), onSurfaceVariant = Color(0xFF574F47),
    surfaceContainerLowest = Color.White, surfaceContainerLow = Color(0xFFFBF9F4), surfaceContainer = Color(0xFFF5F1EA),
    surfaceContainerHigh = Color(0xFFF1ECE4), surfaceContainerHighest = Color(0xFFEBE6DD),
    outline = Color(0xFF857B70), outlineVariant = Color(0xFFD3CBBF),
    error = Color(0xFFA6291F), onError = Color.White,
)

private val dark = darkColorScheme(
    primary = Color(0xFF7FC4BD), onPrimary = Color(0xFF06302D),
    primaryContainer = Color(0xFF2C4A47), onPrimaryContainer = Color(0xFFD2EDEA),
    secondary = Color(0xFF7FC4BD), onSecondary = Color(0xFF06302D),
    secondaryContainer = Color(0xFF2C4A47), onSecondaryContainer = Color(0xFFD2EDEA),
    background = Color(0xFF2B2927), onBackground = Color(0xFFF1ECE4),
    surface = Color(0xFF1E1C1A), onSurface = Color(0xFFF1ECE4),
    surfaceVariant = Color(0xFF3A3633), onSurfaceVariant = Color(0xFFD0C8BD),
    surfaceContainerLowest = Color(0xFF151312), surfaceContainerLow = Color(0xFF1E1C1A), surfaceContainer = Color(0xFF252220),
    surfaceContainerHigh = Color(0xFF302C2A), surfaceContainerHighest = Color(0xFF3A3633),
    outline = Color(0xFF9C9287), outlineVariant = Color(0xFF4C4641),
    error = Color(0xFFF4B5AE), onError = Color(0xFF5C120B),
)

/** Nothing is smaller than 17, because grandparents use this. */
private val type = Typography().run {
    copy(
        headlineMedium = headlineMedium.copy(fontSize = 28.sp, lineHeight = 36.sp, fontWeight = FontWeight.SemiBold),
        titleLarge = titleLarge.copy(fontSize = 22.sp, lineHeight = 28.sp, fontWeight = FontWeight.SemiBold),
        titleMedium = titleMedium.copy(fontSize = 18.sp, lineHeight = 24.sp, fontWeight = FontWeight.SemiBold),
        titleSmall = titleSmall.copy(fontSize = 17.sp, lineHeight = 22.sp),
        bodyLarge = bodyLarge.copy(fontSize = 18.sp, lineHeight = 26.sp, letterSpacing = 0.sp),
        bodyMedium = bodyMedium.copy(fontSize = 17.sp, lineHeight = 24.sp, letterSpacing = 0.sp),
        bodySmall = bodySmall.copy(fontSize = 17.sp, lineHeight = 24.sp, letterSpacing = 0.sp),
        labelLarge = labelLarge.copy(fontSize = 17.sp, lineHeight = 22.sp, letterSpacing = 0.sp),
        labelMedium = labelMedium.copy(fontSize = 17.sp, lineHeight = 22.sp, letterSpacing = 0.sp),
        labelSmall = labelSmall.copy(fontSize = 17.sp, lineHeight = 22.sp, letterSpacing = 0.sp),
    )
}

@Composable
fun PhotoFrameTheme(darkTheme: Boolean = isSystemInDarkTheme(), content: @Composable () -> Unit) {
    CompositionLocalProvider(LocalFrameColours provides if (darkTheme) darkFrame else lightFrame) {
        MaterialTheme(colorScheme = if (darkTheme) dark else light, typography = type, content = content)
    }
}
