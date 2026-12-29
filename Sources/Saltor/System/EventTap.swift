import ApplicationServices
import Foundation
import Navigation
import os

struct KeySettings: Equatable {
    var enabled = true
    var modifiers: CGEventFlags = .maskAlternate
    var japaneseOnly = true
    var directLayout = false
}

/// Only settings and a fixed status message cross threads. No input text is stored.
final class TapState {
    private struct Storage {
        var settings = KeySettings()
        var message = "準備中"
    }

    private let storage = OSAllocatedUnfairLock(initialState: Storage())

    var current: KeySettings { storage.withLockUnchecked { $0.settings } }
    var status: String { storage.withLockUnchecked { $0.message } }
    func update(_ value: KeySettings) {
        storage.withLockUnchecked { state in
            if state.settings != value { state.settings = value }
        }
    }
    func report(_ value: String) {
        storage.withLockUnchecked { state in
            if state.message != value { state.message = value }
        }
    }
}

private let callback: CGEventTapCallBack = { _, type, event, context in
    if let context {
        let tap = Unmanaged<EventTap>.fromOpaque(context).takeUnretainedValue()
        if tap.consume(type, event) { return nil }
    }
    return Unmanaged.passUnretained(event)
}

/// A worker owns its port and router. It never waits for the app's main thread.
final class EventTap {
    private struct Lifecycle {
        var stopped = false
        var runLoop: CFRunLoop?
    }

    private static let relevantModifiers: CGEventFlags = [
        .maskCommand, .maskControl, .maskShift, .maskAlternate,
    ]

    let state: TapState
    private let lifecycle = OSAllocatedUnfairLock(initialState: Lifecycle())
    private var port: CFMachPort?
    private var coordinator: MoveCoordinator?
    private var router = PressRouter()
    private var leftOrigin: Focus?
    private var rightOrigin: Focus?
    private var blocked: Focus?
    private var timeouts = [TimeInterval]()
    private var thread: Thread?

    init(state: TapState) { self.state = state }

    func start() {
        let thread = Thread { [self] in run() }
        thread.name = "Saltor.EventTap"
        thread.qualityOfService = .userInteractive
        self.thread = thread
        thread.start()
    }

    func stop() {
        let runLoop = lifecycle.withLockUnchecked { state -> CFRunLoop? in
            state.stopped = true
            return state.runLoop
        }
        thread?.cancel()
        if let runLoop { CFRunLoopStop(runLoop) }
    }

    private func origin(for direction: Direction) -> Focus? {
        direction == .left ? leftOrigin : rightOrigin
    }

    private func setOrigin(_ focus: Focus?, for direction: Direction) {
        if direction == .left {
            leftOrigin = focus
        } else {
            rightOrigin = focus
        }
    }

    private func run() {
        guard let segmenter = Segmenter() else {
            state.report("モデルを読み込めません")
            return
        }
        if lifecycle.withLockUnchecked({ $0.stopped }) { return }
        coordinator = MoveCoordinator(segmenter: segmenter)
        AXUIElementSetMessagingTimeout(Focus.systemWide, 0.004)
        let mask =
            (CGEventMask(1) << CGEventType.keyDown.rawValue)
            | (CGEventMask(1) << CGEventType.keyUp.rawValue)
        guard
            let tap = CGEvent.tapCreate(
                tap: .cgSessionEventTap, place: .headInsertEventTap,
                options: .defaultTap, eventsOfInterest: mask, callback: callback,
                userInfo: Unmanaged.passUnretained(self).toOpaque()),
            let source = CFMachPortCreateRunLoopSource(nil, tap, 0)
        else {
            state.report("キーの受付に失敗。権限確認後に再起動してください")
            return
        }
        let currentRunLoop: CFRunLoop = CFRunLoopGetCurrent()
        let shouldRun = lifecycle.withLockUnchecked { state -> Bool in
            guard !state.stopped else { return false }
            state.runLoop = currentRunLoop
            return true
        }
        guard shouldRun else {
            CFMachPortInvalidate(tap)
            return
        }
        port = tap
        CFRunLoopAddSource(currentRunLoop, source, .commonModes)
        CGEvent.tapEnable(tap: tap, enable: true)
        state.report("受付中")
        while !lifecycle.withLockUnchecked({ $0.stopped }) {
            CFRunLoopRun()
        }
        lifecycle.withLockUnchecked { $0.runLoop = nil }
        CGEvent.tapEnable(tap: tap, enable: false)
        CFRunLoopRemoveSource(currentRunLoop, source, .commonModes)
        CFMachPortInvalidate(tap)
        port = nil
    }

    private func matchingConfig(for event: CGEvent) -> KeySettings? {
        let flags = event.flags.intersection(Self.relevantModifiers)
        guard flags.contains(.maskAlternate),
            flags.isDisjoint(with: [.maskCommand, .maskShift])
        else { return nil }
        let config = state.current
        return config.enabled && flags == config.modifiers ? config : nil
    }

    fileprivate func consume(_ type: CGEventType, _ event: CGEvent) -> Bool {
        if type == .keyDown || type == .keyUp {
            let direction: Direction
            switch event.getIntegerValueField(.keyboardEventKeycode) {
            case 123: direction = .left
            case 124: direction = .right
            default: return false
            }
            if type == .keyUp {
                setOrigin(nil, for: direction)
                return router.release(direction)
            }
            let repeating = event.getIntegerValueField(.keyboardEventAutorepeat) != 0
            var matched: KeySettings?
            func checkMatch() -> Bool {
                matched = matchingConfig(for: event)
                return matched != nil
            }
            return router.press(direction, repeating: repeating, matches: checkMatch()) { expected in
                guard let config = matched else { return .pass }
                return autoreleasepool {
                    self.move(direction, config: config, expected: expected)
                }
            }
        }
        if type == .tapDisabledByTimeout || type == .tapDisabledByUserInput {
            router = PressRouter()
            leftOrigin = nil
            rightOrigin = nil
            let now = ProcessInfo.processInfo.systemUptime
            timeouts.removeAll { now - $0 >= 60 }
            timeouts.append(now)
            if type == .tapDisabledByTimeout, timeouts.count < 3, let port, AXIsProcessTrusted() {
                CGEvent.tapEnable(tap: port, enable: true)
            } else {
                state.report("キー受付を停止しました。再起動してください")
            }
        }
        return false
    }

    private func move(_ direction: Direction, config: KeySettings, expected: Int?) -> MoveResult {
        let deadline = Deadline()
        guard let coordinator, let focus = Focus.current() else {
            blocked = nil
            state.report("入力欄を確認できません")
            return .pass
        }
        guard focus != blocked else { return .pass }
        blocked = nil
        if expected != nil {
            guard origin(for: direction) == focus else { return .cancelled }
        } else {
            setOrigin(focus, for: direction)
        }
        let field = AXField(focus, directLayout: config.directLayout, deadline: deadline)
        let result = coordinator.move(
            in: field, direction: direction, japaneseOnly: config.japaneseOnly,
            expected: expected, expired: { deadline.expired })
        switch result {
        case .arrived: state.report("移動を確認しました")
        case .pass: state.report(deadline.expired ? "時間超過のため標準操作を優先" : field.reason)
        case .uncertain:
            blocked = focus
            state.report("移動を確認できず、この入力欄で停止中")
        case .cancelled: state.report("入力状態の変化により中止")
        }
        return result
    }
}
