<p align="center">
  <img src="Resources/AppIcon.png" alt="" width="96" height="96">
</p>
<h1 align="center">Saltor</h1>
<p align="center">
  日本語の文章を単語ごとに移動できる、MacとWindowsの常駐アプリです。<br>
  Macでは <kbd>⌥ Option</kbd>、Windowsでは <kbd>Ctrl</kbd> を押しながら <kbd>←</kbd> / <kbd>→</kbd> を押します。
</p>
<p align="center">
  <a href="https://saltor-app.github.io/saltor/"><strong>デモサイトを開く</strong></a>
  &nbsp; · &nbsp;
  <a href="https://saltor-app.github.io/saltor/#demo">ブラウザで試す</a>
  &nbsp; · &nbsp;
  <a href="#homebrewでインストール">インストール</a>
  &nbsp; · &nbsp;
  <a href="#macの初期設定">Macの初期設定</a>
  &nbsp; · &nbsp;
  <a href="#windowsの初期設定">Windowsの初期設定</a>
</p>

たとえば「明日は講演でピクニックです。」と誤って変換を確定してしまったとき、文末から <kbd>⌥ Option</kbd>（Windowsでは <kbd>Ctrl</kbd>）を押しながら <kbd>←</kbd> を4回押すと、9文字分戻って「講演」のすぐ後ろにカーソルが移ります。そのまま「講演」を消して「公園」と打ち直せます。

https://github.com/user-attachments/assets/fc1b560a-bd22-4bac-be9f-ca4c257f321b

