import SwiftUI

/// Colours of app/shared/app-design.md. The accent colour is in the asset catalog.
extension Color {
    static let wall = Color(light: 0xE9E4DB, dark: 0x2B2927)
    static let moulding = Color(light: 0x2E2824, dark: 0x15120F)
    static let mouldingEdge = Color(light: 0x4A423C, dark: 0x5A514A)
    static let mat = Color(light: 0xF8F5EE, dark: 0xF8F5EE)
    /// Text and icons on top of the accent colour.
    static let onAccent = Color(light: 0xFFFFFF, dark: 0x10302E)

    init(light: UInt32, dark: UInt32) {
        self.init(uiColor: UIColor { $0.userInterfaceStyle == .dark ? UIColor(hex: dark) : UIColor(hex: light) })
    }
}

extension UIColor {
    nonisolated convenience init(hex: UInt32) {
        self.init(red: CGFloat(hex >> 16 & 255) / 255, green: CGFloat(hex >> 8 & 255) / 255, blue: CGFloat(hex & 255) / 255, alpha: 1)
    }
}

enum Size {
    /// The least height of anything that can be pressed.
    static let touch: CGFloat = 48
    static let corner: CGFloat = 12
}

/// A large button. `main` is for the one thing a screen is about.
struct LargeButton: ButtonStyle {
    var main = false
    var colour = Color.accentColor
    @Environment(\.isEnabled) private var enabled

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.body.weight(.semibold))
            .multilineTextAlignment(.center)
            .padding(.horizontal, 16)
            .padding(.vertical, 12)
            .frame(maxWidth: .infinity, minHeight: 54)
            .foregroundStyle(main ? Color.onAccent : colour)
            .background(main ? colour : colour.opacity(0.12), in: .rect(cornerRadius: 14))
            .opacity(enabled ? (configuration.isPressed ? 0.75 : 1) : 0.4)
            .contentShape(.rect)
    }
}

extension ButtonStyle where Self == LargeButton {
    static var large: LargeButton { LargeButton() }
    static var largeMain: LargeButton { LargeButton(main: true) }
    static var largeDelete: LargeButton { LargeButton(colour: .red) }
}

/// One of a few choices next to each other: an icon with its word, and clear when chosen.
struct ChoiceButton: View {
    let title: String
    let icon: String
    let chosen: Bool
    var sideBySide = false
    /// Takes the width its word needs, so the word is never broken.
    var oneLine = false
    let action: () -> Void
    @ScaledMetric(relativeTo: .title3) private var iconHeight = 24.0

    var body: some View {
        Button(action: action) {
            Group {
                if sideBySide {
                    Label(title, systemImage: icon).frame(maxWidth: .infinity, alignment: .leading)
                } else {
                    VStack(spacing: 4) {
                        Image(systemName: icon).font(.title3).frame(height: iconHeight)
                        if oneLine {
                            Text(title).fixedSize()
                        } else {
                            Text(title).multilineTextAlignment(.center).lineLimit(2).minimumScaleFactor(0.85)
                        }
                    }
                }
            }
            .font(.body)
            .fontWeight(chosen ? .semibold : .regular)
            .padding(.horizontal, 6)
            .padding(.vertical, 6)
            .frame(maxWidth: .infinity, minHeight: Size.touch, maxHeight: .infinity)
            .foregroundStyle(chosen ? Color.accentColor : Color.primary)
            .background(chosen ? Color.accentColor.opacity(0.16) : Color.primary.opacity(0.05), in: .rect(cornerRadius: Size.corner))
            .overlay { if chosen { RoundedRectangle(cornerRadius: Size.corner).strokeBorder(Color.accentColor, lineWidth: 2) } }
            .contentShape(.rect)
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(chosen ? .isSelected : [])
    }
}
