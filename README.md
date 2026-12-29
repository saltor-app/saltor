<p align="center">
  <img src="Resources/AppIcon.png" alt="" width="96" height="96">
</p>
<h1 align="center">Saltor</h1>
<p align="center">
  <strong>直したい言葉へ、すぐに。</strong><br>
  Macで日本語を確定したあと、<kbd>⌥ Option</kbd> + <kbd>←</kbd> で単語ごとに戻れます。
</p>
<p align="center">
  <a href="https://saltor-app.github.io/saltor/"><strong>デモサイトを開く</strong></a>
  &nbsp; · &nbsp;
  <a href="https://saltor-app.github.io/saltor/#demo">ブラウザで試す</a>
  &nbsp; · &nbsp;
  <a href="#macの初期設定">Macの初期設定</a>
</p>

「明日は講演でピクニックです。」と一括変換してしまったら、Optionを押しながら **← を4回** 押してください。文末から9文字分戻って「講演」を「公園」に打ち直せます。

https://github.com/user-attachments/assets/fc1b560a-bd22-4bac-be9f-ca4c257f321b

[効果音付きの動画を開く（MP4・13秒）](https://saltor-app.github.io/saltor/saltor-demo.mp4) · [スマートフォン向けの縦動画](https://saltor-app.github.io/saltor/saltor-demo-mobile.mp4)

## ブラウザで試す

1. [入力デモ](https://saltor-app.github.io/saltor/#demo)を開き、「動画の例文」を選びます。
2. 「← 前の単語」を4回押すと、「。」「です」「ピクニック」「で」の順に戻ります。
3. 「講演」の2文字を削除し、「公園」と入力します。

```text
変換後     明日は講演でピクニックです。│
⌥ ← × 4    明日は講演│でピクニックです。
修正後     明日は公園│でピクニックです。
```

`│` はカーソルの位置です。Saltorが動かすのはカーソルだけで、言葉の修正は自分で行います。ブラウザ版はインストール不要で、デモサイトの入力欄だけで動きます。ブラウザとMac版では単語の区切りが異なる場合があります。

## Macの初期設定

SaltorはmacOS 14（Sonoma）以降のメニューバーアプリです。現在は開発中で、[配布版](https://github.com/saltor-app/saltor/releases)とHomebrewでのインストールは準備中です。以下は `Saltor.app` をビルドできた場合の手順です。

1. **起動する**　`Saltor.app` を「アプリケーション」フォルダに移して開きます。
2. **権限を許可する**　メニューバーの「語!」から「アクセシビリティ設定を開く…」を選びます。「システム設定」→「プライバシーとセキュリティ」→「アクセシビリティ」で **Saltor** をオンにします。表示が変わらなければアプリを再起動します。
3. **移動を試す**　「語」→「動作確認と使い方…」を開き、英数入力に切り替えます。例文の「東京」の直後にカーソルを置き、<kbd>⌥</kbd> + <kbd>←</kbd> で「東京」の直前まで戻れるか確認します。
4. **必要に応じて自動起動する**　「語」→「ログイン時に起動」をオンにします。

| やりたいこと | 操作 |
| --- | --- |
| 前の単語に戻る | <kbd>⌥</kbd> + <kbd>←</kbd> |
| 次の単語に進む | <kbd>⌥</kbd> + <kbd>→</kbd> |
| macOS標準のOption操作を残す | 「語」→「⌃⌥ ← →」に変更。VoiceOver利用時は標準設定のままにします |
| 一時停止・再開 | 「語」→「一時停止」または「語Ⅱ」→「再開」 |

### うまく戻れないとき

- まず変換を確定します。日本語入力中に変換状態を判定できない場合は、英数入力に切り替えて試してください。「語」メニューに直近の処理結果が表示されます。
- 初期設定では日本語を含む行だけが対象です。漢字だけの行も含みます。「日本語を含む行のみ」をオフにすると他の行でも有効になります。
- パスワード欄、複数選択、長すぎる行、カーソル位置の読み書きに対応しない入力欄などでは、Saltorの移動は働きません。アプリ側のショートカットが動くことがあります。
- 単一の選択範囲があるときは移動方向の端にカーソルを置きます。Shiftを使う範囲選択や削除操作は変更しません。
- 再ビルドで署名が変わった場合は、アクセシビリティの許可を設定し直してください。

### プライバシーと削除

Mac版はカーソル移動に必要なテキストをMac内で処理します。入力文を保存・送信せず、クリップボードや疑似キー送信も使いません。

削除するときは「ログイン時に起動」をオフにし、「Saltorを終了」を選びます。アクセシビリティの許可を取り消し、アプリを削除してください。

## 開発

### ソースからビルド

> macOSでのビルドと実際の入力欄での動作は検証中です。[macOSビルドの実行結果](https://github.com/saltor-app/saltor/actions/workflows/mac.yml)もご確認ください。

macOS 14以降、Xcode 15相当のSwift 5.9以降、[Rust](https://www.rust-lang.org/tools/install) 1.88以降（Cargoを含む）、makeが必要です。XcodeまたはCommand Line Tools（`xcode-select --install`）を用意してください。初回の依存関係の取得にはネットワークを使います。日本語の分割モデルは同梱しています。

```sh
git clone https://github.com/saltor-app/saltor.git
cd saltor
make test
make app
open dist
```

`dist/Saltor.app` はビルドしたMacのCPU向けです。既定ではローカル開発用のアドホック署名を使い、公証は行いません。署名IDは `make app SIGN_IDENTITY="署名ID"` で指定できます。

SwiftPM単体でのテストは先に `make library` でRustの静的ライブラリを作ります。Linuxでは `make test` で共通部分を検証できます。アクセシビリティと日本語入力の確認にはMacが必要です。

### デモサイトの更新

[Demo/index.html](Demo/index.html) をブラウザで開くとローカルで確認できます。横長・縦長のMP4と、それぞれのWebPポスターは同じフォルダに置きます。

`main` にある `Demo/` または [Pagesワークフロー](.github/workflows/pages.yml) を更新すると、GitHub Actionsが `Demo/` の中身だけを[デモサイト](https://saltor-app.github.io/saltor/)に公開します。動画を差し替えたら、README上部のGitHub添付動画も更新してください。

<details>
<summary>配布を準備する方へ</summary>

[リリース用ワークフロー](.github/workflows/release.yml)は `v0.1.0` などのタグをプッシュすると実行され、ビルドに成功すると `Saltor.app.zip` と `SHA256SUMS.txt` をGitHub Releasesに公開します。

Homebrew用の [Cask](Casks/saltor.rb) はApple Silicon向けです。リリース後に `bash Scripts/update-cask.sh <version> <sha256>` でバージョンとSHA-256を固定し、配布用の `saltor-app/homebrew-tap` に配置する想定です。

</details>

- [実装の構成と判断](Docs/Architecture.md)
- [Macでの受入試験](Docs/Mac-checklist.md)
- [サードパーティのライセンス](Resources/ThirdPartyNotices.txt)
