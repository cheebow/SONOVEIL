# SONOVEIL — シリーズ共通UIガイドライン

対象：POLYBRISK、FMLUME、SONOVEIL。既存2製品の実装を基準とする。本書の具体的な寸法・色・マクロ初期名称は既存コード確認前の暫定案。STRIWEAVEは対象外。

## 1. 実装前調査
- 参照可能なリポジトリからEditor、LookAndFeel、theme、knob、preset browser、FX、macro、modulation、layoutを調査し、`docs/UI_COMPATIBILITY.md` にパス・差分・再利用方法を記録。
- 両製品で仕様が異なる場合は共通部分と相違点を記録し、既存製品の動作を壊さない方針を選ぶ。ソースがない場合は仮のアダプタを作る。既存画面を確認したと主張しない。

## 2. 共通要素
| 要素 | 仕様 |
|---|---|
| Header | ロゴ、プリセット名、前後切替、ブラウザ、お気に入り、保存、Simple/Advanced、設定 |
| Footer | CPU、Voice数、出力メーター、必要に応じ拡大率 |
| Theme | 共通の背景、文字、フォント、余白、角丸、ボーダー。製品アクセントのみ変更 |
| Knob | 既存のドラッグ方向・感度・修飾キー・既定値復帰・値入力を踏襲 |
| Modulation | ソースからドラッグ割当、リングに変化範囲、複数割当表示、右クリック削除 |
| FX | 同じチェーン編集操作、並べ替え、バイパス、プリセット保存 |
| Browser | 検索、タグ、お気に入り、Factory/User、前後切替、明確な選択状態 |
| Accessibility | フォーカス、ラベル、キーボード、HiDPI、色だけに依存しない識別 |

## 3. SONOVEIL固有画面
- Simple：共通ヘッダー、プリセットタグ、音の動きを示す軽量表示、4マクロ＋展開式追加4マクロ、Motion/Space/FX選択、XY/Morphへのアクセス。追加FXマクロ8個は別パネル。未実装機能は非表示または明示的無効。
- Advanced：LAYERS（4スロットの合成方式選択、VA/FM等の専用エディタとミキサー）、MODULATION（ソースとMatrix）、MOTION（プリセットとカーブ）、SPACE（幅・距離・浮遊感・メーター）、FX（バス選択とチェーン）、MACROS（割当編集）。
- Browserは共通画面構造に聴感タグの多軸フィルタを加える。Verse/Pre-Chorus/Chorus/Bridge、Background/Support/FeaturedタグとSound Familyの関連音色表示を追加する。Presence/Sparkleは既存マクロ枠を利用し、初期ファクトリー音色ではPresenceへのアクセスを容易にする。フィルタ状態を保持し、プリセット読み込みは明示的選択で実行。
- Spaceは2ch処理のみ。ElevationはGrounded/Floatingの印象を表し、物理定位のような3D表示は避ける。Width/Depthは独立表示。
- 暫定テーマ：ダーク系、アクセント #80C4E1。既存テーマがあればそれを優先。画面寸法1200×800、最小1000×650は目安。

## 4. 受入条件
- 同じ操作が3製品で同じ意味を持つ。Simple/Advanced切替や画面リサイズでDSP stateを変更しない。
- ノブの操作、マクロ・変調の割当、Undo/Redo、ブラウザ、FX並べ替えを検証。表示値と実値が一致する。
- 100%/150%/200%表示で欠けや重なりがないことを確認。モジュレーション描画はUIスレッドで低頻度更新。
- 実際の既存UIと比較できない試験は未検証と記録する。
