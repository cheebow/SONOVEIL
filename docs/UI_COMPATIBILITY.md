# 既存製品UI・実装の調査表（Phase 0）

調査日：2026-11-25。対象はローカルリポジトリのソースのみ（読み取り専用、変更なし）。
- POLYBRISK：`~/Dev/git/POLYBRISK` commit `886c51a2`（v0.1.0公開済、AGPL-3.0）
- FMLUME：`~/Dev/git/FMLUME` commit `d8359369`（v0.1.0公開済、AGPL-3.0）

**未検証**：両製品の実際の画面をホスト上で並べて目視比較はしていない。以下はソースコードの読み取りに基づく。UI_GUIDELINES §4 の「3製品で同じ操作が同じ意味を持つ」は、実機比較をするまで完了扱いにしない。

## 1. ビルド・基盤
| 項目 | POLYBRISK | FMLUME | SONOVEIL（採用） |
|---|---|---|---|
| JUCE | 9.0.6 / `654bdbc7`、FetchContent tarball | 9.0.6 / `654bdbc7`、git submodule | 9.0.6 / `654bdbc7`、FetchContent（D-001） |
| CMake最低 | 3.22 | 3.25 | 3.25 |
| C++ | 20 | 20 | 20 |
| 最低macOS | 12.0 | 12.0 | 13.0（SPEC §2、D-003） |
| 開発版ID | `POLYBRISK Dev` / `Pbrd` | `FMLUME Dev` / `Fmld` | `SONOVEIL Dev` / `Snvd`（D-004） |
| 製品版ID | `Pbrk` / `info.cheebow.polybrisk` | `Fmlu` / `info.cheebow.fmlume` | `Snvl` / `info.cheebow.sonoveil`（予約のみ・未確定） |
| メーカー | `Chbw` / CHEEBOW | 同左 | 同左 |
| DSP分離 | `polybrisk_dsp`（JUCE非依存） | `FMLUMECore`（JUCE非依存） | `sonoveil_core`（JUCE非依存） |
| テスト | JUCE UnitTest＋CTest | 自前フレームワーク＋CTest（dsp/unit/integration/stress） | JUCE UnitTest＋CTest（D-007） |
| 検証 | `scripts/validate.sh`（auval＋pluginval、strictness 5） | 同様（strictness 10） | 同様（既定5、10でも合格を確認） |

## 2. パラメータ・state
| 項目 | POLYBRISK | FMLUME | SONOVEIL |
|---|---|---|---|
| 定義 | `src/state/Parameters.*` の単一registry。140個すべてAPVTS | APVTSは少数（master/macro/fx）。パッチはinternal model（`Source/Core/Params.h` のint code＋`ParamDesc`） | `Source/Core/ParameterRegistry.*`（JUCE非依存のdescriptor）→APVTSを生成 |
| ID形式 | `osc.a.wave`（dotted camelCase） | `master.gainDb`、`macro.1`、`op1.level` | `master.outputGainDb`、`macro.sound.1`、`macro.fx.1` |
| ID固定の担保 | `docs/PARAMETER_IDS.md`＋テスト | コメントで恒久と明記 | `docs/PARAMETER_IDS.md`＋テスト（順序まで照合） |
| state形式 | XML `POLYBRISK_STATE stateVersion=1`、実値 | ValueTree `FMLUME_STATE version=1`＋preset JSON | XML `SONOVEIL_STATE stateVersion=1`、実値（D-006） |
| 不正state | 範囲外はclamp、未知・新しすぎる版は拒否 | 事前に全体を検証してから原子適用。拒否理由をUIに表示 | 両方の方針を統合：事前検証→原子適用。拒否理由をフッターに表示 |
| マクロ | 4個、"Macro N"、CC learn | 8個（`macro.1..8`、既定0.5）。共通テンプレート名 Brightness/Attack/Release/Character | 16個（Sound 8＋FX 8、SPEC §6）、既定50% |

