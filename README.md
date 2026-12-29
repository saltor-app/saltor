# Saltor

macOSのメニューバーに常駐し、確定済みの日本語を **Option＋← / →** で前後の短単位まで移動するユーティリティです。アプリ名による切り替えはありません。

```text
開始       私は│東京都に住んでいます。
⌥ →       私は東京│都に住んでいます。
⌥ →       私は東京都│に住んでいます。
⌥ ←       私は東京│都に住んでいます。
```

初版のソースです。Linuxで分割・移動計算と疑似入力欄の試験を実施しました。macOSのビルド、署名、実際の入力欄での動作は未確認です。

## インストール（Homebrew）

macOS 14（Sonoma）以降の Apple Silicon Mac では Homebrew Cask から導入できます。リリース版はアドホック署名（公証なし）のため、`--no-quarantine` を付けてインストールしてください。

```sh
brew install --cask --no-quarantine saltor-app/tap/saltor
```

更新・アンインストール:

```sh
brew upgrade --cask saltor-app/tap/saltor
brew uninstall --cask saltor
```

> `saltor-app/homebrew-tap` リポジトリに `Casks/saltor.rb` を配置して配布する構成です（単体リポジトリから直接試す場合は `brew tap saltor-app/saltor https://github.com/saltor-app/saltor.git` でも導入できます）。リリース作成時は `v0.1.0` などのタグを push すると GitHub Actions（`.github/workflows/release.yml`）が自動で `Saltor.app.zip` と `SHA256SUMS.txt` を GitHub Releases へ公開します。SHA-256 を `Casks/saltor.rb` に固定する場合は `bash Scripts/update-cask.sh <version> <sha256>` を実行してください。

## ソースからビルド

macOS 14以降、Xcode 15以降相当のSwift 5.9以上、Rust 1.88以降（Cargoを含む）、makeが必要です。初回の依存取得にはネットワークを使います。モデルは同梱しています。

1. XcodeかCommand Line Toolsを用意します。未導入の場合は `xcode-select --install` でインストールできます。
2. `cargo --version` が使えない場合は [Rust公式の手順](https://www.rust-lang.org/tools/install) で導入します。Homebrew利用者は `brew install rust` も使えます。
3. ZIPを展開し、ターミナルでMakefileのあるSaltorフォルダに移動します。

```sh
make test
make app
open dist
```

distの **Saltor.app** をアプリケーションフォルダに移してから開きます。ローカル開発用のアドホック署名です。配布用の公証はしていません。署名IDを指定するときは `make app SIGN_IDENTITY="署名ID"` を使います。ビルドは実行したMacのCPU向けです。

## 最初の確認

1. システム設定の「プライバシーとセキュリティ」→「アクセシビリティ」でSaltorを許可します。表示が変わらなければ再起動します。
2. メニューバーの「語」→「動作確認と使い方…」を開き、例文の「東」の直前をクリックします。最初は英数の直接入力に切り替えてください。
3. ⌥ → で「東京」の直後、⌥ ← で「東京」の直前に戻るか確認します。「語」を開くと直近の処理結果が表示されます。
4. 標準のOption移動を残したい場合は「⌃⌥ ← →」に変更できます。VoiceOverとは競合します。Shift付きの操作と削除は変更しません。

## 動作範囲

- 日本語を含む論理行だけが既定の対象です。漢字だけの行も対象になります。「日本語を含む行のみ」を外すと他の行にも同じ処理を適用します。単一選択は指定方向の端まで畳みます。
- 未確定の文字がある場合や、日本語IMEで変換状態を取得できない場合は標準のキー操作に委ねます。英数の直接入力に切り替えると確定済みの日本語で利用できる場合があります。
- 入力欄でAXの範囲取得や直接設定ができない場合、保護入力、複数選択、長すぎる行、時間超過などでは独自移動を見送ります。アプリ本来のショートカットが動くことがあります。操作途中にフォーカスが変わった場合や、書き込み後の結果が不明な場合はキーを再送しません。疑似キー送信は行いません。
- 入力文を保存・送信しません。クリップボードは使用しません。メニューに表示するのは直近の状態だけです。ログイン時の起動は任意です。
- 再ビルドで署名が変わると、権限の再設定が必要になる場合があります。削除するときはログイン時の起動をオフにし、終了後に権限とアプリを削除します。

## 開発

- [実装の構成と判断](Docs/Architecture.md)
- [Macでの受入試験](Docs/Mac-checklist.md)

SwiftPM単体でテストするときは、先に `make library` でRustの静的ライブラリを作ります。Linuxでも `make test` で共通部分を検証できます。リポジトリのルートにこのフォルダの内容を配置すると、同梱のGitHub ActionsがmacOSでテスト、ビルドと署名検証を行います。アクセシビリティとIMEの確認には対話可能なMacが必要です。
