import Foundation

/// Never invent a word boundary at a truncated edge of an AX range.
struct TextWindow {
    private static let radii = [256, 512, 1024, 2048]

    private enum Step {
        case done(TextWindow)
        case expand
        case stop
    }

    let verifyRange: NSRange
    let verifyRaw: String
    let line: String
    let lineUTF16Count: Int
    let base: Int
    let previousBreak: Int
    let nextBreak: Int

    static func read(
        length: Int, position: Int, direction: Direction,
        japaneseOnly: Bool,
        fetch: (NSRange) -> String?
    ) -> Self? {
        guard length > 0, length <= Int(Int32.max), (0...length).contains(position) else { return nil }
        for radius in radii {
            let start = max(0, position - radius)
            let end = min(length, position + radius)
            let range = NSRange(location: start, length: end - start)
            guard let raw = fetch(range) else { return nil }

            let step = withUnsafeTemporaryAllocation(of: UInt16.self, capacity: range.length) {
                buffer -> Step in
                var count = 0
                for unit in raw.utf16 {
                    if count == range.length {
                        count += 1
                        break
                    }
                    buffer.initializeElement(at: count, to: unit)
                    count += 1
                }
                guard count == range.length else {
                    return (start == 0 && end == length) ? .stop : .expand
                }

                let p = position - start
                if p > 0 && p < count && buffer[p - 1] == 13 && buffer[p] == 10 { return .stop }

                var left = p
                while left > 0 && !isBreak(buffer[left - 1]) { left -= 1 }

                var right = p
                while right < count && !isBreak(buffer[right]) { right += 1 }

                // Allow room to identify a CRLF that straddles the window.
                if (start > 0 && left < 2) || (end < length && right + 1 >= count) {
                    return .expand
                }

                let before =
                    left == 0
                    ? 0 : (left >= 2 && buffer[left - 2] == 13 && buffer[left - 1] == 10 ? 2 : 1)
                let after =
                    right == count
                    ? 0
                    : (right + 1 < count && buffer[right] == 13 && buffer[right + 1] == 10 ? 2 : 1)

                var verifyStart = left - before
                var verifyEnd = right + after

                if japaneseOnly {
                    let japanese: Bool
                    if left < right {
                        japanese = Boundaries.containsJapanese(utf16: buffer, range: left..<right)
                    } else if direction == .right {
                        let adjStart = right + after
                        var adjEnd = adjStart
                        while adjEnd < count && !isBreak(buffer[adjEnd]) { adjEnd += 1 }
                        verifyEnd = adjEnd
                        japanese = Boundaries.containsJapanese(
                            utf16: buffer, range: adjStart..<adjEnd)
                    } else {
                        let adjEnd = left - before
                        var adjStart = adjEnd
                        while adjStart > 0 && !isBreak(buffer[adjStart - 1]) { adjStart -= 1 }
                        verifyStart = adjStart
                        japanese = Boundaries.containsJapanese(
                            utf16: buffer, range: adjStart..<adjEnd)
                    }
                    guard japanese else { return .stop }
                }

                let lineUTF16Count = right - left
                let line: String
                if lineUTF16Count == 0 {
                    line = ""
                } else if left == 0 && right == count {
                    line = raw
                } else {
                    line = String(decoding: buffer[left..<right], as: UTF16.self)
                }

                let relative = p - left
                if relative > 0 && relative < lineUTF16Count {
                    let index = String.Index(utf16Offset: relative, in: line)
                    guard index.samePosition(in: line) != nil else { return .stop }
                }

                let verifyRange = NSRange(location: start + verifyStart, length: verifyEnd - verifyStart)
                let verifyRaw: String
                if verifyStart == 0 && verifyEnd == count {
                    verifyRaw = raw
                } else if verifyStart == left && verifyEnd == right {
                    verifyRaw = line
                } else {
                    verifyRaw = String(decoding: buffer[verifyStart..<verifyEnd], as: UTF16.self)
                }

                return .done(
                    Self(
                        verifyRange: verifyRange, verifyRaw: verifyRaw,
                        line: line, lineUTF16Count: lineUTF16Count, base: start + left,
                        previousBreak: before, nextBreak: after))
            }

            switch step {
            case .done(let window): return window
            case .expand: continue
            case .stop: return nil
            }
        }
        return nil
    }

    @inline(__always)
    private static func isBreak(_ value: UInt16) -> Bool {
        value == 10 || value == 13 || value == 0x2028 || value == 0x2029
    }
}
