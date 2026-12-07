# Claude Code 開発指示

## 最初に読むもの
`SPEC.md` を製品仕様の正本として読む。製品名はSONOVEIL。`UI_GUIDELINES.md` と `COMMON_ARCHITECTURE.md` と `PRESET_DESIGN.md` も必ず読む。既存のリポジトリがあれば最初に調査し、既存コードを無断で破棄しない。

## 作業方法
1. 現在のコード・依存関係・ビルド環境を確認。
2. SPEC.md の Phase 0 から順番に作業し、現在Phaseの具体的タスクと受入条件を `docs/IMPLEMENTATION_STATUS.md` に記録。
3. JUCE/CMakeのバージョンを固定。ライセンスを確認。必要な外部依存は理由を記録して追加。
4. 小さな単位で実装、ビルド、テスト。失敗を隠さず修正。実行不可能な試験は未検証と記録。
5. 各Phase終了時に変更ファイル、ビルドコマンド、試験結果、残課題を記録し、次Phaseに進む前にレビュー可能な状態にする。

## 非交渉条件
- 通常の2chステレオのみ。HRTF、バイノーラル、立体音響規格は実装しない。
- グラニュラー合成を必須にしない。外部サービス・生成AI・外部サンプルライブラリに依存しない。
- 音声スレッドでロック、確保、I/Oを行わない。パラメータの安定ID、モジュレーションの基底値分離、状態互換性を守る。
- 全機能を一度に実装しない。UIだけのダミーを完成扱いしない。未実装項目は明確にする。
- 音色、Motion、Space、FXの独立プリセットとタグ検索を中核として扱う。
- 数値上限は暫定だが、仕様変更は理由と影響を記録し、重大な変更はユーザーに提示する。
- 自動テストと聴感確認を区別する。聴感確認していないものを確認済みと言わない。

## CheebowAudioKit SDK への依存（docs/DECISIONS.md D-078、D-079）
- パラメーターの記述子と値の変換（ParameterDescriptor）、状態の検証（StateValidation）、JSON の数値の検査（jsonHasUnsafeNumber）は CheebowAudioKit SDK の Core を使う。`CMakeLists.txt` で SDK の完全なコミットを固定し、構成のときに中身を確かめる（`<ビルド>/sonoveil-kit-source.txt` の `kind=sdk`）。SDK の側を直接直さない（直すのは CheebowAudioKit の開発リポジトリー）。ValueText・NumberText（値の入力の解釈）、状態の移行（FxMigration・ModData）、パラメーターの表は製品のもの。
- シリーズ共通の UI（テーマと LookAndFeel、ノブ・スライダー・選択・トグル、ヘッダー、状態の行、メニューとダイアログ、キーボードフォーカスの見張り、ホイール）は SDK の `CheebowAudioKit::juce_ui` を使う（SDK 0.5.0 から。JUCE は SONOVEIL のものを Kit が使う）。`Source/UI/Common/` は、その上に SONOVEIL のもの（トークンとロゴ、モジュレーションのリング、HostKnob のドロップでの割り当て、値の文字列、ヘッダーの設定）を足す薄い層。ページ・ブラウザー・モジュレーション・FX の画面は製品のもの。共通の部品の見た目や操作を変えたいときは、Kit の側で直す（製品の中で同じ部品を作り直さない）。キーを使う部品（プリセットのリストの矢印キー）は `allowKeyboardFocus` で許す。
- 構成では `-DSONOVEIL_COPY_PLUGIN=OFF` を別の引数で渡す（既定も OFF。2026-12-07 から。`ON` にできるのは、`SONOVEIL_DEV_IDENTITY=ON` の開発用ビルドで明示したときだけで、配布用ビルド、CI、`-DCHEEBOW_FORBID_PLUGIN_COPY=ON` の検証用ビルドでは構成が止まる。前に構成したフォルダーのキャッシュに残った `ON` は残るので、`CMakeCache.txt` の確認は毎回行う。検査の本体は CheebowAudioKit-Shared の `cmake/CheebowProductBuild.cmake`、テストは `scripts/test_cmake_guards.sh`）。検証のコマンドは `HOME`・`CFFIXED_USER_HOME`・`TMPDIR` を空のフォルダーにして実行する（`HOME` だけでは、JUCE は本来のホームを使う）。`-DFETCHCONTENT_FULLY_DISCONNECTED=ON` は使わない（SDK を取得できない）。公開前の SDK は `-DSONOVEIL_KIT_SDK_REPOSITORY=file://<ローカルの SDK のリポジトリー>`、Kit と一緒に変えるときだけ `-DFETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT=<手元の CheebowAudioKit>`。配布用ビルド（`-DSONOVEIL_DISTRIBUTION_BUILD=ON`、`scripts/package.sh`）は手元の Kit を拒否し、固定した SDK だけを使う（`scripts/test_cmake_guards.sh`）。

## 製品の最優先事項
- VA/FMハイブリッドの音質を最初に確立する。既存DSPは検証してから再利用する。
- 作曲時の下塗り用途を優先し、派手なデモ音色よりも小音量で使えるコードPADを作る。
- PRESET_DESIGN.mdの聴感ゲート、Sound Family、Presence/Sparkle、タグ仕様を遵守。人による試聴未実施の音色は候補扱いとする。

## 最初のタスク
Phase 0を開始する。まずPOLYBRISKとFMLUMEの参照可能なソース・UIを調査し、共通性と差分を記録する。アクセスできない場合は明記し、推測を既存仕様と断定しない。CMakeプロジェクト、JUCEプラグインターゲット（AU/VST3/Standalone）、最小Processor/Editor、パラメータdescriptorとstate管理の土台、テストターゲットを構築する。ビルドとテストが通ることを確認して報告する。配布用IDは既存製品との衝突を確認するまで固定しない。Phase 1以降はPhase 0の成果を前提に進める。SPEC.md §18の音質ゲートを守る。既存2製品のソースを無断変更しない。
