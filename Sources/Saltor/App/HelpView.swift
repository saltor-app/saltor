import Navigation
import SwiftUI

struct HelpView: View {
    let authorize: () -> Void
    @State private var sample = "私は東京都に住んでいます。"
    @AppStorage("shortcutModifiers") private var modifiers = 0
    private var shortcut: String { ArrowShortcut(stored: modifiers).symbols }

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Label("日本語を単語ごとに移動", systemImage: "text.cursor")
                .font(.title2.bold())
            Text("システム設定でSaltorにアクセシビリティを許可してください。キー操作時に必要なテキストをMac内で処理します。")
            Button("アクセシビリティ設定を開く…", action: authorize)
            Divider()
            Text("下の文にカーソルを置き、\(shortcut) と ← または → を押してください。")
            TextField("動作確認用の文章", text: $sample)
                .textFieldStyle(.roundedBorder)
                .font(.title3)
            Text("私｜は｜東京｜都｜に｜住ん｜で｜い｜ます｜。")
                .foregroundStyle(.secondary)
            Text("標準の単語移動に戻すときは、メニューバーの「語」で一時停止します。変換中や未対応の入力欄では標準操作を優先します。動かない場合は英数入力でもお試しください。")
                .font(.callout)
        }
        .padding(24)
        .frame(width: 480)
        .fixedSize(horizontal: false, vertical: true)
    }
}
