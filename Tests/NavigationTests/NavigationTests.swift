import Foundation
import XCTest

@testable import Navigation

private final class Field: TextFieldAccess {
    var text: String
    var range: NSRange
    var active = true
    var writes = [Int]()
    var reads = 0
    var lastReadRange: NSRange?
    var failRead = false
    var failWrite = false
    var afterRead: (() -> Void)?
    init(_ text: String, _ start: Int, _ length: Int = 0) {
        self.text = text
        range = NSRange(location: start, length: length)
    }
    func inspect() -> Selection? { Selection(length: text.utf16.count, range: range) }
    func stillFocused() -> Bool { active }
    func read(_ range: NSRange) -> String? {
        reads += 1
        lastReadRange = range
        defer { afterRead?() }
        if failRead { return nil }
        return (text as NSString).substring(with: range)
    }
    func setAndVerify(position: Int) -> Bool {
        writes.append(position)
        return !failWrite
    }
}

final class NavigationTests: XCTestCase {
    private static let model = Segmenter()!
    private let coordinator = MoveCoordinator(segmenter: NavigationTests.model)

    private func move(
        _ field: Field, _ direction: Direction = .right,
        japaneseOnly: Bool = true
    ) -> MoveResult {
        coordinator.move(in: field, direction: direction, japaneseOnly: japaneseOnly, expired: { false })
    }

    func testFixtures() throws {
        struct Example: Decodable {
            let text: String
            let stops: [Int]
            let checks: [[Int]]
        }
        let file = try XCTUnwrap(
            Bundle.module.url(
                forResource: "navigation", withExtension: "json",
                subdirectory: "Fixtures"))
        let cases = try JSONDecoder().decode([Example].self, from: Data(contentsOf: file))
        for e in cases {
            for c in e.checks {
                for (direction, target) in [(Direction.left, c[2]), (.right, c[3])] {
                    let field = Field(e.text, c[0], c[1])
                    XCTAssertEqual(move(field, direction, japaneseOnly: false), .arrived(target), e.text)
                }
            }
            for (a, b) in zip(e.stops, e.stops.dropFirst()) {
                XCTAssertEqual(move(Field(e.text, a), .right, japaneseOnly: false), .arrived(b), e.text)
                XCTAssertEqual(move(Field(e.text, b), .left, japaneseOnly: false), .arrived(a), e.text)
            }
        }
    }

    func testSegmentationRegression() throws {
        let file = try XCTUnwrap(
            Bundle.module.url(
                forResource: "segmentation", withExtension: "txt",
                subdirectory: "Fixtures"))
        let corpus = try String(contentsOf: file, encoding: .utf8)
        var failures = [String]()
        for row in corpus.split(separator: "\n") {
            let pieces = row.split(separator: "|")
            let text = pieces.joined()
            let predicted = try XCTUnwrap(Self.model.ends(in: text))
            let actual = Boundaries.stops(in: text, predictions: predicted)
            var expected = [0]
            for piece in pieces { expected.append(expected.last! + piece.utf16.count) }
            if actual != expected { failures.append(text) }
        }
        // Document the one known discrepancy without using it to tune the model.
        XCTAssertEqual(failures, ["すもももももももものうち"])
    }

    func testEmptyLinesAndSelection() {
        XCTAssertEqual(move(Field("猫\n\n犬", 2)), .arrived(3))
        XCTAssertEqual(move(Field("猫\n\n犬", 2), .left), .arrived(1))
        XCTAssertEqual(move(Field("猫\r\n犬", 0, 3)), .arrived(3))
        XCTAssertEqual(move(Field("猫\r\n犬", 0, 3), .left), .arrived(0))
        let field = Field("東京", 1)
        XCTAssertEqual(
            coordinator.move(
                in: field, direction: .left, japaneseOnly: true,
                expected: 0, expired: { false }), .cancelled)
        XCTAssertEqual(field.reads, 0)
        XCTAssertTrue(field.writes.isEmpty)
    }

    func testWindowExpansionAndNoTruncation() {
        let field = Field(String(repeating: "猫", count: 600) + "東京", 600)
        XCTAssertNotEqual(move(field), .pass)
        XCTAssertGreaterThan(field.reads, 2)
        XCTAssertEqual(move(Field(String(repeating: "猫", count: 5000), 2500)), .pass)
        XCTAssertEqual(move(Field("Hello", 0)), .pass)
        XCTAssertEqual(move(Field("私🧑‍💻は", 3)), .pass)
        XCTAssertEqual(move(Field("私\r\n猫", 2)), .pass)
        XCTAssertEqual(move(Field("猫", 1)), .arrived(1))
        XCTAssertNil(Selection(length: 2, range: NSRange(location: Int.max, length: 1)))
    }

    func testChangedContext() {
        let field = Field("東京", 0)
        field.afterRead = { [weak field] in field?.text = "大阪" }
        XCTAssertEqual(move(field), .cancelled)
        let unfocused = Field("東京", 0)
        unfocused.afterRead = { [weak unfocused] in unfocused?.active = false }
        XCTAssertEqual(move(unfocused), .cancelled)
        XCTAssertEqual(unfocused.reads, 1)
        XCTAssertTrue(field.writes.isEmpty)
        XCTAssertTrue(unfocused.writes.isEmpty)

        // Changing the adjacent Japanese line after reading an empty line cancels the move.
        let empty = Field("a\n\n猫", 2)
        empty.afterRead = { [weak empty] in empty?.text = "a\n\nb" }
        XCTAssertEqual(move(empty, .right), .cancelled)
        XCTAssertTrue(empty.writes.isEmpty)
    }

