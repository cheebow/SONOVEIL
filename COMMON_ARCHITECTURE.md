# 共通コンポーネント設計

## 方針
見た目だけでなく操作と実装を共有する。ただし既存POLYBRISK/FMLUMEの破壊的リファクタリングをSONOVEILの前提条件にしない。まず既存コード調査、次に再利用可能な部分を抽出またはアダプタ化する。共通ライブラリ名SynthCommonは仮称。

## 構造案
```text
SynthCommon/
  CMakeLists.txt
  UI/Theme/
  UI/Components/     # Knob, MacroKnob, ModulationKnob, XYPad, Meter, TabBar
  UI/Panels/         # Header, Footer, Browser, FXChain, Matrix
  UI/Layout/
  Parameters/       # descriptor contracts, bindings
  Presets/          # interfaces, browser metadata
  Tests/
SONOVEIL/Source/
  Core/
  DSP/
  Presets/
  UI/               # product-specific pages and adapters
```

## 境界と依存関係
- 共通UIは音源固有のProcessor、voice、FX型に依存しない。parameter binding、preset provider、modulation route editor等の小さなインターフェースを介す。
- UIはベース値と変調表示値を分け、ホストautomation gestureの開始/終了を正しく通知する。RTスレッドへ直接UI操作を伝えない。
- Themeは製品ごとの差分をトークンで注入。コンポーネント内に製品名やアクセントをハードコードしない。
- DSP/FXの共有は品質・ライセンス・パラメータ互換性を検証してから段階的に行う。既存コードを共通化するためだけの変更は別タスクとする。
- 依存バージョンを固定し、共有コードの更新は個々の製品のビルド・state回帰試験後に取り込む。
- 別リポジトリが利用できない場合はSONOVEIL内に独立したCommonモジュールを設置し、後で抽出可能な境界を保つ。アクセスできない外部パスへの依存を必須にしない。

## Phase 0成果物
既存UI調査表、依存関係と再利用方針、最小共通ヘッダー・ノブ・テーマ、ビルド試験、state往復試験。既存製品の変更はユーザーの承認なしに行わない。共通化の完了は実際の2製品の比較なしに宣言しない。

## DSP再利用調査
POLYBRISKのVA/フィルター、FMLUMEのFM/PMオペレーター・エンベロープ・変調基盤を調査し、再利用可能性を記録する。SONOVEILは固定2〜4OPアルゴリズムを基本とし、既存自由接続エンジンの全機能移植を要求しない。音質・alias・RT安全性・ライセンスの検証を通過したコードのみ使用する。共通化が先行して音質ゲートを遅らせない。
