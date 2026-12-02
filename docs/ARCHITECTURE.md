# SONOVEIL アーキテクチャ（Phase 3時点）

```text
Source/
  Core/                 JUCE非依存（sonoveil_core）
    ParameterDescriptor.h   descriptorの契約と値の変換（正規化⇔物理、clamp、skew）
    ParameterRegistry.*     安定IDの一覧（唯一の正本）
    StateValidation.*       host stateの検証（原子的に適用するための判定）
    ModRouting.*            変調ルートのコンパイル（循環の拒否、評価順の決定）
    LatestValue.h           非RTスレッドから音声スレッドへ、最新の値を受け渡す（値ごとのオブジェクトの所有権を1つのatomicで渡す。音声スレッドは待たず、確保も解放もしない。読み手は1本。D-070、D-071）
    ValueText.*             入力された値と数値の文字列の解釈（文字列の全体が値のときだけ受け付ける。ロケール非依存）
  DSP/                  JUCE非依存（sonoveil_core）
    EngineParams.*          registryの値→エンジン用の構造体（ブロックごと、RT安全）
    Engine.*                ボイス割当、4スロット×5方式（VA/FM/WT/Noise/Additive）、Global LFOと変調の評価、2倍オーバーサンプリング、レイヤーミキサー、FXバス（レイヤーのインサート、センドA/B、Master）とレイテンシ補償
    Voice/                  オシレーター（PolyBLEP）、ADSR（Attackカーブ付き）、SVFフィルター、ハーフバンド、内蔵ウェーブテーブル
    FX/FxRack.*             32スロット×7バス、ユニットの受け渡し（非RTで生成）、順序のフェード、tail spillover、無音時の休止（D-037、D-040）
    FX/FxUnits.h            FXユニット：Reverb（Hall / Room / Plate）、Delay（Stereo / Ping Pong）、Chorus / Ensemble、Parametric / Tilt EQ、Compressor、Limiter（先読み）、Stereo Imager
    FX/{Reverb,Chorus,Imager}.h  試作FXから引き継いだDSP（音を変えないため、そのまま使う）
    Space/SpaceDsp.h        Spaceの部品：TPT SVF、LR4クロスオーバー＋All-pass補償（4帯域、和が平坦）、RBJシェルフ、デコリレーター、初期反射
    Space/SpaceDesigner.h   LayerSpace（Depth / Elevation / Diffusion、Hallへの送り）とGlobalSpace（Pan、Depth、Elevation、Diffusion、Size、Motion、4帯域M/Sイメージャー、Low Mono）。D-031
    Space/StereoMeter.h     相関、L/Rピーク、ベクトルスコープ用の点（ロックフリーでUIへ）
  Presets/PresetLibrary.*   ファクトリー（埋め込み）とユーザー（Application Support。変更はフォルダーのロックの中で、排他的な一時ファイル＋renameで行う。ロックを取れなければ変更しない。D-071）、お気に入り、プリセットの種類（Full / Sound-only / Motion / Space）
  Presets/Search.*          ブラウザの検索（タグ、AND / OR / 除外、近似、似た音色、Family）
  Plugin/StateIO.*      host blob（XML） ⇔ (id, value) の変換（JUCE）
  Plugin/CheckedParameter.h  値にならない文字列を受け付けないfloatパラメーター（UIは現在値を保ち、ホストへは現在値を返す）
  PluginProcessor.*     APVTSをregistryから生成。processBlockは無音と出力段のみ
  PluginEditor.*        Header / SimplePage / AdvancedPage / ヘルプ行 / 鍵盤（Standaloneのみ）
  UI/Common/            シリーズ共通部品（Theme・Widgets・Header）。製品の差分はThemeTokensで注入
  UI/Pages.*            Simpleページ、Advancedのタブ
  UI/AdvancedPages.*    LAYERS / MODULATION（ParamSectionがregistryから操作部品を作る）
  UI/FxPage.*           FXタブ：バス選択、チェーンの行（ドラッグで並べ替え、On、右クリックで複製・クリア）、スロットの編集、センド / リターン
  UI/Browser.*          プリセットブラウザ（FMLUMEの構成を踏襲）。Exploreのワーカー（ExploreWorker）を所有し、破棄の前に停止して終了を待つ（D-071）
  UI/ModAssign.*        XYパッド、MACROSタブ（ソースごとの割当の編集）
  UI/SpacePage.*        SPACEタブ（Global、4帯域イメージャー、帯域表示とクロスオーバーのドラッグ、レイヤーごとの空間、メーター、MONO試聴）と、Spaceプリセットの選択（Simpleにもある）
Tests/                  JUCE UnitTest（CTest）。--snapshot（UIのPNG）、--palettes、--dump-params
tools/                  sonoveil_render（試聴用のWAV書き出しと計測）、sonoveil_bench（性能、SPEC §14）、Fixtures.h（固定の和音）
Resources/Presets/Factory/  ファクトリープリセット（JSON）
Resources/Presets/Space/    ファクトリーのSpaceプリセット（JSON、10個）
scripts/                build / test / validate
```

