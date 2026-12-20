import SwiftUI

/// A slider with its word, its value, and a way back to the middle: the small button, or a
/// double tap.
struct SliderRow: View {
    let title: String
    @Binding var value: Double
    let range: ClosedRange<Double>
    /// The value the small button goes back to.
    var middle = 0.0
    /// Near the middle the slider stays on it, so it can be found by hand.
    var sticky = 0.0
    let text: (Double) -> String
    var moving: (Bool) -> Void = { _ in }
    let done: () -> Void
    @Environment(\.dynamicTypeSize) private var textSize
    @State private var held = false

    var body: some View {
        let layout = textSize.isAccessibilitySize ? AnyLayout(VStackLayout(alignment: .leading, spacing: 0)) : AnyLayout(HStackLayout(spacing: 12))
        layout {
            Text(title).frame(minWidth: 88, alignment: .leading).accessibilityHidden(true)
            HStack(spacing: 8) {
                Slider(value: Binding(get: { value }, set: set), in: range) { Text(title) } onEditingChanged: { on in
                    held = on
                    moving(on)
                    if !on { done() }
                }
                .accessibilityValue(text(value))
                .background {
                    if middle > range.lowerBound {
                        Capsule().fill(.primary.opacity(0.35)).frame(width: 2, height: 16)
                    }
                }
                Button(action: back) {
                    HStack(spacing: 4) {
                        Text(text(value)).monospacedDigit().lineLimit(1).minimumScaleFactor(0.7)
                        if !isMiddle { Image(systemName: "arrow.counterclockwise").font(.footnote.weight(.bold)) }
                    }
                    .frame(width: textSize.isAccessibilitySize ? 120 : 64, height: Size.touch, alignment: .trailing)
                    .contentShape(.rect)
                }
                .buttonStyle(.plain)
                .foregroundStyle(isMiddle ? Color.secondary : Color.accentColor)
                .disabled(isMiddle)
                .accessibilityLabel("Put \(title) back")
            }
        }
        .frame(minHeight: Size.touch)
        .simultaneousGesture(TapGesture(count: 2).onEnded(back))
        .sensoryFeedback(.selection, trigger: isMiddle) { _, now in now && held }
    }

    private var isMiddle: Bool { abs(value - middle) < 1e-9 }

    private func set(_ new: Double) {
        value = abs(new - middle) <= sticky ? middle : new
        // VoiceOver moves the slider without holding it.
        if !held { done() }
    }

    private func back() {
        guard !isMiddle else { return }
        value = middle
        done()
    }
}