## 3. UI
| 要素 | POLYBRISK | FMLUME | SONOVEIL（Phase 0） | 差分の扱い |
|---|---|---|---|---|
| Simpleのマクロ | 4個（MACROSパネル） | 8個：MACROS（1〜4、大）＋CHARACTER（5〜8）の2パネル | MACROS（1〜4）＋MORE MACROS（5〜8）＋FX（FXマクロ8）。常に表示（D-014） | SPEC §6・§11の「追加4個は展開式」とは異なる |
| 画面 | 1040×700（+鍵盤84）、0.7〜2x、縦横比固定 | 1200×800、960×660〜1920×1240 | 1200×800、1000×650〜2400×1600、縦横比自由 | SPECに従う。POLYBRISKとは異なる |
| Theme | `polybrisk::ui::LookAndFeel`、accent橙 `#ff6a3c` | `ui::LumeLookAndFeel`、accent cyan `#3CD6FF`＋violet | `ui::SeriesLookAndFeel`。FMLUMEの描画をコピーし、accentはトークン注入（ローズ `#EBA2B8`＋partner `#C9A6E6`、D-008） | 背景系 `#12131c`/`#1b1d2b`/`#262940`/`#34385a`/文字 `#e8e9f3`/`#9a9db8` は3製品で共通 |
| フォント | システム既定 11.5〜14 | システム既定 13〜13.5 | FMLUMEと同じ | — |
| Knob ドラッグ | 220 / Shift 1400 | 220 / Shift 1200 | 220 / Shift 1200（FMLUME準拠） | **差分あり**（Shift感度）。シリーズ統一は未決定（下記） |
| Knob 既定値復帰 | ダブルクリック | Alt-click＋右クリックメニュー | Alt-click＋右クリックメニュー（FMLUME準拠） | **差分あり**。ダブルクリックの意味が製品間で異なる |
| Knob 値入力 | 値ボックスを直接編集 | ダブルクリックまたは右クリック→「Type a value」 | FMLUME準拠 | — |
| Header | ロゴマーク＋文字ロゴ・`<` プリセット名（クリックでブラウザ）`>`・Save・SIMPLE/ADVANCED（連結）・OUTスライダー＋細いメーター＋LIMIT | POLYBRISKと同じ構成（`Source/UI/Common/Header.*` に「same header as POLYBRISK」とある） | FMLUMEのHeaderを踏襲。`<` `>` Saveとプリセット名は、プリセット未実装のため無効表示 | Browse・Fav・Settingsボタンは既存製品に無いので置かない（2026-11-25 ユーザー指摘で修正） |
| ロゴ | `assets/branding/logo-mark.png` 相当をコードで描画 | `drawLogoMark`（3本のサイン波） | 暫定マーク（3本の緩い曲線、D-013） | 正式なロゴは未作成 |
| DEVタグ | ロゴ横 | ロゴ横、橙で塗りつぶし | FMLUMEと同じ | — |
| 下部 | プリセット情報行（カテゴリ / タグ・説明） | プリセット情報行＋ヘルプ行「Ready. Hover over any control for help.」 | 情報行＋ヘルプ行（FMLUME準拠）。独立したステータスバー（CPU・Voice）は置かない | 初版にあったフッターは削除した（ユーザー指摘） |
| 鍵盤 | Standaloneのみ、88鍵＋BEND/MODホイール（高さ84） | 常に表示、88鍵＋ホイール | Standaloneのみ（POLYBRISK準拠） | FMLUMEとは異なる |
| ブラウザ | 検索・Favorites・カテゴリ/タグ・Save As | 全画面。検索・カテゴリ・お気に入り・タグ | 未実装（Phase 2） | — |
| 変調リング | なし（値は保持するがUIで使っていない） | なし | 未実装（Phase 4B） | 両製品に流用元がない。新規設計が必要 |
| キーボードフォーカス | テキスト欄以外はhostに返す（focus sink） | 同じ仕組み | SeriesSliderはフォーカスを取らない。focus sink機構は未移植 | Phase 1以降で移植する |

### 未決定の差分（ユーザー判断が必要）
1. **Knobのダブルクリック**：POLYBRISKでは既定値に戻る。FMLUMEでは値の入力になる。SONOVEILは暫定でFMLUMEに合わせた。シリーズで統一するなら、どちらかの既存製品の変更が必要になる（承認なしには変更しない）。
2. **Shift時の微調整感度**：1400と1200。

## 4. DSP再利用候補（Phase 1で検証してから使う）
| 候補 | 出典 | 判断材料 |
|---|---|---|
| PolyBLEP saw/pulse、PolyBLAMP triangle | POLYBRISK `src/synth/Oscillator.h` | 2x OS＋halfband（`Halfband.h`）。alias試験はPOLYBRISK側に既存 |
| TPT SVF 12/24、drive、key track | POLYBRISK `src/synth/Filters.*` | SPECが要求するLP/HP/BP/Notchのうち、Notchは無い |
| ADSR | POLYBRISK `src/synth/Envelopes.*` / FMLUME `EnvState` | SPECは1ms〜120s＋カーブ可変。範囲の確認が必要 |
| voice steal（release中の小音量を優先＋短いfade） | POLYBRISK `SynthEngine::findVoice`（2ms）/ FMLUME（5ms） | SPEC §4と同じ方針。上限はSONOVEILでは16/32/64 |
| PMオペレーター（radians、double位相、sine表、2サンプル平均のfeedback） | FMLUME `Source/DSP/FM/SynthEngine.*`、`DSP/Util/Tables.h` | 固定2〜4OPアルゴリズムで使う。自由結線（PatchCompiler）は持ち込まない |
| 1/2/4x OS（Quality）、DC blocker | FMLUME `DspUtil.h` | FMの品質モード（SPEC §4）に使える |
| lock-freeのパッチmailbox | FMLUME | 構造変更をブロック境界で交換する（SPEC §2）用途 |
| 制御レート32サンプル、絶対位置に整列 | 両製品 | SPECの暫定値は16サンプル。差分として検証する |
