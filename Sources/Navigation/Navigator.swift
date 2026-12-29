import Foundation

public enum Direction: Equatable, Hashable, Sendable { case left, right }

enum Navigator {
    static func target(
        window: TextWindow, selection: NSRange,
        direction: Direction, segmenter: Segmenter
    ) -> Int? {
        if selection.length > 0 {
            return direction == .left ? selection.location : NSMaxRange(selection)
        }
        let relative = selection.location - window.base
        if direction == .left && relative == 0 { return window.base - window.previousBreak }
        if direction == .right && relative == window.lineUTF16Count {
            return selection.location + window.nextBreak
        }
        guard
            let maybeStop = segmenter.withEnds(
                in: window.line, utf16Count: window.lineUTF16Count,
                { predictions in
                    Boundaries.nextStop(
                        from: relative, direction: direction,
                        in: window.line, predictions: predictions)
                }),
            let stop = maybeStop
        else { return nil }
        return window.base + stop
    }
}
