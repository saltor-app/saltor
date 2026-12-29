<p align="center">
  <img src="Resources/AppIcon.png" alt="" width="96" height="96">
</p>
<h1 align="center">Saltor</h1>
<p align="center">
  Macで日本語の文章を編集するときに、<kbd>⌥ Option</kbd> + <kbd>←</kbd> / <kbd>→</kbd> で単語ごとにカーソルを動かせるメニューバーアプリです。
</p>
<p align="center">
  <a href="https://saltor-app.github.io/saltor/"><strong>デモサイトを開く</strong></a>
  &nbsp; · &nbsp;
  <a href="https://saltor-app.github.io/saltor/#demo">ブラウザで試す</a>
  &nbsp; · &nbsp;
  <a href="#macの初期設定">Macの初期設定</a>
</p>

たとえば「明日は講演でピクニックです。」と誤って変換を確定してしまったとき、文末から <kbd>⌥ Option</kbd> を押しながら <kbd>←</kbd> を4回押すと、9文字分戻って「講演」のすぐ後ろにカーソルが移ります。そのまま「講演」を消して「公園」と打ち直せます。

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

`│` はカーソルの位置を表します。Saltorが行うのはカーソルの移動だけで、文字の削除や入力はこれまでどおり手動で行います。デモページではアプリをインストールせずに動作を試せますが、カーソル移動が働くのはページ内の入力欄だけです。なお、デモページとMacのアプリでは単語の区切り方が異なる場合があります。

## Macの初期設定

SaltorはmacOS 14（Sonoma）以降に対応したメニューバーアプリです。現在は開発中のため、[リリースページ](https://github.com/saltor-app/saltor/releases)での配布やHomebrewによるインストールは準備中です。ソースコードから `Saltor.app` をビルドした場合は、以下の手順で設定してください。

1. **アプリを起動する**  
   `Saltor.app` を「アプリケーション」フォルダに移して開きます。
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
| macOS標準の <kbd>⌥</kbd> + <kbd>←</kbd> / <kbd>→</kbd> の動作を残す | メニューバーの「語」から「⌃⌥ ← →」を選びます。VoiceOverを使っている場合は、操作が競合するため既定のままにしてください |
| 動作を一時停止する・再開する | 一時停止するときはメニューバーの「語」から「一時停止」を、再開するときは「語Ⅱ」から「再開」を選びます |

### うまく動かないとき

- まず変換を確定してください。確定後もうまく動かない場合は、日本語入力中に変換状態を正しく判定できていない可能性があるため、英数入力に切り替えて試してください。メニューバーの「語」を開くと、直前の操作がどう処理されたかを確認できます。
- 初期設定では、日本語を含む行だけが対象です（漢字だけの行も含まれます）。メニューの「日本語を含む行のみ」のチェックを外すと、英語だけの行などでも有効になります。
- パスワードの入力欄、複数箇所を選択している状態、極端に長い行、カーソル位置の取得や変更に対応していない入力欄などでは、Saltorによるカーソル移動は働きません。その場合は、使っているアプリ側のショートカットがそのまま動作します。
- テキストを1か所だけ選択している状態で操作すると、選択を解除して移動方向の端にカーソルを置きます。Shiftキーを組み合わせた範囲選択や、文字の削除操作には影響しません。
- アプリをビルドし直して署名が変わった場合は、システム設定でアクセシビリティの許可を設定し直してください。

### プライバシーとアプリの削除

Saltorは、カーソル移動に必要な文章の解析をすべて手元のMac内で行います。入力した内容を保存したり外部へ送信したりすることはありません。また、クリップボードを使ったり、キー入力を擬似的に発生させてカーソルを動かしたりする仕組みも使っていません。

アプリを削除するときは、Saltorのメニューから「ログイン時に起動」のチェックを外し、「Saltorを終了」を選んでください。その後、システム設定でアクセシビリティの許可を取り消し、`Saltor.app` を削除します。

## 開発

### ソースからビルド

> macOSでのビルドと実際の入力欄での動作は検証中です。[GitHub Actionsでのビルド結果](https://github.com/saltor-app/saltor/actions/workflows/mac.yml)もご確認ください。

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

Homebrew Cask用の[定義ファイル](Casks/saltor.rb)はApple Silicon向けです。リリース後に `bash Scripts/update-cask.sh <version> <sha256>` を実行してバージョン番号とSHA-256ハッシュ値を更新し、配布用の `saltor-app/homebrew-tap` リポジトリに配置する想定です。

</details>

### 関連ドキュメント

- [実装の構成](Docs/Architecture.md)
- [Macでの受入試験](Docs/Mac-checklist.md)
- [サードパーティのライセンス](Resources/ThirdPartyNotices.txt)
