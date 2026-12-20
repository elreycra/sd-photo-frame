import SwiftUI

/// Something the person should know, in plain words, with a way to fix it if there is one.
struct Notice: View {
    let text: String
    var icon = "info.circle"
    var button: String?
    var action: () -> Void = {}

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label(text, systemImage: icon)
                .font(.body)
                .fixedSize(horizontal: false, vertical: true)
                .frame(maxWidth: .infinity, alignment: .leading)
            if let button { Button(button, action: action).buttonStyle(.large) }
        }
        .padding(14)
        .background(Color(.systemBackground).opacity(0.8), in: .rect(cornerRadius: 14))
    }
}

/// Asks to join again in a sheet, when the frame does not know this phone any more.
struct JoinAgainNotice: View {
    @State private var joining = false

    var body: some View {
        Notice(text: "Your frame does not know this phone any more. Your photos are safe and will wait.", icon: "exclamationmark.triangle",
               button: "Join again") { joining = true }
            .sheet(isPresented: $joining) { JoinView(again: true) }
    }
}
