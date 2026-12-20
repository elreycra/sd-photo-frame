import CoreImage
import CoreImage.CIFilterBuiltins

/// Draws a text as a code to scan, on this phone. Never with a website, because the text is a key.
public enum CodeImage {
    /// One pixel per square, black on white. Show it without smoothing.
    public static func make(_ text: String) -> CGImage? {
        let f = CIFilter.qrCodeGenerator()
        f.message = Data(text.utf8)
        f.correctionLevel = "M"
        guard let drawn = f.outputImage else { return nil }
        return CIContext().createCGImage(drawn, from: drawn.extent)
    }
}
