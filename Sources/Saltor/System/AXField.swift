import ApplicationServices
import Foundation
import InputSource
import Navigation

/// Short lived: bound to one key event and one editable AX object.
final class AXField: TextFieldAccess {
    private enum Attribute: Int, CaseIterable {
        case role = 0
        case subrole
        case enabled
        case protected
        case editable
        case marked
        case selection
        case selections
        case length

        var name: String {
            switch self {
            case .role: return "AXRole"
            case .subrole: return "AXSubrole"
            case .enabled: return "AXEnabled"
            case .protected: return "AXProtectedContent"
            case .editable: return "AXEditable"
            case .marked: return "AXTextInputMarkedRange"
            case .selection: return "AXSelectedTextRange"
            case .selections: return "AXSelectedTextRanges"
            case .length: return "AXNumberOfCharacters"
            }
        }
    }

    private static let attributeNames: CFArray = Attribute.allCases.map(\.name) as CFArray
    private static let attributeCount = Attribute.allCases.count
    private static let selectedTextRangeAttr = kAXSelectedTextRangeAttribute as CFString
    private static let stringForRangeAttr = kAXStringForRangeParameterizedAttribute as CFString
    private static let valueAttr = kAXValueAttribute as CFString

    private let focus: Focus
    private var element: AXUIElement { focus.element }
    private let deadline: Deadline
    private let directLayout: Bool
    private var length = 0
    private var verifiedSettable = false
    private var supportsRangeRead = true
    private(set) var reason = "入力欄が未対応です"

    init(_ focus: Focus, directLayout: Bool, deadline: Deadline) {
        self.focus = focus
        self.directLayout = directLayout
        self.deadline = deadline
    }

    func stillFocused() -> Bool {
        !deadline.expired && focus.isStillCurrent()
    }

    private static func range(_ object: AnyObject) -> NSRange? {
        guard CFGetTypeID(object) == AXValueGetTypeID() else { return nil }
        var raw = CFRange()
        guard AXValueGetValue(object as! AXValue, .cfRange, &raw) else { return nil }
        return NSRange(location: raw.location, length: raw.length)
    }

    private static func missing(_ object: AnyObject) -> Bool {
        if object is NSNull { return true }
        guard CFGetTypeID(object) == AXValueGetTypeID() else { return false }
        var error = AXError.success
        return AXValueGetValue(object as! AXValue, .axError, &error)
            && (error == .attributeUnsupported || error == .noValue)
    }

    @inline(__always)
    private static func isSupportedRole(_ role: String) -> Bool {
        role == "AXTextField" || role == "AXTextArea" || role == "AXComboBox"
    }

    func inspect() -> Selection? {
        guard !deadline.expired, !saltor_secure_input() else { return nil }
        var array: CFArray?
        guard
            AXUIElementCopyMultipleAttributeValues(
                element, Self.attributeNames,
                AXCopyMultipleAttributeOptions(), &array) == .success,
            let values = array as? [AnyObject], values.count == Self.attributeCount
        else { return nil }

        func get(_ key: Attribute) -> AnyObject { values[key.rawValue] }
        func allows(_ key: Attribute, _ expected: Bool) -> Bool {
            let value = get(key)
            return Self.missing(value) || (value as? Bool) == expected
        }

        let subrole = get(.subrole)
        let subroleAllowed =
            Self.missing(subrole)
            || (subrole as? String).map({
                $0.range(of: "secure", options: .caseInsensitive) == nil
                    && $0.range(of: "password", options: .caseInsensitive) == nil
            }) == true

        guard let role = get(.role) as? String,
            Self.isSupportedRole(role),
            subroleAllowed,
            allows(.enabled, true), allows(.protected, false), allows(.editable, true)
        else { return nil }

        let markedValue = get(.marked)
        if let marked = Self.range(markedValue) {
            guard marked.length == 0 else {
                reason = "変換中のため標準操作を優先"
                return nil
            }
        } else if !directLayout || !Self.missing(markedValue) {
            reason = "変換状態が不明です。英数入力でお試しください"
            return nil
        }

        let selectionsValue = get(.selections)
        if !Self.missing(selectionsValue) {
            guard let ranges = selectionsValue as? [AnyObject], ranges.count <= 1 else { return nil }
        }

        if !verifiedSettable {
            var writable = DarwinBoolean(false)
            guard !deadline.expired,
                AXUIElementIsAttributeSettable(element, Self.selectedTextRangeAttr, &writable)
                    == .success,
                writable.boolValue
            else { return nil }
            verifiedSettable = true
        }

        guard let n = get(.length) as? Int, let range = Self.range(get(.selection)),
            let selection = Selection(length: n, range: range)
        else { return nil }
        length = n
        reason = "標準操作を優先しました"
        return selection
    }

    func read(_ range: NSRange) -> String? {
        guard !deadline.expired, !saltor_secure_input(), NSMaxRange(range) <= length else { return nil }
        var result: CFTypeRef?
        if supportsRangeRead {
            var raw = CFRange(location: range.location, length: range.length)
            guard let parameter = AXValueCreate(.cfRange, &raw) else { return nil }
            let status = AXUIElementCopyParameterizedAttributeValue(
                element, Self.stringForRangeAttr, parameter, &result)
            if status == .success { return result as? String }
            guard status == .parameterizedAttributeUnsupported else { return nil }
            supportsRangeRead = false
        }
        guard length <= 4096, !deadline.expired, !saltor_secure_input(),
            AXUIElementCopyAttributeValue(element, Self.valueAttr, &result) == .success,
            let text = result as? NSString, text.length == length
        else { return nil }
        if range.location == 0 && range.length == length { return text as String }
        return text.substring(with: range)
    }

    func setAndVerify(position: Int) -> Bool {
        guard !deadline.expired, !saltor_secure_input() else { return false }
        var raw = CFRange(location: position, length: 0)
        guard let value = AXValueCreate(.cfRange, &raw),
            AXUIElementSetAttributeValue(element, Self.selectedTextRangeAttr, value) == .success,
            !deadline.verifyExpired
        else { return false }
        var result: CFTypeRef?
        guard AXUIElementCopyAttributeValue(element, Self.selectedTextRangeAttr, &result) == .success,
            let current = result
        else { return false }
        return Self.range(current) == NSRange(location: position, length: 0)
    }
}
