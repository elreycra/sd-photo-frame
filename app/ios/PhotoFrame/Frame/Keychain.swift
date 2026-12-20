import Foundation
import Security

/// Keeps the token of each frame in the Keychain. It stays on this phone, also in backups.
enum Keychain {
    private static func item(_ frame: String) -> [CFString: Any] {
        [kSecClass: kSecClassGenericPassword, kSecAttrService: "frame-token", kSecAttrAccount: frame]
    }

    static func save(_ token: String, for frame: String) -> Bool {
        delete(frame)
        var q = item(frame)
        q[kSecValueData] = Data(token.utf8)
        q[kSecAttrAccessible] = kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly
        return SecItemAdd(q as CFDictionary, nil) == errSecSuccess
    }

    static func token(for frame: String) -> String? {
        var q = item(frame)
        q[kSecReturnData] = true
        var found: CFTypeRef?
        guard SecItemCopyMatching(q as CFDictionary, &found) == errSecSuccess, let data = found as? Data else { return nil }
        return String(decoding: data, as: UTF8.self)
    }

    static func delete(_ frame: String) { SecItemDelete(item(frame) as CFDictionary) }

    /// The Keychain outlives the app. Called when no frame is known, after a fresh install.
    static func deleteAll() {
        SecItemDelete([kSecClass: kSecClassGenericPassword, kSecAttrService: "frame-token"] as CFDictionary)
    }
}
