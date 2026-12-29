#if os(macOS)
import CoreGraphics
import Navigation
import XCTest

final class ArrowShortcutTests: XCTestCase {
    func testDefaultAndLegacyChoice() {
        XCTAssertEqual(ArrowShortcut(stored: 0).flags, .maskAlternate)
        XCTAssertEqual(ArrowShortcut(stored: 0, legacyControl: true).symbols, "⌃⌥")
        XCTAssertEqual(ArrowShortcut(stored: -1).symbols, "⌥")
        XCTAssertEqual(ArrowShortcut(stored: Int.max).symbols, "⌥")
        XCTAssertEqual(ArrowShortcut(stored: Int(ArrowShortcut.allowed.rawValue)).symbols, "⌃⌥⇧⌘")
    }

    func testExactMatchForAllCombinations() {
        let keys: [CGEventFlags] = [.maskControl, .maskAlternate, .maskShift, .maskCommand]
        var combinations: [CGEventFlags] = [[]]
        for key in keys {
            let additions = combinations.map { $0.union(key) }
            combinations.append(contentsOf: additions)
        }
        for flags in combinations.dropFirst() {
            let shortcut = ArrowShortcut(stored: Int(flags.rawValue), legacyControl: true)
            XCTAssertEqual(shortcut.flags, flags)
            for input in combinations {
                XCTAssertEqual(shortcut.matches(input), flags == input)
                XCTAssertEqual(shortcut.matches(input.union(.maskAlphaShift)), flags == input)
            }
        }
    }
}
#endif
