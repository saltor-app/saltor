import AppKit
import ApplicationServices
import InputSource

struct Focus: Equatable {
    static let systemWide = AXUIElementCreateSystemWide()
    private static let focusedAttribute = kAXFocusedUIElementAttribute as CFString

    let element: AXUIElement
    let pid: pid_t

    static func == (lhs: Self, rhs: Self) -> Bool {
        lhs.pid == rhs.pid && CFEqual(lhs.element, rhs.element)
    }

    static func current() -> Self? {
        guard !saltor_secure_input() else { return nil }
        var result: CFTypeRef?
        guard
            AXUIElementCopyAttributeValue(Self.systemWide, Self.focusedAttribute, &result) == .success,
            let value = result, CFGetTypeID(value) == AXUIElementGetTypeID()
        else { return nil }
        let element = value as! AXUIElement
        var pid: pid_t = 0
        guard AXUIElementGetPid(element, &pid) == .success,
            pid == NSWorkspace.shared.frontmostApplication?.processIdentifier
        else { return nil }
        return Self(element: element, pid: pid)
    }

    /// Short-circuits on PID/element mismatch before querying LaunchServices.
    func isStillCurrent() -> Bool {
        guard !saltor_secure_input() else { return false }
        var result: CFTypeRef?
        guard
            AXUIElementCopyAttributeValue(Self.systemWide, Self.focusedAttribute, &result) == .success,
            let value = result, CFGetTypeID(value) == AXUIElementGetTypeID()
        else { return false }
        let currentElement = value as! AXUIElement
        var currentPid: pid_t = 0
        guard AXUIElementGetPid(currentElement, &currentPid) == .success,
            currentPid == pid,
            CFEqual(currentElement, element),
            currentPid == NSWorkspace.shared.frontmostApplication?.processIdentifier
        else { return false }
        return true
    }
}

struct Deadline {
    private let start = DispatchTime.now().uptimeNanoseconds
    private var elapsed: UInt64 { DispatchTime.now().uptimeNanoseconds - start }
    var expired: Bool { elapsed >= 8_000_000 }
    var verifyExpired: Bool { elapsed >= 12_000_000 }
}
