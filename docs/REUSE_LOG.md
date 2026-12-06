# 既存コードの再利用記録

方針（2026-11-25 ユーザー承認）：POLYBRISK・FMLUMEのコードは著作権者（CHEEBOW）本人のものなので、出典を記録したうえでコピーしてよい。SONOVEILは当面AGPL-3.0として扱う（公開形態が決まった時点で再ライセンスを検討）。既存リポジトリは変更しない。

| SONOVEILのファイル | 出典 | commit | 変更点 |
|---|---|---|---|
| `Source/UI/Common/Theme.{h,cpp}` | FMLUME `Source/UI/Common/Theme.{h,cpp}` | d8359369 | ロゴ描画を削除。accentを `ThemeTokens` で注入。`LumeLookAndFeel` を `SeriesLookAndFeel` に改名。panelの描画もトークンを受け取る |
| `Source/UI/Common/Widgets.{h,cpp}`（SeriesSlider / Knob / HostKnob / layoutKnobRow / styleLabel） | FMLUME `Source/UI/Common/Widgets.{h,cpp}` | d8359369 | Ctx・ModelKnob・PerformanceWheel・focus系は持ち込まない。HostKnobはAPVTSを直接受け取る。値の文字列入力を追加 |
| `Source/UI/Common/Header.{h,cpp}` | FMLUME `Source/UI/Common/Header.{h,cpp}` | d8359369 | Ctx・プリセット関連の動作を外し、APVTSとThemeTokensを受け取る形に。プリセット系の操作は無効表示。DEVタグの位置を文字幅から計算 |
| `Source/UI/Common/Widgets.cpp`（PerformanceWheel） | FMLUME `Source/UI/Common/Widgets.cpp` | d8359369 | 色をトークンから取る。MIDIからの表示値の反映（setDisplayValue）は音源実装まで持ち込まない |
| `Source/PluginEditor.*`（レイアウト、鍵盤の帯、ヘルプ行） | FMLUME `Source/Plugin/PluginEditor.cpp`、POLYBRISK `src/PluginEditor.cpp` | d8359369 / 886c51a2 | 鍵盤はPOLYBRISKと同じくStandaloneのみ。ノートはロックフリーのFIFOでプロセッサーへ送る |
| `scripts/validate.sh` | FMLUME `scripts/validate.sh` | d8359369 | ログをファイルに出す。構成名を引数に取る。strictnessの既定を5に |
| `CMakeLists.txt`（JUCE FetchContentの部分） | POLYBRISK `CMakeLists.txt` | 886c51a2 | 名前とIDを置き換え |
| `LICENSE` | POLYBRISK `LICENSE`（AGPL-3.0本文） | 886c51a2 | なし |

| `Source/DSP/Voice/Oscillator.h` | POLYBRISK `src/synth/Oscillator.h`（PolyBLEP saw/pulse、PolyBLAMP triangle） | 886c51a2 | 名前空間と波形enumを削除 |
| `Source/DSP/Voice/Envelope.{h,cpp}` | POLYBRISK `src/synth/Envelopes.{h,cpp}` | 886c51a2 | 名前空間のみ |
| `Source/DSP/Voice/Filter.{h,cpp}` | POLYBRISK `src/synth/Filters.{h,cpp}`（TPT SVF 2段） | 886c51a2 | Notch 12/24を追加（low + highのタップ）。SONOVEILではClean固定で使う |
| `Source/DSP/Voice/Halfband.h` | POLYBRISK `src/synth/Halfband.h` | 886c51a2 | 名前空間のみ |
| `Source/DSP/FX/{Chorus,Reverb,Imager}.h`、`FxDspParams.h`（Phase 4Aで `FX/Proto/` から移動） | POLYBRISK `src/fx/{Chorus,Reverb,Imager,FxParams}.h` | 886c51a2 | 試作FXとして使った（D-016）。Phase 4AのReverb / Chorus / Ensemble / Stereo Imagerのユニットが使う。ReverbにDiffusion・Mod Rate・Mod Depthを追加した（既定値では元と同じ） |
| `Source/DSP/Engine.cpp`（PM演算、サイン表、帰還の扱い、DCブロッカー） | FMLUME `Source/DSP/FM/SynthEngine.cpp`、`Source/DSP/Util/Tables.h` | d8359369 | コードは書き直し、アルゴリズムを踏襲：radian単位のindex、4096点サイン表＋線形補間、直前2サンプル平均の自己帰還、5 HzのDCブロッカー。自由結線は持ち込まず、固定の5アルゴリズムにした |
| `Source/DSP/Engine.cpp`（ボイススティールの方針） | POLYBRISK `SynthEngine::findVoice`、FMLUME（5 msフェード） | — | 方針のみ踏襲：リリース中で小音量のボイスを優先し、5 msでフェードする |
| `Source/UI/FxPage.cpp`（チェーンの行の描画、クリックで選択、ドラッグで並べ替え） | FMLUME `Source/UI/Advanced/FxTab.cpp` | d835936 | 操作の流儀を揃えるため（UI_GUIDELINES「FX：同じチェーン編集操作」）。バス選択、スロットのタイプ、右クリックのメニューはSONOVEILで追加 |
| `Source/DSP/FX/FxUnits.h`（Delay、EQ、Compressor、Limiter） | なし（新規） | — | FMLUME `Source/DSP/FX/FxProcessors.h` の構成（stereo、prepare後は確保なし、パラメータは物理単位）を参考にした。コードは書き直し |
| `scripts/package.sh`（Universalビルド、署名、部品ごとのpkg、インストーラー、公証） | POLYBRISK `scripts/package.sh` | 886c51a | 名前・ターゲット・CMakeのオプションだけを置き換えた（Phase 7-8）。FMLUMEも同じ構成 |
| `Source/UI/LayerGraphs.{h,cpp}`（エンベロープのグラフ、波形表示、アルゴリズム図） | FMLUME `Source/UI/Advanced/OperatorGraphs.cpp`、`AlgoDiagram.cpp` | d835936 | 見た目と操作の流儀を踏襲：エンベロープの段の幅の決め方（正規化した時間）、A / D・S / Rの3つの点のドラッグ、塗りのグラデーション、キャリアとモジュレーターの色分け。コードはSONOVEILのAPVTSに合わせて書き直した。アタックのカーブの点、Wavetable / Noise / Additive / FM出力の表示、フィルターの特性カーブはSONOVEILで追加（Phase 7のUI） |
| `Source/UI/Common/*`（段階 6E-1、D-079） | CheebowAudioKit SDK 0.5.0 の共通 UI（`CheebowAudioKit::juce_ui`。Kit は、このフォルダーから取り出した部品を 6D で整えた） | Kit `0f08386` | 自前の Theme・LookAndFeel・Widgets・Header・PerformanceWheel を Kit の部品に置き換え、SONOVEIL のものだけを残した（トークンとロゴ、モジュレーションのリング、HostKnob、値の文字列、ヘッダーの設定）。ダイアログ・メニュー・キーボードフォーカスも Kit のもの |
| `Source/Core/ValueText.cpp` の数値の部分（段階 6F-5、D-080） | CheebowAudioKit SDK 0.8.0 の `StrictNumberText`（`cheebow::audio::strict`。Kit は SONOVEIL を含む 4 製品の実装から作った） | Kit `f9443ec` | `numberPrefix`・`isDecimalNumber`・`parseDecimalNumber` を `strict` の `LongExponent::readAsWritten` で呼ぶだけにした。意味の層は製品のまま |
