#if os(macOS)
import CoreGraphics

/// The arrow itself is fixed. Only these four flags participate in matching.
public struct ArrowShortcut: Equatable {
    public static let allowed: CGEventFlags = [.maskControl, .maskAlternate, .maskShift, .maskCommand]
    public let flags: CGEventFlags

    public init(stored: Int, legacyControl: Bool = false) {
        let candidate = CGEventFlags(rawValue: UInt64(clamping: stored))
        if !candidate.isEmpty && candidate.isSubset(of: Self.allowed) {
            flags = candidate
        } else {
            flags = legacyControl ? [.maskControl, .maskAlternate] : .maskAlternate
        }
    }

    public var symbols: String {
        var text = ""
        if flags.contains(.maskControl) { text += "⌃" }
        if flags.contains(.maskAlternate) { text += "⌥" }
        if flags.contains(.maskShift) { text += "⇧" }
        if flags.contains(.maskCommand) { text += "⌘" }
        return text
    }

    public func matches(_ input: CGEventFlags) -> Bool {
        input.intersection(Self.allowed) == flags
    }
}
#endif
