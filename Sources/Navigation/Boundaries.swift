import Foundation

/// All offsets are UTF-16. A prediction can never split a Swift Character.
enum Boundaries {
    private enum Kind { case digit, latin, dot, space, isolated, other }

    static func containsJapanese(_ text: String) -> Bool {
        text.unicodeScalars.contains {
            switch $0.value {
            case 0x3005, 0x3040...0x30FF, 0x3400...0x4DBF, 0x4E00...0x9FFF,
                0xF900...0xFAFF, 0xFF66...0xFF9F, 0x20000...0x323AF:
                return true
            default: return false
            }
        }
    }

    static func containsJapanese(
        utf16 units: UnsafeMutableBufferPointer<UInt16>, range: Range<Int>
    ) -> Bool {
        var i = range.lowerBound
        let end = range.upperBound
        while i < end {
            let u = units[i]
            switch u {
            case 0x3005, 0x3040...0x30FF, 0x3400...0x4DBF, 0x4E00...0x9FFF,
                0xF900...0xFAFF, 0xFF66...0xFF9F:
                return true
            case 0xD840...0xD888:
                // Surrogate pairs covering U+20000...U+323AF (0xD840 0xDC00 ... 0xD888 0xDFAF).
                if i + 1 < end {
                    let low = units[i + 1]
                    if (0xDC00...0xDFFF).contains(low) && (u < 0xD888 || low <= 0xDFAF) {
                        return true
                    }
                }
            default:
                break
            }
            i += 1
        }
        return false
    }

    private static func kind(_ character: Character) -> Kind {
        let scalars = character.unicodeScalars
        guard let first = scalars.first else { return .other }
        if scalars.index(after: scalars.startIndex) == scalars.endIndex {
            switch first.value {
            case 0x3041...0x3096, 0x30A1...0x30FA, 0x3400...0x4DBF, 0x4E00...0x9FFF,
                0x30FC, 0x3005:
                return .other
            case 48...57, 0xFF10...0xFF19:
                return .digit
            case 65...90, 97...122, 0xFF21...0xFF3A, 0xFF41...0xFF5A:
                return .latin
            case 46, 0xFF0E:
                return .dot
            case 0x20, 0x09, 0x3000:
                return .space
            case 0x3001, 0x3002, 0xFF01, 0xFF0C, 0xFF1F, 0x300C, 0x300D,
                0x300E, 0x300F, 0xFF08, 0xFF09:
                return .isolated
            default:
                break
            }
        }
        if character.isWhitespace { return .space }
        if character.isPunctuation || scalars.contains(where: { $0.properties.isEmoji }) {
            return .isolated
        }
        return .other
    }

    @inline(__always)
    private static func shouldStop<Predictions: RandomAccessCollection>(
        _ previous: Kind, _ current: Kind, at offset: Int,
        predictions: Predictions, predIndex: inout Int
    ) -> Bool where Predictions.Element: BinaryInteger, Predictions.Index == Int {
        switch (previous, current) {
        case (.digit, .digit), (.latin, .latin), (.digit, .latin), (.latin, .digit),
            (.space, .space):
            return false
        case (.other, .other):
            while predIndex < predictions.endIndex && Int(predictions[predIndex]) < offset {
                predIndex += 1
            }
            return predIndex < predictions.endIndex && Int(predictions[predIndex]) == offset
        default:
            return true
        }
    }

    /// Streams stops in strictly ascending UTF-16 order using 1-character lookahead.
    /// `predictions` must be strictly ascending UTF-16 offsets.
    private static func forEachStop<Predictions: RandomAccessCollection>(
        in line: String,
        predictions: Predictions,
        _ visit: (Int) -> Bool
    ) where Predictions.Element: BinaryInteger, Predictions.Index == Int {
        guard visit(0) else { return }
        var iterator = line.makeIterator()
        guard let first = iterator.next() else { return }
        var prevAdj = kind(first)
        var currOffset = first.utf16.count
        guard let second = iterator.next() else {
            _ = visit(currOffset)
            return
        }
        var currRaw = kind(second)
        var nextOffset = currOffset + second.utf16.count
        var predIndex = predictions.startIndex

        while let next = iterator.next() {
            let nextRaw = kind(next)
            // Treat dots between digits as part of the run before isolating punctuation.
            let currAdj: Kind =
                (currRaw == .dot && prevAdj == .digit && nextRaw == .digit) ? .latin : currRaw
            if shouldStop(
                prevAdj, currAdj, at: currOffset,
                predictions: predictions, predIndex: &predIndex)
            {
                guard visit(currOffset) else { return }
            }
            prevAdj = currAdj
            currRaw = nextRaw
            currOffset = nextOffset
            nextOffset += next.utf16.count
        }

        if shouldStop(
            prevAdj, currRaw, at: currOffset,
            predictions: predictions, predIndex: &predIndex)
        {
            guard visit(currOffset) else { return }
        }
        _ = visit(nextOffset)
    }

    static func stops(in line: String, predictions: [Int]) -> [Int] {
        var result = [Int]()
        result.reserveCapacity(predictions.count + 2)
        forEachStop(in: line, predictions: predictions) { stop in
            result.append(stop)
            return true
        }
        return result
    }

    static func nextStop<Predictions: RandomAccessCollection>(
        from position: Int, direction: Direction,
        in line: String, predictions: Predictions
    ) -> Int? where Predictions.Element: BinaryInteger, Predictions.Index == Int {
        var result: Int?
        if direction == .right {
            forEachStop(in: line, predictions: predictions) { stop in
                if stop > position {
                    result = stop
                    return false
                }
                return true
            }
        } else {
            forEachStop(in: line, predictions: predictions) { stop in
                if stop >= position { return false }
                result = stop
                return true
            }
        }
        return result
    }
}
