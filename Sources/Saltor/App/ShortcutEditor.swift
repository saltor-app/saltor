import AppKit
import Navigation

@MainActor
final class ShortcutEditor: NSObject {
    private let alert = NSAlert()
    private let preview = NSTextField(labelWithString: "")
    private let note = NSTextField(wrappingLabelWithString: "")
    private var choices: [(button: NSButton, flag: CGEventFlags)] = []

    func run(current: ArrowShortcut) -> ArrowShortcut? {
        alert.messageText = "ショートカットを変更"
        alert.informativeText = "使いたいキーを押しながら ← または → を押すか、下のキーを選んでください。左右の移動に同じ設定を使います。"
        alert.addButton(withTitle: "保存")
        alert.addButton(withTitle: "キャンセル").keyEquivalent = "\u{1b}"
        let view = NSView(frame: NSRect(x: 0, y: 0, width: 320, height: 172))
        let keys: [(String, CGEventFlags)] = [
            ("⌃ Control", .maskControl), ("⌥ Option", .maskAlternate),
            ("⇧ Shift", .maskShift), ("⌘ Command", .maskCommand),
        ]
        for (index, key) in keys.enumerated() {
            let button = NSButton(checkboxWithTitle: key.0, target: self, action: #selector(refresh))
            button.frame = NSRect(
                x: CGFloat(index % 2) * 160, y: 148 - CGFloat(index / 2) * 26,
                width: 150, height: 22)
            view.addSubview(button)
            choices.append((button, key.1))
        }
        preview.frame = NSRect(x: 0, y: 87, width: 320, height: 26)
        preview.font = .systemFont(ofSize: 17, weight: .medium)
        preview.alignment = .center
        view.addSubview(preview)
        note.frame = NSRect(x: 0, y: 33, width: 320, height: 48)
        note.font = .systemFont(ofSize: 12)
        note.textColor = .secondaryLabelColor
        view.addSubview(note)
        let reset = NSButton(title: "既定に戻す", target: self, action: #selector(restoreDefault))
        reset.sizeToFit()
        view.addSubview(reset)
        alert.accessoryView = view
        select(current.flags)

        // Only handle arrows sent to this dialog. System-reserved chords can use the checkboxes.
        let monitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] event in
            guard let self, event.window === self.alert.window,
                event.keyCode == 123 || event.keyCode == 124
            else { return event }
            let flags = CGEventFlags(rawValue: UInt64(event.modifierFlags.rawValue))
                .intersection(ArrowShortcut.allowed)
            guard !flags.isEmpty else { return event }
            if !event.isARepeat { self.select(flags) }
            return nil
        }
        defer { if let monitor { NSEvent.removeMonitor(monitor) } }
        guard alert.runModal() == .alertFirstButtonReturn, !selected.isEmpty else { return nil }
        return ArrowShortcut(stored: Int(selected.rawValue))
    }

    private var selected: CGEventFlags {
        var result: CGEventFlags = []
        for choice in choices where choice.button.state == .on { result.insert(choice.flag) }
        return result
    }

    @objc private func restoreDefault() { select(.maskAlternate) }

    private func select(_ flags: CGEventFlags) {
        for choice in choices {
            choice.button.state = flags.contains(choice.flag) ? .on : .off
        }
        refresh()
    }

    @objc private func refresh() {
        let flags = selected
        alert.buttons[0].isEnabled = !flags.isEmpty
        preview.stringValue = flags.isEmpty
            ? "キーを1つ以上選んでください"
            : ArrowShortcut(stored: Int(flags.rawValue)).symbols + " ← / →"
        var messages: [String] = []
        if flags.contains([.maskControl, .maskAlternate]) {
            messages.append("VoiceOverの操作と競合する場合があります。")
        }
        if flags.contains(.maskShift) {
            messages.append("この組み合わせでは範囲選択の代わりに単語移動します。")
        }
        if messages.isEmpty {
            messages.append(flags == .maskAlternate
                ? "既定のショートカットは ⌥ ← / → です。"
                : "macOSやアプリの操作と競合する場合があります。")
        }
        note.stringValue = messages.joined(separator: "\n")
    }
}
