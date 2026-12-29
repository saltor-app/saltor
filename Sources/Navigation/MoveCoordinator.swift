import Foundation

public struct Selection: Equatable, Sendable {
    public let length: Int
    public let range: NSRange

    public init?(length: Int, range: NSRange) {
        guard length >= 0, length <= Int(Int32.max),
            (0...length).contains(range.location),
            (0...(length - range.location)).contains(range.length)
        else { return nil }
        self.length = length
        self.range = range
    }
}

public protocol TextFieldAccess {
    // All calls must refer to the same element and respect the transaction's deadline.
    func inspect() -> Selection?
    func read(_ range: NSRange) -> String?
    func stillFocused() -> Bool
    func setAndVerify(position: Int) -> Bool
}

public enum MoveResult: Equatable, Sendable {
    case pass, cancelled, uncertain
    case arrived(Int)

    public var consumesKey: Bool { self != .pass }
}

/// Synchronous on the tap thread. A write attempt always consumes the original key.
public final class MoveCoordinator {
    private let segmenter: Segmenter
    public init(segmenter: Segmenter) { self.segmenter = segmenter }

    public func move(
        in field: TextFieldAccess, direction: Direction,
        japaneseOnly: Bool, expected: Int? = nil,
        expired: () -> Bool
    ) -> MoveResult {
        guard !expired(), let first = field.inspect() else { return .pass }
        if let expected, first.range != NSRange(location: expected, length: 0) { return .cancelled }
        let anchor = direction == .left ? first.range.location : NSMaxRange(first.range)
        guard
            let window = TextWindow.read(
                length: first.length, position: anchor,
                direction: direction, japaneseOnly: japaneseOnly, fetch: field.read),
            !expired(),
            let target = Navigator.target(
                window: window, selection: first.range,
                direction: direction, segmenter: segmenter),
            (0...first.length).contains(target), !expired()
        else { return .pass }

        if first.range == NSRange(location: target, length: 0) {
            return field.stillFocused() ? .arrived(target) : .cancelled
        }

        // Compare original code units, not canonically equivalent Swift Strings.
        guard field.inspect() == first,
            field.stillFocused(),
            let fresh = field.read(window.verifyRange),
            fresh.utf16.elementsEqual(window.verifyRaw.utf16)
        else { return .cancelled }
        guard !expired() else { return .pass }
        return field.setAndVerify(position: target) ? .arrived(target) : .uncertain
    }
}