依存の向き：Core → Plugin/StateIO → Processor → UI。CoreはJUCEにもUIにも依存しない。UI/CommonはProcessorに依存しない（APVTSだけを受け取る）。

スレッド：
- 音声スレッドは、ブロックの先頭でAPVTSのraw値を読み、`EngineParams` に写す。確保・ロック・I/Oは行わない。
- バッファは `prepareToPlay` で確保する。ホストのブロックが大きい場合は分割して処理する。
- Standaloneの画面鍵盤は、ロックフリーのFIFOでノートを渡す。
- 制御レートは16サンプルで、絶対サンプル位置に揃える。そのためホストのブロック長によらず出力が同じになる（テストで確認）。
- UIはタイマー（30Hz、表示中のみ）でメーターやCPUのスナップショットを読む。
- stateの読み込みはメッセージスレッドで検証し、成功した場合だけパラメータへ反映する。

信号の流れ（Phase 3）：
```text
ボイス → レイヤーバス（2倍OS → 間引き）→ DCブロッカー → リズムゲート
      → LayerSpace（Elevation / Depth / Diffusion、Hallへの送り）→ レイヤーのLevel / Pan / Width
      → Ensemble → Hall（入力＝ミックス×Hall Mix＋Depthの送り、返り×GlobalのDepth）→ 試作Imager
      → GlobalSpace（Pan → シェルフ → 初期反射 → Diffusion → 4帯域M/S）
      → 出力ゲイン → メーター → （MONO試聴）
```

信号の流れ（Phase 4A）：
```text
ボイス → レイヤーバス → DCブロッカー → リズムゲート → レイヤーのインサートFX（4スロット）→ レイテンシ補償
      → LayerSpace（Depthの送り → Send A）→ Level / Pan / Width ─┬→ ドライ
                                                              ├→ Send A（ポストフェーダー）→ 4スロット → Return ×（GlobalのDepth）
                                                              └→ Send B（ポストフェーダー）→ 4スロット → Return
      ドライ＋返り（遅いセンドに揃える）→ Master FX（8スロット）→ GlobalSpace → 出力ゲイン → メーター
```
Core/FxTypes（JUCE非依存）：タイプの一覧、P1〜P8の意味、順序の符号。Core/FxMigration：試作FX（proto.*）の移行（D-038）。

