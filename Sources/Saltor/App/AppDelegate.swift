import AppKit
import ApplicationServices
import InputSource
import Navigation
import ServiceManagement
import SwiftUI

@MainActor
final class AppDelegate: NSObject, NSApplicationDelegate, NSMenuDelegate {
    private static let accessibilitySettingsURL = URL(
        string: "x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility")

    private let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
    private let state = TapState()
    private let defaults = UserDefaults.standard
    private var tap: EventTap?
    private var permissionTimer: Timer?
    private var help: NSWindow?

    func applicationDidFinishLaunching(_ notification: Notification) {
        let initial = ArrowShortcut(stored: 0, legacyControl: defaults.bool(forKey: "control"))
        defaults.register(defaults: [
            "enabled": true, "japaneseOnly": true, "shortcutModifiers": Int(initial.flags.rawValue),
        ])
        let menu = NSMenu()
        menu.delegate = self
        menu.autoenablesItems = false
        item.menu = menu
        item.button?.toolTip = "Saltor — 日本語の単語移動"
        NotificationCenter.default.addObserver(
            self, selector: #selector(inputChanged),
            name: NSTextInputContext.keyboardSelectionDidChangeNotification, object: nil)
        DistributedNotificationCenter.default().addObserver(
            self, selector: #selector(inputChanged),
            name: Notification.Name("com.apple.Carbon.TISNotifySelectedKeyboardInputSourceChanged"),
            object: nil)
        DistributedNotificationCenter.default().addObserver(
            self, selector: #selector(accessibilityChanged),
            name: Notification.Name("com.apple.accessibility.api"),
            object: nil)
        update()
        if !AXIsProcessTrusted() { showHelp() }
    }

    func applicationWillTerminate(_ notification: Notification) {
        permissionTimer?.invalidate()
        permissionTimer = nil
        NotificationCenter.default.removeObserver(self)
        DistributedNotificationCenter.default().removeObserver(self)
        tap?.stop()
        tap = nil
    }

    @objc private func inputChanged(_ notification: Notification) { update() }

    @objc private func accessibilityChanged(_ notification: Notification) {
        checkPermission()
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.25) { [weak self] in
            MainActor.assumeIsolated { self?.checkPermission() }
        }
    }

    private func checkPermission() {
        if AXIsProcessTrusted() != (tap != nil) { update() }
    }

    private var shortcut: ArrowShortcut {
        ArrowShortcut(stored: defaults.integer(forKey: "shortcutModifiers"))
    }

    private func update() {
        let trusted = AXIsProcessTrusted()
        let enabled = defaults.bool(forKey: "enabled")
        state.update(
            KeySettings(
                enabled: enabled && trusted, shortcut: shortcut,
                japaneseOnly: defaults.bool(forKey: "japaneseOnly"),
                directLayout: saltor_direct_layout()))
        if trusted && tap == nil {
            let service = EventTap(state: state)
            tap = service
            service.start()
        } else if !trusted, let existing = tap {
            existing.stop()
            tap = nil
        }
        if trusted {
            permissionTimer?.invalidate()
            permissionTimer = nil
        } else if permissionTimer == nil {
            let timer = Timer.scheduledTimer(withTimeInterval: 2, repeats: true) { [weak self] _ in
                MainActor.assumeIsolated { self?.checkPermission() }
            }
            timer.tolerance = 0.5
            permissionTimer = timer
        }
        let title = !trusted ? "語!" : (enabled ? "語" : "語Ⅱ")
        if item.button?.title != title {
            item.button?.title = title
        }
    }

    func menuNeedsUpdate(_ menu: NSMenu) {
        checkPermission()
        menu.removeAllItems()
        func add(_ label: String, _ selector: Selector? = nil, checked: Bool = false) {
            let entry = NSMenuItem(title: label, action: selector, keyEquivalent: "")
            entry.target = self
            entry.isEnabled = selector != nil
            entry.state = checked ? .on : .off
            menu.addItem(entry)
        }
        let active = defaults.bool(forKey: "enabled")
        add("Saltor    " + shortcut.symbols + " ← / →")
        add(tap == nil ? "アクセシビリティの許可が必要です" : (active ? state.status : "一時停止中"))
        menu.addItem(.separator())
        add(active ? "一時停止" : "再開", #selector(toggleEnabled))
        add("日本語を含む行のみ", #selector(toggleJapanese), checked: defaults.bool(forKey: "japaneseOnly"))
        add("ショートカットを変更…", #selector(editShortcut))
        menu.addItem(.separator())
        add("動作確認と使い方…", #selector(showHelp))
        add("アクセシビリティ設定を開く…", #selector(authorize))
        add("ログイン時に起動", #selector(toggleLogin), checked: SMAppService.mainApp.status == .enabled)
        menu.addItem(.separator())
        add("Saltorを終了", #selector(quit))
    }

    private func toggle(_ name: String) {
        defaults.set(!defaults.bool(forKey: name), forKey: name)
        update()
    }

    @objc private func toggleEnabled() { toggle("enabled") }
    @objc private func toggleJapanese() { toggle("japaneseOnly") }
    @objc private func editShortcut() {
        NSApp.activate(ignoringOtherApps: true)
        guard let selection = ShortcutEditor().run(current: shortcut) else { return }
        defaults.set(Int(selection.flags.rawValue), forKey: "shortcutModifiers")
        update()
    }

    @objc private func authorize() {
        let key = kAXTrustedCheckOptionPrompt.takeUnretainedValue() as String
        _ = AXIsProcessTrustedWithOptions([key: true] as CFDictionary)
        if let url = Self.accessibilitySettingsURL {
            NSWorkspace.shared.open(url)
        }
    }

    @objc private func toggleLogin() {
        do {
            let service = SMAppService.mainApp
            if service.status == .enabled {
                try service.unregister()
            } else {
                try service.register()
                if service.status == .requiresApproval { SMAppService.openSystemSettingsLoginItems() }
            }
        } catch { NSAlert(error: error).runModal() }
    }

    @objc private func showHelp() {
        if help == nil {
            let view = HelpView(authorize: { [weak self] in self?.authorize() })
            let window = NSWindow(contentViewController: NSHostingController(rootView: view))
            window.title = "Saltor"
            window.styleMask = [.titled, .closable, .miniaturizable]
            window.isReleasedWhenClosed = false
            window.center()
            help = window
        }
        NSApp.activate(ignoringOtherApps: true)
        help?.makeKeyAndOrderFront(nil)
    }

    @objc private func quit() { NSApp.terminate(nil) }
}
