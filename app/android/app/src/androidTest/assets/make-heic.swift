// Makes the HEIC files in this folder, which Android cannot write itself: swift make-heic.swift .

import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers
// The same dots as TestPhoto in the app tests.
let dots: [([Double], Double, Double)] = [([230,30,30],0.2,0.25),([30,160,40],0.5,0.3),([40,60,230],0.8,0.25),([230,200,20],0.25,0.7),([200,40,200],0.55,0.6),([20,190,200],0.8,0.7)]
func make(_ w: Int, _ h: Int, _ rotation: Int, _ type: UTType, _ path: String) {
    let sw = rotation == 6 ? h : w, sh = rotation == 6 ? w : h
    let c = CGContext(data: nil, width: sw, height: sh, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
    if rotation == 6 { c.translateBy(x: CGFloat(h), y: 0); c.rotate(by: .pi / 2) }
    c.setFillColor(CGColor(srgbRed: 0.93, green: 0.93, blue: 0.93, alpha: 1)); c.fill(CGRect(x: 0, y: 0, width: w, height: h))
    let r = Double(min(w, h)) * 0.06
    for d in dots {
        c.setFillColor(CGColor(srgbRed: d.0[0]/255, green: d.0[1]/255, blue: d.0[2]/255, alpha: 1))
        c.fillEllipse(in: CGRect(x: d.1 * Double(w) - r, y: (1 - d.2) * Double(h) - r, width: 2*r, height: 2*r))
    }
    let out = CGImageDestinationCreateWithURL(URL(fileURLWithPath: path) as CFURL, type.identifier as CFString, 1, nil)!
    CGImageDestinationAddImage(out, c.makeImage()!, [kCGImagePropertyOrientation: rotation, kCGImageDestinationLossyCompressionQuality: 0.9,
      kCGImagePropertyGPSDictionary: [kCGImagePropertyGPSLatitude: 10.5, kCGImagePropertyGPSLatitudeRef: "N", kCGImagePropertyGPSLongitude: 60.1, kCGImagePropertyGPSLongitudeRef: "W"],
      kCGImagePropertyExifDictionary: [kCGImagePropertyExifDateTimeOriginal: "2026:07:04 18:05:09"]] as CFDictionary)
    precondition(CGImageDestinationFinalize(out))
}
let dir = CommandLine.arguments[1]
make(3024, 4032, 6, .heic, dir + "/sideways.heic")
make(8064, 6048, 1, .heic, dir + "/48-megapixels.heic")
