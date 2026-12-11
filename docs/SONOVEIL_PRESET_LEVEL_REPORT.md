# SONOVEIL: Preset Level の追加 — 実装報告

2026-12-11。枝 `feature/preset-level`（`main` の `74d2095` から。**未コミット**）。判断の記録は `docs/DECISIONS.md` の D-088。

## 1. 結果

音色全体の音量を補正する専用のパラメーター **Preset Level** を追加した。依頼の仕様はすべて実装し、自動テストで確かめた。実際の DAW での確認と聴感の確認はしていない（6 章）。判断が要る点が 1 つある（5 章）。

| 仕様 | 実装 |
|---|---|
| 表示名 | Preset Level（ホストでの名前も同じ） |
| ID | `preset.level`（POLYBRISK と同じ） |
| 範囲・初期値 | −24〜+24 dB、0 dB |
| ダブルクリック | 0 dB に戻る（1 回のジェスチャーとしてホストに伝える） |
| 保存 | Full Sound のプリセットと DAW の状態 |
| オートメーション | 対応（20 ms の平滑化。段差なし） |
| OUT との関係 | 別のパラメーター。ゲインは掛け算 |
| Mod Matrix | 行き先にしない（OUT と同じ扱い） |

## 2. 信号の順序

```
レイヤー → 各バスの FX（Master の Limiter を含む）→ Space Designer
  → Preset Level × OUT（1 つの平滑化したゲイン）
  → 非有限値の除去と上限（+12 dBFS）
  → 出力メーター・LIMIT・SPACE のメーター → MONO → ホスト
```

- エンジンの出力の後に置いた。レイヤーの音量バランス、エフェクトへの入力（コンプレッサー・歪み・Limiter の掛かり方）、音色そのものは変わらない。
- メーターと `LIMIT` は Preset Level の後の音（ホストへ出る音）を示す。
- 安全の上限（+12 dBFS）は Preset Level の後にあり、今までどおり働く。
- **知っておくこと**: Master に Limiter を置いた音色でも、Preset Level を上げると Ceiling を超える（OUT と同じ）。FX の前に置けば超えないが、エフェクトの掛かり方が変わるので採らなかった。

## 3. UI

Advanced の **LAYERS** タブ、左下の **ALL LAYERS**（Voices と Chord Smoothing の右）に、シリーズ共通のノブを 1 つ足した。

- FMLUME・POLYBRISK が Advanced の Performance に置いているのに当たる場所。レイヤーの音量スライダーのすぐ下で、音色を作るときに開いているタブ。
- 大きさは S（34 px）、0 dB の中央から伸びる表示。
- ダブルクリックで 0 dB、Option クリックで既定値、右クリックのメニューで数値入力。ほかのノブのダブルクリック（数値入力）は変えていない。
- 既存の部品の位置は変えていない。Simple 表示には置いていない。
- 既定（1200 × 800）と最小（1000 × 650）のスナップショットで、はみ出しと重なりがないことを目で確かめた。

## 4. 互換性

| 項目 | 結果 |
|---|---|
| 既存のパラメーター | 公開済みの 1,175 個の ID・順序・範囲・既定値・versionHint・表示が変更前と一致。差は末尾に増えた 1 行だけ |
| 新しいパラメーターの位置 | 表の末尾、versionHint 2（公開後に足した最初のパラメーター。AU での並びが変わらない） |
| 0 dB での出力 | 変更前後のビルドで書き出した 8 本（4 音色 × FX あり・なし）がバイトまで一致 |
| 値のないプリセット・状態 | 0 dB として読む。通知は出さない |
| 保存形式 | 変更なし（ほかのパラメーターと同じ形で 1 項目増えるだけ） |
| Factory の音色 | 変更なし。どれも値を持たず 0 dB |
| Motion・Space・FX・Chain・Slot・Sound only | Preset Level を持たない。読み込んでも、Sound's own に戻しても値を保つ |
| Full Sound の読み込み | 保存された値に戻る。Undo できる |
| 変更の印「 *」 | Preset Level を変えると付く（音色の一部）。OUT は今までどおり付かない |

Preset Level を 0 dB 以外にして保存したものを 0.1.2 以前で開いたときの動作は確かめていない（状態では、知らない ID として無視される規則）。

## 5. 判断が要る点: OUT が音色と一緒に保存されている

今回の調査で分かった、**前からの動作**。今回は変えていない。

- OUT（`master.outputGainDb`）は Full Sound のプリセットに保存され、Full Sound の読み込みで置き換わる。Factory の音色を読み込むと 0 dB に戻り、User プリセットでは保存したときの値になる。
- ユーザーガイド 12 章の「上部の OUT は音色に含まれず、全体の音量です」と合っていない。
- POLYBRISK は OUT をプリセットから切り離している（POLYBRISK の D-055）。

