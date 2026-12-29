/// A key's first down owns all its repeats and its up, even if modifiers change.
public struct PressRouter: Sendable {
    private enum State: Sendable {
        case idle
        case passing
        case moving(Int)
        case cancelled

        var isOwned: Bool {
            switch self {
            case .moving, .cancelled: return true
            case .idle, .passing: return false
            }
        }
    }

    private var left: State = .idle
    private var right: State = .idle

    public init() {}

    public var hasOwnedKeys: Bool { left.isOwned || right.isOwned }

    private subscript(key: Direction) -> State {
        get { key == .left ? left : right }
        set {
            if key == .left {
                left = newValue
            } else {
                right = newValue
            }
        }
    }

    public mutating func release(_ key: Direction) -> Bool {
        let previous = self[key]
        self[key] = .idle
        return previous.isOwned
    }

    public mutating func press(
        _ key: Direction, repeating: Bool, matches: @autoclosure () -> Bool,
        move: (Int?) -> MoveResult
    ) -> Bool {
        var expected: Int?
        if repeating {
            switch self[key] {
            case .idle, .passing: return false
            case .cancelled: return true
            case .moving(let p): expected = p
            }
        }
        let result = matches() ? move(expected) : .pass
        switch result {
        case .arrived(let p): self[key] = .moving(p)
        case .pass where !repeating: self[key] = .passing
        default: self[key] = .cancelled
        }
        return repeating || result.consumesKey
    }
}
