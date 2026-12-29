# 実装の構成

## コードの置き場所

| 場所 | 変更するもの |
|---|---|
| Sources/Saltor/App | メニュー、設定、起動、ヘルプ |
| Sources/Saltor/System | Quartzイベントタップ、AX要素と選択、通信期限 |
| Sources/InputSource | Carbonの入力ソース種別とSecure Inputの確認 |
| Sources/Navigation | キーの所有状態、移動の取りまとめ、行の取得、境界補正、次停止位置の探索 |
| Sources/CSegmenter | SwiftとRustの間のCヘッダ |
| Windows/App.cpp・Saltor.rc | Windowsの通知領域、設定、動作確認画面 |
| Windows/Keyboard.cpp・Press.h | Windowsのキー受付、長押し、タイムアウト |
| Windows/Focus.cpp・Field.cpp | Windowsのフォーカス、IME、入力欄の読み取りと選択 |
| Windows/Navigation.cpp | Windowsの行と単語の境界、移動先の計算 |
| Segmenter | Vaporetto静的ライブラリ、固定した依存関係と学習済みモデル |
| Tests/NavigationTests | 実モデルと疑似入力欄のテスト、例文と期待位置 |
| Tests/Windows | 同じ例文を使う回帰試験とWindowsの入力欄のテスト |
| Resources・Scripts | アプリのメタデータ、ライセンス、署名・パッケージ作成 |

## Mac版の処理の順序

1. メインスレッドで入力ソースと利用設定を更新し、ロックで保護したスナップショットをキー受付スレッドに渡します。
2. EventTapは左右キーだけを判定します。PressRouterは最初の押下で決まった消費・通過をキー解放まで維持します。長押し中に別の入力欄へ移ると独自移動を止めます。
3. FocusとAXFieldは前面PIDとAX要素、保護・編集・変換状態を調べ、選択範囲を直接変更できるときだけ本文を参照します。AXTextInputMarkedRangeは非標準属性です。
4. TextWindowは前後256 UTF-16単位から始めて最大各2,048単位まで範囲を広げ、論理行を確定します。範囲読み取り非対応時のAXValue代用は全長4,096単位以下に限定します。
5. Segmenterは原文をUTF-8で渡し、Rustで計算したUTF-16の語末を受け取ります。Rust側は予測器を再利用し、入力文を借用するVaporettoのSentenceは呼び出しごとに作成・破棄します。BoundariesはSwiftの書記素境界に絞りつつ、小数、英数字、空白、句読点を1パスで補正し、Navigatorは目的方向の次停止位置が見つかった時点で走査を打ち切ります。
6. MoveCoordinatorは選択範囲、読み取った原文のUTF-16列、フォーカスを再確認し、選択範囲の長さを0にして位置を一度だけ設定します。AXには確認と設定を一括で行う仕組みがないため、確認直後の状態変化のリスクが残ります。設定結果が不明なときはその欄で追加移動を停止します。

初期値は個別のAX通信4 ms、書き込み開始まで8 ms、照合開始まで12 msです。OSの応答時間に厳密な上限はありません。実機で標準操作への切り替わりが多い場合は、まずAXの呼び出し回数と待ち時間を確認します。

## Windows版の処理の順序

1. 専用スレッドの `WH_KEYBOARD_LL` フックで左右矢印の押下・解放を判定します。キーの組み合わせが一致したときだけ別のスレッドに移動を依頼します。最初に通過させたキーのリピートには介入しません。独自移動を始めた場合、修飾キー、入力欄、カーソル位置が変わったらキーを離すまで追加の移動を止めます。
2. 作業スレッドはCOMのMTAで動作します。前面ウィンドウ、フォーカス、IMEの状態を調べます。標準のEditとRich Editは、IMEがオフで全長4,096 UTF-16単位以下なら `EM_GETSEL` と `WM_GETTEXT` を使います。Rich Edit 2以降の段落区切りは内部の位置に合わせて1単位に戻します。
3. それ以外はUI AutomationのTextPatternを使います。CacheRequestで要素の属性とパターンをまとめて取得し、編集可能で保護されていない単一選択の入力欄に限り、移動方向にある選択端から前後256単位から最大各2,048単位まで段階的に読みます。IMEがオンならTextEditPatternで変換中でないことを確認できる場合のみ進みます。
4. Swift版と同じRustライブラリから語末のUTF-16位置を受け取ります。WindowsのICUの書記素反復子と作業領域を再利用し、小数・英数字・空白・句読点を1パスで補正しながら目的方向の次停止位置が見つかった時点で走査を打ち切ります。UI Automationの文字数の数え方は入力欄によって異なるため、移動予定の範囲が実際に同じ文字列を含むことを照合します。
5. 本文、選択、フォーカス、IMEを再確認してから、`EM_SETSEL` または `Select` を一度だけ実行し、結果を照合します。確認と設定の間で入力欄が変わる可能性は残ります。フックの待機期限は55 msです。期限までに設定を始めていない場合は依頼を取り消して元のキーを通します。設定を開始した場合は結果が不明でもキーを通さず、二重移動を避けます。

## モデルの管理

[公式配布 v0.5.0](https://github.com/daac-tools/vaporetto-models/releases/tag/v0.5.0) の辞書なし短単位モデル Middle（`bccwj-suw_c0.5`、展開後535,765バイト）を使用します。Vaporetto 0.6.5と組み合わせ、変換不要の形式で固定しました。現行の新しい形式へ更新するときは[公式手順](https://github.com/daac-tools/vaporetto)で変換し、各OSのビルドスクリプトにあるチェックサムを更新して回帰試験を実行してください。モデルはRustのinclude_bytes!で静的に組み込みます。

分割は短単位の予測であり、辞書による解析と同じ結果は保証しません。開発用の24文では「すもももももももものうち」に既知の差があります。Testsのsegmentation.txtは分割の試験、navigation.jsonは位置の試験です。後者のchecksは選択開始・長さ・左の期待位置・右の期待位置の順で、単位はUTF-16です。

[uvim](https://github.com/celve/uvim) のキー受付・入力欄の機能判定と[たんごカーソル](https://github.com/ttrace/japanese-morhpeme-handler) の行単位の境界探索を参考に、独自に実装しています。