Preset Level が入ったので、「音色の音量は Preset Level、ミックスの音量は OUT」と分けるなら、OUT を音色の読み込みで変えないようにするのが筋が通る。ただし、OUT を下げて保存してある User プリセットの音量が変わるので、互換性の判断が要る。**お勧め**: 次の変更として、音色の読み込みでは OUT を保つようにする（DAW の状態には今までどおり保存する）。

## 6. 検証

深さは Standard のうち必要なもの（DSP の出力段、ホストのパラメーター、状態に触れたため）。arm64、Release、自動コピー OFF、`HOME`・`CFFIXED_USER_HOME`・`TMPDIR` は空のフォルダー。

| 検証項目 | 方法 | 結果 |
|---|---|---|
| 0 dB で従来の出力と一致 | 変更前後の書き出しの比較、OUT だけのときとのビット一致、`render_regression`（全 129 音色） | 合格 |
| 正負のゲイン | ±0.1・±6・±12・±24 dB で、Limiter を通した音が正確に拡大・縮小されること | 合格 |
| プリセットと DAW の状態の保存・復元 | 往復、User フォルダー経由、Undo | 合格 |
| 旧プリセットとの互換性 | 値の項目を除いた状態・プリセット、Factory の全音色 | 合格 |
| OUT との独立 | 片方を動かしてももう片方は動かない、掛け算、OUT が −inf dB なら無音 | 合格 |
| 部分プリセット | 6 種類の読み込み、収録の Motion・Space・FX すべて、Sound's own | 合格 |
| DAW オートメーション | 再生中の変更が滑らかで、新しいゲインに落ち着くこと。pluginval strictness 5（VST3） | 合格 |
| UI の表示と操作 | ノブの場所・大きさ・重なり、ダブルクリック、スナップショットの目視 | 合格 |

- 全体: `ctest` 3 / 3 合格（`sonoveil_tests` 1,107,447 件・失敗 0、`sonoveil_no_test_hooks`、`render_regression`）。新しいテストは `Tests/PresetLevelTests.cpp`（9 項目、1,374 件）。
- `render_regression` は `ctest` に含まれる既存の回帰で、0 dB の互換性の確認として 1 回だけ実行した。

**実施していないもの**

| 項目 | 理由 |
|---|---|
| x86_64（Rosetta 2）、サニタイザー | 追加したのは 1 つの乗算で、アーキテクチャーに依存する処理を足していない |
| AU の auval・AU の pluginval | インストールが要る |
| PluginLab、Deep、CI | 依頼の範囲外（不要な全プリセット検証・Deep・CI はしない） |
| 実際の DAW での確認 | オートメーションの書き込みと、0.1.2 で保存したプロジェクトを開くことは未確認 |
| 聴感の確認 | していない |

旧データとの互換性は、値の項目を除いた状態とプリセットで確かめた。0.1.2 の実物で保存したプロジェクトは使っていない。

## 7. 変更したファイル

| ファイル | 内容 |
|---|---|
| `Source/Core/ParameterRegistry.h`・`.cpp` | `preset.level` を末尾に登録（versionHint 2） |
| `Source/PluginProcessor.h`・`.cpp` | 出力段のゲインを Preset Level × OUT に |
| `Source/UI/AdvancedPages.h`・`.cpp` | ALL LAYERS のノブ |
| `Tests/PresetLevelTests.cpp`、`CMakeLists.txt` | 新しいテストとその登録 |
| `docs/USER_GUIDE.md` | ノブの操作、保存、差し替え、LAYERS、全体の設定の表、オートメーション、FAQ、困ったとき |
| `docs/DECISIONS.md`（D-088）、`docs/IMPLEMENTATION_STATUS.md`、`docs/PARAMETER_IDS.md`、`SPEC.md` | 記録、パラメーターの一覧、信号の図 |

## 8. していないこと・残っていること

- コミット、push、`main` への統合はしていない（承認待ち）。
- 版は 0.1.2 のまま。リリース、署名、インストール、製品ページの更新はしていない。
- ユーザーガイドの LAYERS の画面画像（`site/assets/screens/sonoveil_layers_fm.png`）は古いままで、Preset Level のノブが写っていない。製品ページの画像なので、公開のときに `scripts/make_site_screens.sh` で作り直す。
- ほかの製品、Kit、Shared は変えていない。Factory の音色も変えていない。
- 一時的なビルドのフォルダーと作業ファイルは削除した。
- 作業の前からあった未追跡の `docs/FINAL_REVIEW_A.md` には触れていない。
