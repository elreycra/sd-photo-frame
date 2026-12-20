import AVFoundation
import SwiftUI
import VisionKit

/// The camera, looking for square codes. No picture is kept or sent.
struct CodeCamera: UIViewControllerRepresentable {
    enum Access { case yes, askFirst, no }

    let read: (String) -> Void
    /// The camera stopped and will not come back.
    let lost: () -> Void

    static var access: Access {
        if Trial.scanned != nil { return .askFirst }
        guard DataScannerViewController.isSupported else { return .no }
        switch AVCaptureDevice.authorizationStatus(for: .video) {
        case .authorized: return DataScannerViewController.isAvailable ? .yes : .no
        case .notDetermined: return .askFirst
        default: return .no
        }
    }

    /// The phone's own question. Only after the person has read why.
    static func ask() async -> Bool {
        if Trial.scanned != nil { return true }
        return await AVCaptureDevice.requestAccess(for: .video) && DataScannerViewController.isAvailable
    }

    func makeUIViewController(context: Context) -> DataScannerViewController {
        let c = DataScannerViewController(recognizedDataTypes: [.barcode(symbologies: [.qr])], recognizesMultipleItems: false, isHighlightingEnabled: true)
        c.delegate = context.coordinator
        return c
    }

    func updateUIViewController(_ c: DataScannerViewController, context: Context) {
        context.coordinator.parent = self
        // Also after the person comes back from another app.
        guard context.environment.scenePhase == .active, !c.isScanning else { return }
        do { try c.startScanning() } catch { Task { lost() } }
    }

    static func dismantleUIViewController(_ c: DataScannerViewController, coordinator: Coordinator) { c.stopScanning() }

    func makeCoordinator() -> Coordinator { Coordinator(self) }

    final class Coordinator: NSObject, DataScannerViewControllerDelegate {
        var parent: CodeCamera
        init(_ p: CodeCamera) { parent = p }

        func dataScanner(_ s: DataScannerViewController, didAdd items: [RecognizedItem], allItems: [RecognizedItem]) { pass(items) }
        func dataScanner(_ s: DataScannerViewController, didUpdate items: [RecognizedItem], allItems: [RecognizedItem]) { pass(items) }
        func dataScanner(_ s: DataScannerViewController, becameUnavailableWithError error: DataScannerViewController.ScanningUnavailable) { parent.lost() }

        private func pass(_ items: [RecognizedItem]) {
            for case .barcode(let code) in items { if let text = code.payloadStringValue { parent.read(text) } }
        }
    }
}