モジュレーション（Phase 4B）：
- `Core/ModRouting`：ソース（LFO 8、MSEG 8、Random 4、Step 4、Follower 2、Math 8、コントローラー、音ごとのソース）、ルートのコンパイル（循環の拒否、Poly → Globalの拒否、評価順）。
- `Core/ModData`：MSEGの点とStepの値（構造データ）。`DSP/Modulation/Modulators.h`：モジュレーターの計算（純粋な関数と状態）。
- Engine：Globalのノードとルートを、制御ティック（16サンプル）ごとに評価する。Polyのノードとルートは、ボイスごとに計画（`polyOps`）に沿って評価し、レイヤー値の写し（vp）とボイスごとの補間（FM / WT / フィルター / Level / Pan）に反映する。Followerは観測点のエンベロープを、固定の遅れで読む。
- UI：`UI/ModPage`（MODULATION / MOTION）、`ui::ModulationHost`（ノブへのドロップ、リング、ツールチップ）。

## 音色の適用とスレッド（D-071）

- 音色のモデル（ルート、形、パターン、名前、Undo）はメッセージスレッドのもの。音声スレッドは、パラメーターを atomic で、構造を `Core/LatestValue.h` で受け取り、ロックを取らない。
- 1つの音色の適用（状態の復元、プリセットの読み込み、ルート・形・パターンの編集、FXの要求とレイテンシ、`prepareToPlay`）は、非RTの再帰ロック `applyLock` の中で最初から最後まで行う。ロックの順序は `callbackLock` → `applyLock` → `stateLock` またはFXラックのロック。
- ホストは `get / setStateInformation` をメッセージスレッド以外から呼べる（音声コールバックからは不可）。有効な状態はその場でDSPと取得用スナップショットへ反映し、モデルは世代つきの保留としてメッセージスレッドを待つ。メッセージスレッドは、モデルを変える前に保留を引き取る。
- 状態の復元では、無音のFXスロットは次のブロックでフェードなしに新しいユニットを採用する。鳴っているスロットは10 msのフェードを経る。
- **`applyLock` を持ったまま、ホストを呼ばない（D-074）。** `applyLock` は `ApplyScope` を通してだけ取れる。その中では、パラメーターの値（APVTSと画面のリスナーを含む）とレイテンシー（`setLatencySamples`）を確定し、ホスト向けの通知（値、ジェスチャー、`audioProcessorChanged`）だけを `Plugin/HostNotifier` が貯める。そのスレッドが最も外側のロックを離したあと、同じスレッドで、同じ順序で渡す（適用を呼んだ関数が戻る前。メッセージループには頼らない）。貯めたあとに別の音色が適用されていた値は、古い値ではなく、そのパラメーターのいまの値を渡す。レイテンシーの通知は必ず渡す。通常の編集とオートメーションは貯めない。
- **未解決の既知の問題（L-1、D-075）：JUCE のレイテンシーのデータ競合。** JUCE 9.0.6 の `latencySamples` は素の `int` で、`getLatencySamples()` は仮想関数ではない。書き込みは `applyLock` の中だが、ラッパーとホストの読み取りはロックの外にある。あるスレッドが通知を渡している間に、別のスレッドがレイテンシーの違う音色を適用すると、読み取りと書き込みが重なる（C++ のデータ競合、未定義動作）。通知時の読み取りは、中継の導入でロックの外に出た経路。ホストが任意の時点で読む経路は、それ以前からある。VST3 ラッパーの `lastLatencySamples` にも同じ可能性がある（ソースの読み取り）。公開 API では、ホストを呼ぶ間ロックを持たない限り閉じられない。**JUCE は改変しない**ので、解消していない。詳細と再検証の手順は `docs/JUCE_LATENCY_THREAD_SAFETY.md`、再現は `scripts/verify_juce_latency_race.sh`（通常のテストには含めない）。
- プロセッサーの破棄は、すべての呼び出しが戻ってから（ホストの責任）。実行中のタイマー／非同期コールバックは `callbackLock`（再帰ロック）で、ホストへの通知の終わりまで待つ。通知の中でホストがメッセージループを回すと、同じスレッドでタイマーや非同期更新がもう一度走る（外側は自分の処理を終えていて、`applyLock` を持っていない）。