[効果音付きの動画を開く（MP4、13秒）](https://saltor-app.github.io/saltor/saltor-demo.mp4) · [スマートフォン向けの縦長の動画を開く](https://saltor-app.github.io/saltor/saltor-demo-mobile.mp4)

## ブラウザで試す

1. [デモページ](https://saltor-app.github.io/saltor/#demo)を開き、サンプルから「動画の例文」を選びます。
2. 「← 前の単語」ボタンを4回押すと、「。」「です」「ピクニック」「で」の順にカーソルが戻ります。
3. 「講演」の2文字を削除し、「公園」と入力します。

```text
変換後     明日は講演でピクニックです。│
⌥ ← × 4    明日は講演│でピクニックです。
修正後     明日は公園│でピクニックです。
```

`│` はカーソルの位置を表します。Saltorが行うのはカーソルの移動だけで、文字の削除や入力はこれまでどおり手動で行います。デモページではアプリをインストールせずに動作を試せますが、カーソル移動が働くのはページ内の入力欄だけです。なお、デモページとアプリでは単語の区切り方が異なる場合があります。

## ショートカットを変更する

WindowsではタスクトレイのSaltorアイコン、Macではメニューバーの「語」から「ショートカットを変更…」を開きます。使いたい修飾キーを押しながら <kbd>←</kbd> または <kbd>→</kbd> を押すか、画面でキーを選び、「保存」を押します。

| OS | 既定の修飾キー | 選べるキー（複数選択可） |
| --- | --- | --- |
| Windows | Ctrl | Ctrl、左 Alt、Shift、Windows |
| macOS | Option | Control、Option、Shift、Command |

左右の矢印に同じ設定を使います。修飾キーは1つ以上必要です。「既定に戻す」を押して保存すると初期設定に戻ります。旧版で選択した組み合わせは引き継がれます。

OSが優先する操作は登録しても使えない場合があります。Shiftを含めると、対象の入力欄ではその組み合わせで範囲選択の代わりに単語移動します。Windowsの右 Alt（AltGr）は対象外です。

## Windowsの初期設定

Windows 11（x64）向けの開発版です。Windows版はまだGitHub ReleasesやWinGetに公開していません。MSIと実行ファイルは未署名です。

**MSIでインストール**　[ソースからビルド](#windows版のビルド)した場合は、リポジトリのルートで次のコマンドを実行します。MSIを直接ダブルクリックしてもインストールできます。

```powershell
msiexec.exe /i ".\dist\Saltor-Windows-x64.msi" /passive /norestart
```

インストール先は `%LOCALAPPDATA%\Programs\Saltor` です。現在のユーザーだけが使えます。インストールが終わったら、スタートメニューで「Saltor」を検索して開きます。更新時はトレイで「Saltor を終了」を選んでから、新しいMSIを実行してください。

**ZIPで使う**　`Saltor-Windows-x64.zip` を展開し、フォルダー内の `Saltor.exe` を開きます。

1. 初回起動時の「動作確認と使い方」で、IMEをオフにして <kbd>Ctrl</kbd> + <kbd>→</kbd> を押します。「私は│東京都」から「私は東京│都」まで進めば成功です。<kbd>Ctrl</kbd> + <kbd>←</kbd> で戻ります。
2. 「トレイにしまう」で画面を閉じてもSaltorは動作します。通知領域の青いアイコンをクリックすると、直前の操作結果や設定を確認できます。見当たらない場合は隠れているアイコンを表示してください。
3. 必要に応じて「サインイン時に起動」をオンにします。アプリを移動するときは、いったんオフにして移動先で設定し直してください。

### Windowsのショートカットと競合

既定の <kbd>Ctrl</kbd> + <kbd>←</kbd> / <kbd>→</kbd> は、[Windows標準の単語移動](https://support.microsoft.com/ja-jp/accessibility/windows/keyboard-shortcuts-in-windows)と同じです。初期設定では対応する入力欄の日本語を含む行で、Saltorが単語の区切りを決めます。英語だけの行や、<kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>←</kbd> / <kbd>→</kbd> による範囲選択はそのまま使えます。

| やりたいこと | トレイのメニューで選ぶ項目 |
| --- | --- |
| 標準の単語移動を残してSaltorを別のキーで使う | 「ショートカットを変更…」で Ctrl と左 Alt などを選びます |
| 英語だけの行でも使う | 「日本語を含む行のみ」のチェックを外す |
| すべてのキー操作を元のアプリに任せる | 「一時停止」。使い始めるときは「再開」 |
| 例文をもう一度試す | 「動作確認と使い方…」 |

Windowsの標準入力欄（Edit・Rich Edit）と、UI Automationで選択範囲を取得・変更できる一部の入力欄に対応します。パスワード欄、読み取り専用、長すぎる行、変換中や変換状態を確認できない場合などは標準操作を優先します。IMEをオンにしたまま動かない場合は、変換を確定してIMEをオフにしてください。アプリごとの確認項目は[Windowsでの受入試験](Docs/Windows-checklist.md)にあります。

解析はPC内で行います。入力内容の保存や外部送信、クリップボードの使用、キー入力の再送は行いません。削除する場合は「サインイン時に起動」をオフにし、「Saltor を終了」を選びます。MSI版はWindowsの「設定」→「アプリ」→「インストールされているアプリ」でSaltorをアンインストールします。ZIP版は展開先のフォルダーを削除します。ユーザーごとの設定は `HKEY_CURRENT_USER\Software\Saltor` に残ります。

## Homebrewでインストール

**Apple Silicon搭載のMac、macOS 14（Sonoma）以降** に対応しています。[Homebrew](https://brew.sh/ja/) をインストール済みのMacで、ターミナルを開いて次のコマンドを実行してください。

```sh
brew install --cask saltor-app/tap/saltor
```

[SaltorのHomebrew Cask](https://github.com/saltor-app/homebrew-tap/blob/main/Casks/saltor.rb) が[リリースのZIP](https://github.com/saltor-app/saltor/releases/latest)をダウンロードし、SHA-256を照合して「アプリケーション」にインストールします。

## Macの初期設定

配布版はアドホック署名で、Appleの公証は受けていません。初回起動時に開発元を確認できないと表示された場合は、入手元を信頼できることを確認したうえで「システム設定」→「プライバシーとセキュリティ」からSaltorの「このまま開く」を選びます。[Appleの案内](https://support.apple.com/ja-jp/guide/mac-help/mh40616/mac)もご確認ください。

1. **アプリを起動する**  
   「アプリケーション」の `Saltor.app` を開きます。ターミナルでは `open -a Saltor` でも起動できます。
2. **アクセシビリティを許可する**  
   メニューバーに表示される「語!」をクリックし、「アクセシビリティ設定を開く…」を選びます。「システム設定」→「プライバシーとセキュリティ」→「アクセシビリティ」で **Saltor** をオンにします。メニューバーの表示が「語」に変わらなければ、アプリを再起動してください。
3. **動作を確認する**  
   メニューバーの「語」から「動作確認と使い方…」を開き、入力モードを英数に切り替えます。例文の「東京」の直後にカーソルを置き、<kbd>⌥</kbd> + <kbd>←</kbd> で「東京」の直前まで戻れるか確認します。
4. **ログイン時に自動で起動する（任意）**  
   必要な場合は、メニューバーの「語」から「ログイン時に起動」を選びます。

| やりたいこと | 操作 |
| --- | --- |
| 前の単語に戻る | <kbd>⌥</kbd> + <kbd>←</kbd> |
| 次の単語に進む | <kbd>⌥</kbd> + <kbd>→</kbd> |
| macOS標準の <kbd>⌥</kbd> + <kbd>←</kbd> / <kbd>→</kbd> の動作を残す | 「ショートカットを変更…」で別の組み合わせを選びます。VoiceOverの操作と競合する場合は ⌃⌥ を避けてください |
| 動作を一時停止する・再開する | 一時停止するときはメニューバーの「語」から「一時停止」を、再開するときは「語Ⅱ」から「再開」を選びます |

### うまく動かないとき

- まず変換を確定してください。確定後もうまく動かない場合は、日本語入力中に変換状態を正しく判定できていない可能性があるため、英数入力に切り替えて試してください。メニューバーの「語」を開くと、直前の操作がどう処理されたかを確認できます。
- 初期設定では、日本語を含む行だけが対象です（漢字だけの行も含まれます）。メニューの「日本語を含む行のみ」のチェックを外すと、英語だけの行などでも有効になります。
- パスワードの入力欄、複数箇所を選択している状態、極端に長い行、カーソル位置の取得や変更に対応していない入力欄などでは、Saltorによるカーソル移動は働きません。その場合は、使っているアプリ側のショートカットがそのまま動作します。
- テキストを1か所だけ選択している状態で操作すると、選択を解除して移動方向の端にカーソルを置きます。既定の設定では、Shiftキーを組み合わせた範囲選択や、文字の削除操作には影響しません。
- アプリをビルドし直して署名が変わった場合は、システム設定でアクセシビリティの許可を設定し直してください。

### プライバシー

Saltorは、カーソル移動に必要な文章の解析をすべて手元のMac内で行います。入力した内容を保存したり外部へ送信したりすることはありません。また、クリップボードを使ったり、キー入力を擬似的に発生させてカーソルを動かしたりする仕組みも使っていません。

### 更新と削除

いずれもメニューバーから「Saltorを終了」を選んでから実行します。削除する場合は、終了前に「ログイン時に起動」をオフにし、終了後にアクセシビリティの許可を取り消してください。

| 操作 | コマンド |
| --- | --- |
| 更新 | `brew upgrade --cask saltor-app/tap/saltor` |
| 削除 | `brew uninstall --cask saltor` |

## 開発

### Windows版のビルド

Windows 11（x64）、Visual Studio 2022 Build Toolsの「C++ によるデスクトップ開発」（MSVC x64とWindows 11 SDK）、[Rust](https://www.rust-lang.org/tools/install) 1.88以降のMSVC版、PowerShellを使います。初回はCargoの依存パッケージをダウンロードします。リポジトリのルートで実行してください。

```powershell
.\Scripts\build-windows.ps1 -Test -Installer
```

`-Test` でRustとWindows版のテストを実行します。`-Installer` を付けると初回にNuGetからWiXを取得し、SHA-256を照合してからMSIを作成します。ZIPだけ必要な場合は `-Installer` を省略できます。[Windows用ワークフロー](.github/workflows/windows.yml)はMSIを検証し、`dist` 内のMSI・ZIP・`SHA256SUMS-Windows.txt` をビルド成果物として保存します。

<details>
<summary>配布担当者向け — Windows版の公開後に使えるコマンド</summary>

最新の正式リリースに上記3ファイルを添付すると、次のコマンドでダウンロードできます。Windows版が未公開の間は使えません。

```powershell
curl.exe -fL https://github.com/saltor-app/saltor/releases/latest/download/Saltor-Windows-x64.msi -o Saltor-Windows-x64.msi
if ($LASTEXITCODE -ne 0) { throw "Download failed" }
Get-FileHash .\Saltor-Windows-x64.msi -Algorithm SHA256
```

リリースの `SHA256SUMS-Windows.txt` と一致することを確認し、ダウンロードしたフォルダーで `msiexec.exe /i ".\Saltor-Windows-x64.msi" /passive /norestart` を実行します。

</details>

### Mac版のビルド

GitHub Actionsで[macOSのビルドとテスト](https://github.com/saltor-app/saltor/actions/workflows/mac.yml)および[Homebrewからのインストールと削除](https://github.com/saltor-app/homebrew-tap/actions/workflows/install.yml)を確認できます。各アプリの入力欄や日本語IMEでの動作は、[Macでの受入試験](Docs/Mac-checklist.md)を参照してください。

ビルドには、macOS 14以降、Swift 5.9以降（Xcode 15以降またはCommand Line Tools）、Cargoを含む [Rust](https://www.rust-lang.org/tools/install) 1.88以降、`make` が必要です。Command Line Tools は `xcode-select --install` でインストールできます。初回のビルドでは依存パッケージを取得するためインターネット接続が必要ですが、日本語の単語分割に使うモデルはリポジトリに含まれています。

```sh
git clone https://github.com/saltor-app/saltor.git
cd saltor
make test
make app
open dist
```

生成される `dist/Saltor.app` は、ビルドを実行したMacのCPUアーキテクチャ向けになります。既定ではローカル開発用のアドホック署名でビルドされ、Appleによる公証は行われません。別の署名IDを使う場合は `make app SIGN_IDENTITY="署名ID"` のように指定してください。

Swift Package Manager 単体でテストを実行する場合は、あらかじめ `make library` でRustの静的ライブラリをビルドしておく必要があります。Linux環境でも `make test` で共通処理のテストを実行できますが、アクセシビリティ機能や日本語入力と組み合わせた動作確認にはMacが必要です。

### デモサイトの更新

[Demo/index.html](Demo/index.html) をブラウザで開くと、手元の環境で表示や動作を確認できます。横長・縦長のMP4動画と、それぞれのサムネイル画像（WebP形式）は同じフォルダに置いてください。

`main` ブランチの `Demo/` ディレクトリ、または [公開用のワークフロー](.github/workflows/pages.yml) を更新すると、GitHub Actionsによって `Demo/` 内のファイルだけが[デモサイト](https://saltor-app.github.io/saltor/)に公開されます。デモ動画を差し替えたときは、このREADMEの上部に埋め込んでいる動画もあわせて更新してください。

<details>
<summary>リリースと配布の準備</summary>

[リリース用のワークフロー](.github/workflows/release.yml)は `v0.1.0` などのタグをプッシュすると実行され、ビルドに成功すると `Saltor.app.zip` と `SHA256SUMS.txt` をGitHub Releasesに公開します。

リリース後に公開されたZIPのSHA-256を `SHA256SUMS.txt` と照合し、`bash Scripts/update-cask.sh <version> <sha256>` で [Caskの定義](Casks/saltor.rb) を更新します。同じファイルを [saltor-app/homebrew-tap](https://github.com/saltor-app/homebrew-tap) の `Casks/saltor.rb` にも反映し、インストールテストの結果を確認してください。

</details>

### 関連ドキュメント

- [実装の構成](Docs/Architecture.md)
- [Macでの受入試験](Docs/Mac-checklist.md)
- [Windowsでの受入試験](Docs/Windows-checklist.md)
- [サードパーティのライセンス](Resources/ThirdPartyNotices.txt)
