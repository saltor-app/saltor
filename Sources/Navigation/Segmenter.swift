import CSegmenter

public final class Segmenter {
    private static let maxUTF16Length = 65536
    private let handle: OpaquePointer

    public init?() {
        guard let predictor = saltor_create() else { return nil }
        handle = predictor
    }

    deinit { saltor_destroy(handle) }

    func withEnds<R>(
        in line: String,
        utf16Count: Int? = nil,
        _ body: (UnsafeBufferPointer<UInt32>) -> R
    ) -> R? {
        if line.isEmpty {
            return body(UnsafeBufferPointer(start: nil, count: 0))
        }
        let expectedUTF16 = utf16Count ?? line.utf16.count
        guard expectedUTF16 > 0, expectedUTF16 <= Self.maxUTF16Length else { return nil }
        return withUnsafeTemporaryAllocation(of: UInt32.self, capacity: expectedUTF16) { buf -> R? in
            var copy = line
            let count = copy.withUTF8 { input in
                saltor_ends(
                    handle, input.baseAddress,
                    input.count, buf.baseAddress, buf.count)
            }
            guard count > 0, count <= expectedUTF16, buf[count - 1] == UInt32(expectedUTF16) else {
                return nil
            }
            var previous: UInt32 = 0
            for i in 0..<count {
                let current = buf[i]
                guard current > previous else { return nil }
                previous = current
            }
            return body(UnsafeBufferPointer(start: buf.baseAddress, count: count))
        }
    }

    func ends(in line: String) -> [Int]? {
        withEnds(in: line) { ends in
            Array(unsafeUninitializedCapacity: ends.count) { out, initializedCount in
                for i in 0..<ends.count {
                    out.initializeElement(at: i, to: Int(ends[i]))
                }
                initializedCount = ends.count
            }
        }
    }
}
