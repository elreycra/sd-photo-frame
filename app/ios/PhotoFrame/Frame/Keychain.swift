import Foundation
import Security

/// Keeps the token of each frame, and the invite, in the Keychain. They stay on this phone,
/// also in backups.
enum Keychain {
    enum Kind: String { case token = "frame-token", invite = "invite" }

    private static func item(_ kind: Kind, _ name: String) -> [CFString: Any] {
        [kSecClass: kSecClassGenericPassword, kSecAttrService: kind.rawValue, kSecAttrAccount: name]
    }

    @discardableResult
    static func save(_ kind: Kind, _ secret: Data, for name: String) -> Bool {
        delete(kind, name)
        var q = item(kind, name)
        q[kSecValueData] = secret
        q[kSecAttrAccessible] = kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly
        return SecItemAdd(q as CFDictionary, nil) == errSecSuccess
    }

    static func read(_ kind: Kind, _ name: String) -> Data? {
        var q = item(kind, name)
        q[kSecReturnData] = true
        var found: CFTypeRef?
        return SecItemCopyMatching(q as CFDictionary, &found) == errSecSuccess ? found as? Data : nil
    }

    static func delete(_ kind: Kind, _ name: String) { SecItemDelete(item(kind, name) as CFDictionary) }

    /// The Keychain outlives the app. Called when nothing is known, after a fresh install.
    static func deleteAll(_ kind: Kind) {
        SecItemDelete([kSecClass: kSecClassGenericPassword, kSecAttrService: kind.rawValue] as CFDictionary)
    }
}