    func testNoReplayAfterWriteOrTimeout() {
        let field = Field("東京", 0)
        let late = coordinator.move(
            in: field, direction: .right, japaneseOnly: true,
            expired: { field.reads > 0 })
        XCTAssertEqual(late, .pass)
        XCTAssertTrue(field.writes.isEmpty)
        field.failWrite = true
        XCTAssertEqual(move(field), .uncertain)
        XCTAssertEqual(field.writes, [2])
        XCTAssertTrue(MoveResult.uncertain.consumesKey)
    }

    func testHoldAndRelease() {
        var router = PressRouter()
        XCTAssertFalse(router.press(.left, repeating: false, matches: true) { _ in .pass })
        XCTAssertTrue(router.press(.right, repeating: false, matches: true) { _ in .arrived(1) })
        XCTAssertTrue(
            router.press(.right, repeating: true, matches: true) { expected in
                XCTAssertEqual(expected, 1)
                return .pass
            })
        XCTAssertTrue(
            router.press(.right, repeating: true, matches: true) { _ in
                XCTFail()
                return .pass
            })
        XCTAssertFalse(router.release(.left))
        XCTAssertTrue(router.release(.right))
        XCTAssertFalse(router.hasOwnedKeys)
        XCTAssertFalse(
            router.press(.right, repeating: true, matches: true) { _ in
                XCTFail()
                return .pass
            })

        // Lazy matcher is skipped on repeats while passing or cancelled.
        var matchChecks = 0
        func check(_ value: Bool) -> Bool {
            matchChecks += 1
            return value
        }
        XCTAssertFalse(router.press(.left, repeating: false, matches: check(false)) { _ in .arrived(1) })
        XCTAssertFalse(router.press(.left, repeating: true, matches: check(true)) { _ in .arrived(1) })
        XCTAssertEqual(matchChecks, 1)
        XCTAssertFalse(router.release(.left))
        XCTAssertTrue(router.press(.left, repeating: false, matches: check(true)) { _ in .uncertain })
        XCTAssertTrue(router.press(.left, repeating: true, matches: check(true)) { _ in .arrived(1) })
        XCTAssertEqual(matchChecks, 2)
        XCTAssertTrue(router.release(.left))
    }

    func testStreamingBoundaryEdgeCases() {
        XCTAssertEqual(Boundaries.stops(in: "", predictions: []), [0])
        XCTAssertEqual(Boundaries.stops(in: "猫", predictions: [1]), [0, 1])
        XCTAssertEqual(Boundaries.stops(in: "1.2.3", predictions: [1, 2, 3, 4, 5]), [0, 5])
        XCTAssertEqual(Boundaries.stops(in: "2.", predictions: [1, 2]), [0, 1, 2])
        XCTAssertEqual(Boundaries.stops(in: ".2", predictions: [1, 2]), [0, 1, 2])
        XCTAssertEqual(Boundaries.stops(in: "a.1", predictions: [1, 2, 3]), [0, 1, 2, 3])
        XCTAssertEqual(Boundaries.stops(in: "1..2", predictions: [1, 2, 3, 4]), [0, 1, 2, 3, 4])
    }

    func testJapaneseDetectionAndFastPaths() {
        // Supplementary-plane CJK ideograph (U+2000B) is recognized directly from UTF-16 surrogates.
        XCTAssertEqual(move(Field("𠀋abc", 0)), .arrived(2))
        // Non-Japanese emoji surrogate pair is excluded when japaneseOnly is enabled.
        XCTAssertEqual(move(Field("🐈abc", 0)), .pass)
        // Empty line checks only the adjacent line in the direction of movement.
        XCTAssertEqual(move(Field("a\n\nb", 2), .right), .pass)
        XCTAssertEqual(move(Field("a\n\n猫", 2), .right), .arrived(3))
        XCTAssertEqual(move(Field("a\n\n猫", 2), .left), .pass)

        // Failed AX reads stop immediately instead of retrying larger radii.
        let unreadable = Field("東京", 0)
        unreadable.failRead = true
        XCTAssertEqual(move(unreadable), .pass)
        XCTAssertEqual(unreadable.reads, 1)

        // Already at document boundary skips verification re-read and write.
        let atEnd = Field("猫", 1)
        XCTAssertEqual(move(atEnd, .right), .arrived(1))
        XCTAssertEqual(atEnd.reads, 1)
        XCTAssertTrue(atEnd.writes.isEmpty)

        // Verification re-reads only the active line and surrounding breaks, not the full 512-char window.
        let surrounded = Field(
            String(repeating: "a", count: 400) + "\n私は東京\n" + String(repeating: "b", count: 400),
            401)
        XCTAssertEqual(move(surrounded, .right), .arrived(402))
        XCTAssertEqual(surrounded.reads, 2)
        XCTAssertEqual(surrounded.lastReadRange, NSRange(location: 400, length: 6))
    }
}
