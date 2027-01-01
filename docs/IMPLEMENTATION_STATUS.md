# 実装状況

凡例：✅ 自動で検証済み ／ 🟡 実装したが未検証 ／ ⬜ 未実装 ／ 👂 人による試聴・目視が必要

## Windows への移植（2027-01-02、D-107・D-108。`main` へ統合した。公開していない）

- Windows 11 x64、MSVC、VST3。公開している版は macOS 版の 0.2.1 のままで、製品の版も変えていない。
- ✅ 自動で確かめたもの（Windows）: 製品のテスト、音の回帰（macOS の基準と、同じ許容差で）、pluginval、PluginLab、macOS で作った状態とプリセットの復元。
- ✅ 自動で確かめたもの（macOS、arm64）: 製品のテスト、音の回帰、pluginval、PluginLab、Windows で作った状態とプリセットの復元。公開版 0.2.1 と、音・状態・パラメーターが一致した。
- OS の間の音はビット一致しない。主な原因（積和演算の丸め）、実測値、受け入れる基準は D-108。
- 👂 未確認: 差が大きいと見積もった音色 012・064・003 の、OS の間の直接の比較と耳での確認。Windows の DAW での動作。
- ⬜ Windows のインストーラーと配布物は作っていない。Windows の Standalone の扱いは未決定。

## 現在の状態（2026-12-29）: 0.2.1 を正式公開した（D-106）

- **公開している版: 0.2.1**（タグ `v0.2.1` = `69d60af`、2026-12-29。リリースノートは GitHub の Release）。その前は 0.2.0（2026-12-15）。
- **検証済み**: 製品のテスト、pluginval 強さ 10、auval、PluginLab、署名・公証したインストーラーのインストール後の照合。CI は成功。
- **DAW の確認**: Cubase 16.0.5（VST3）で、画面の操作と表示で確かめた（プロジェクトの複製の復元、再生中の Rate の変更で出力のメーターが続くこと）。**音は耳で確かめていない。** Logic Pro と Intel Mac の実機は未確認。
- **公開の後**: 公式サイト（製品ページ、ユーザーガイド、`versions.json`）を 0.2.1 に更新した。外部バックアップは完了。

## 0.2.1 の準備（2026-12-29、D-104。枝 `release/0.2.1`。同じ日に `main` へ統合して公開した）

- 0.2.1 は不具合の修正だけの版: アルペジエーターの Rate の変更（D-103）、MIDI と外部サイドチェーンの 3 つの修正（D-100〜D-102）。`CMakeLists.txt` の版を 0.2.1 にした。
- インストーラーに、インストールの前の検査を足した（D-105）: 入れ先に SONOVEIL でないものがあれば、何も変えずに止まる。
- 公開している版は 0.2.0 のまま。リリース候補の検証の結果は、公開のときにここへ書く。

## 現在の状態（2026-12-15）: 0.2.0 を正式公開した

- **公開している版: 0.2.0**（タグ `v0.2.0`、2026-12-15。リリースノートは GitHub の Release）。その前は 0.1.2（2026-12-08）。
- 0.2.0 の内容は、この文書の末尾の節（Preset Level、OUT をプリセットから切り離す、モジュレーションの操作と見え方、ソースの側の一覧、Factory の音色 16）で、どれも `main` に統合済みで、公開した版に入っている。Factory は 144 音色と Init。節の見出しの「枝 `feature/…`」は、その作業をした時点の記録。
- 共通基盤は CheebowAudioKit-Shared 0.15.0（公開済み）に固定。
- 確認した範囲: 自動検証（製品のテスト、pluginval、PluginLab、auval）、署名・公証したインストーラーのインストール後の確認、Cubase での動作。Logic Pro と Intel Mac の実機は、0.2.0 では未確認（Intel 向けのコードは Rosetta 2 でテスト）。0.2.0 で保存したものを 0.1.2 以前で開く動作は確かめていない。
- 公開の後（2026-12-15）: ユーザーガイド・README・第三者ライセンスの文書を更新した。文書と画像だけの変更では CI のビルドを実行しないようにした。
- 次の版を出すときは、`licenses/ADDITIONAL_THIRD_PARTY_NOTICES.txt`（版に結び付いた文書）をその版のものに置き換える。
- 下の Phase 0〜7 の表は、0.1.x までの開発の記録。

## Phase 0：調査・基盤（2026-11-25、レビュー待ち）

### タスクと受入条件
| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 0-1 | POLYBRISK・FMLUMEの調査 | 共通点と差分を、パス付きで `docs/UI_COMPATIBILITY.md` に記録 | ✅（ソースの読み取りのみ。実画面の比較は未実施） |
| 0-2 | 依存とライセンス | JUCEの版を固定。ライセンスと再利用方針を記録 | ✅ D-001/D-002、`THIRD_PARTY_NOTICES.md`、`docs/REUSE_LOG.md` |
| 0-3 | CMake／JUCEのプラグインシェル | AU・VST3・Standaloneがビルドできる（Debug/Release） | ✅ |
| 0-4 | ホストでの認識 | auval・pluginvalに合格。Cubaseで読み込める | ✅ auval、✅ pluginval strictness 10（VST3/AU、Debug）、✅ strictness 5（Release）、✅ Cubase（7-7で12項目）、✅ Logic（7-7でL1・L3・L5） |
| 0-5 | パラメータdescriptor | 安定ID、範囲、単位、既定値、平滑化、変調可否、automatable、versionHint。APVTSを自動生成 | ✅ |
| 0-6 | state管理 | 往復で一致。不正stateは拒否して旧stateを保持。未知IDは無視、欠損は既定値、範囲外はclamp | ✅ |
| 0-7 | テスト基盤 | CTestで実行でき、すべて合格 | ✅ 7690 checks / 0 failures |
| 0-8 | 最小エディタと共通部品 | 1200×800／最小1000×650。画面構成はFMLUME/POLYBRISKに合わせる（D-014）。Header・Knob・Theme（トークン）・Standalone用の鍵盤。未実装部分を明示 | ✅ スナップショットで目視（`--snapshot`。Standalone版も出力）。👂 実機での操作感は未確認 |

### ビルド・試験コマンド
```sh
scripts/build.sh debug            # = cmake --preset debug && cmake --build --preset debug
scripts/test.sh debug             # = ctest --preset debug
scripts/validate.sh Debug         # auval + pluginval（PLUGINVAL_STRICTNESS=10 も可）
build/Debug/sonoveil_tests_artefacts/Debug/sonoveil_tests --snapshot build/snapshots   # UIのPNG
```
環境：macOS 26.7.3（arm64）、Xcode 27.2、CMake 4.4.5、Unix Makefiles。

### 試験結果（2026-11-25）
- `ctest --preset debug`／`release`：1/1合格（`sonoveil_tests` 7690 checks、0 failures）。
  - registry：検証、ID一覧がdocsと一致、正規化の往復、JUCE `NormalisableRange` との一致、clamp、非有限値。
  - state：ランダム値の往復×20、既定値の往復、拒否ケース9種（新しすぎる版、版0、版なし、異なるroot、NaN、数値でない値、重複ID、ゴミのバイト列、空データ）で旧stateが保たれること、許容ケース（未知ID・欠損・範囲外）。
  - processor：バス構成、44.1〜192kHz×ブロック長1〜4096での無音・有限値（入力にゴミやNaNがあっても）、エディタのSimple/Advanced切替とリサイズでstateが変わらないこと。
- `auval -v aumu Snvd Chbw`：AU VALIDATION SUCCEEDED（Debug・Release）。
- pluginval：strictness 10でVST3・AUとも合格（Debug）。strictness 5で合格（Release）。
- Standalone：起動し、6秒間クラッシュせずに動作することを確認（ウィンドウの目視はしていない）。

### 2026-11-25 修正（ユーザー指摘）
画面デザインをFMLUME/POLYBRISKに合わせた（D-014）。独立したフッター（CPU・Voice）と、Browse・Fav・Settingsボタンを削除。ヘッダーにOUTスライダーとメーターを追加。Standaloneに鍵盤とBEND/MODを追加。出力ゲインの範囲をシリーズに合わせた（D-015）。

### 未検証・残課題
- 🟡 **Cubase（VST3）での認識、プロジェクトの保存→再開による state 往復**（SPEC §15のホスト認識条件）。ユーザーによる確認をお願いしたい。
- 🟡 Logic（AU）での読み込み。
- 🟡 サイドチェーン入力（D-010）がCubaseでどう表示されるか。
- ⬜ 実画面でのPOLYBRISK・FMLUMEとの比較。Knob操作の差分の統一は判断待ち（`docs/UI_COMPATIBILITY.md` §3）。
- ⬜ focus sink機構の移植（キーボードショートカットをホストに渡す仕組み）。現状は、Knobがフォーカスを取らないことだけで対応している。
- ⬜ 安全リミッター（現状は±4.0のハードシーリングのみ、D-011）。
- ⬜ 製品版IDの外部衝突調査と確定（D-004）。
- ⬜ ロゴ。現状は文字のみ。

### Phase 0で実装していないもの（ダミーなし）
音源、プリセット、ブラウザ、マクロ割当、変調、FX、Space。Advancedの各タブは実装予定のPhaseを表示する。`<` `>` Saveは無効にし、情報行で「音源なし・マクロ割当なし」と明示している。Standaloneの画面鍵盤とホイールの入力は、ロックフリーのキューでプロセッサーまで届くが、音源が無いので捨てている。マクロの16パラメータは実在し、保存とオートメーションはできるが、まだ何にも割り当てられていない。

### 変更ファイル（すべて新規）
`CMakeLists.txt`, `CMakePresets.json`, `.gitignore`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `README.md`,
`Source/Core/{ParameterDescriptor.h, ParameterRegistry.*, StateValidation.*}`, `Source/Plugin/StateIO.*`,
`Source/PluginProcessor.*`, `Source/PluginEditor.*`, `Source/UI/Common/{Theme,Widgets,Header}.*`, `Source/UI/Pages.*`,
`Tests/{TestMain,ParameterRegistryTests,StateTests,ProcessorTests}.cpp`, `scripts/{build,test,validate}.sh`,
`docs/{IMPLEMENTATION_STATUS,UI_COMPATIBILITY,DECISIONS,REUSE_LOG,PARAMETER_IDS,ARCHITECTURE}.md`

## Phase 1前半：VA/FMの音質ゲート（2026-11-25、**聴感ゲート通過**）

SPEC §18の聴感ゲート：2026-11-25にユーザーが6音色を試聴し、通過した。楽曲内での試聴（PRESET_DESIGN §6）は残っている。

### タスクと受入条件
| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 1-1 | パラメータ（レイヤーA/B：共通、VA、FM、試作FX） | 安定ID。方式ごとのID群（`layer.x.va.*` / `layer.x.fm.*`）。表は `docs/PARAMETER_IDS.md` | ✅ 177個 |
| 1-2 | ボイス | 16/32/64音（初期32）、ノートIDを共有、サンプル単位のオフセット、同音再打鍵、サステインペダル、ピッチベンド、All Notes Off / All Sound Off、スティール（リリース中・小音量を優先、5 msフェード） | ✅ 自動試験済み |
| 1-3 | VAレイヤー | 2オシレーター（Sine/Tri/Saw/Pulse、PolyBLEP）、PW、mix、ユニゾン最大8、デチューン、ステレオ拡がり、ドリフト | ✅ 周波数試験済み。👂 未試聴 |
| 1-4 | FM/PMレイヤー | 4オペレーター、固定5アルゴリズム、ratio 0.125〜16、index 0〜8 rad、オペレーターごとのADSR、自己帰還、ユニゾン | ✅ スペクトル試験済み（index 0で純音、index 2で倍音）。👂 未試聴 |
| 1-5 | フィルター・エンベロープ | LP/HP 12/24、BP、Notch 12/24、resonance、drive、キートラック、フィルターエンベロープ。AMPとFilterのADSRは1 ms〜120 s | ✅（カーブ可変は未実装、D-021） |
| 1-6 | ミキサーとFXの試作 | レイヤーのlevel / pan / width（M/S）、Ensemble、Hall、Imager | ✅ 試作（D-016） |
| 1-7 | 安全性 | 非有限値・極端な設定・ブロック長1〜4096・44.1〜192 kHz。ホストのブロック長によらず出力が同じ | ✅ |
| 1-8 | 試聴用6パッチ | Cold/Airy、Warm/Soft、Clear/Sparkling、Bittersweet、Thin/Intimate、Wide/Open | ✅ 自動検証は合格。👂 ユーザーが試聴し、Morning Dew・Paper Moon・Distant Memory・Open Horizonを改訂したうえで6音色すべて「問題なし」（2026-11-25、`docs/PRESET_REVIEW.md`）。楽曲内での試聴は未実施 |
| 1-9 | WAV書き出し | 固定の和音フィクスチャ（PRESET_DESIGN §6）、wetとdry、計測のまとめ | ✅ `sonoveil_render` |
| 1-10 | プリセットの切り替え | ヘッダーの `<` `>`、名前メニュー、ホストのprogram、stateにプリセット名を保存 | ✅ |

### 未実装（Phase 1後半以降）
- スロットC/D、Wavetable・Noise・Additive。LFOとMod Graphの基盤。ADSRのカーブ。FMの品質モード。
- Advancedの音色エディタ。音色の編集は今のところJSONのみ。
- マクロの割当。性能の計測（M1 Max基準、SPEC §14）。
- Chord SmoothingはPhase 6。

### ビルド・試験
```sh
scripts/test.sh debug                                    # ユニットテスト
cmake --build --preset release --target sonoveil_render
build/Release/sonoveil_render_artefacts/Release/sonoveil_render renders   # WAVとrenders/summary.md
PLUGINVAL_STRICTNESS=10 scripts/validate.sh Debug
```
結果（2026-11-25）：
- テスト：79,888 checks、0 failures。
- auval：合格。pluginval strictness 10：VST3・AUとも合格。
- レンダー：7プリセット×7フィクスチャ×wet/dry。Release版で約70秒、およそ22倍速（単一スレッド。性能の正式な測定ではない）。

### 計測からわかって直したこと
- ピークが過大だった（+5〜+11 dBFS）→ ボイスのヘッドルームを−12 dBに（D-017）。
- FMの1:1比によるDC（−0.048）→ レイヤーにDCブロッカーを追加（D-017）。
- ホストのブロック長によって出力が変わっていた（レイヤーミキサーのスムージング）→ サンプル単位の一次平滑化に変更。

## Phase 1後半（2026-11-25、実装完了・音色は候補のまま保留）

| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 1-11 | スロットC/D | 4スロット。各スロットで方式を選べる（初期配置 A=VA / B=FM / C=WT / D=Noise）。A/Bだけを使う軽いパッチを標準にする | ✅ 方式はノートオンの時点で固定（切り替えても発音中の音は途切れない）。使っていない方式の値は保持 |
| 1-12 | Wavetable | 自作の内蔵テーブル（帯域制限ミップマップ、フレーム補間）、position、補間、warp、ユニゾン、デチューン | ✅ 音程とエイリアスの試験済み（D-022） |
| 1-13 | Noise | white/pink/brown、color、resonance、ステレオの相関を外す処理、ゆっくりした音量変化 | ✅ 相関の試験済み（D-023） |
| 1-14 | Additive | 16〜32 partials、tilt、odd/even、inharmonicity、octave mix。Nyquistを超えるpartialは除外 | ✅ 音程とエイリアスの試験済み（D-024） |
| 1-15 | エンベロープのカーブ | AMP・FilterのAttackカーブを可変にする（D-021の残り） | ✅ 2次式のカーブ。再打鍵では今の値から続く。試験済み |
| 1-16 | LFO / Mod Graphの基盤 | Global LFO、ルート（source / destination / amount / via）、正規化した値の上での加算、基底値を書き換えない、循環の拒否 | ✅ LFO 2個（テンポ同期あり）、ソースはマクロ16・ホイール・アフタータッチ、最大128ルート、seqlockで受け渡し（D-025）。Polyのソースとルート編集UIはPhase 4B |
| 1-17 | LAYERSエディタ | 4スロットの方式選択と各方式の編集を、実在するパラメータに接続する | ✅ LAYERS / MODULATION（LFO＋ルート一覧）/ FX（試作FX）。👂 実機での操作感は未確認 |
| 1-18 | 20音色 | 試聴用の追加音色（候補）→ ユーザーの試聴 | 🟡 14音色を追加し、うち7音色を1-23で作り替えた。ユーザーの評価は「だいたい良い」。個別の試聴は保留し、楽曲内での試聴時に少数ずつ行う |
| 1-20 | レイヤー別アルペジエーター（D-028） | 指定したレイヤーだけが押鍵中の和音を分散して弾く。Up / Down / Up-Down / Random / As Played / Chord、刻み、オクターブ、ゲート長、スウィング、テンポ同期 | ✅ 試験済み（音の順番、ゲートの間隔、持続レイヤーへの非干渉、ブロック長によらない出力）。画面はLAYERSのRHYTHM |
| 1-21 | レイヤー別リズムゲート（D-028） | 16ステップのパターン（編集可）でレイヤーの音量を刻む。刻み、長さ、深さ、スムージング、テンポ同期 | ✅ 試験済み。画面はLAYERSのRHYTHM（16ステップのグリッド） |
| 1-22 | ステップシーケンサー（変調ソース、D-028） | 16ステップ、bipolar、グライド、テンポ同期。Mod Graphのソース `seq1` | ✅ 試験済み。画面はMODULATION（バーで描く） |
| 1-23 | 動きのある音色 | 似ている7音色を、アルペジオ・ゲート・ステップを使った音色に作り替える | 🟡 4回の試聴と調整の結果、「だいたい良い」。方針は「パッドが主役、動きはうっすら」（アルペジオのレイヤーはパッドより約3 dB下、ゲートは上の層だけにかける） |
| 1-19 | 性能の計測 | SPEC §14の基準パッチで、Releaseの計測値を記録する | ✅ p99 42%（目標 < 50%、D-027）。ホスト上の計測と、FX 8個の基準は未実施 |

## Phase 2：ブラウザ、タグ、Sound Family、マクロ、XY（2026-11-25 着手）

SPEC §15の完了条件：タグの組み合わせ検索、Familyの検索と切り替え、マクロ値がDAWで再現されること、独立したstateの保存。

| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 2-1 | プリセット基盤 | ユーザープリセットの保存（Application Support、atomic rename、全パラメータを保存して自己完結）、お気に入り、Familyのメタデータ（familyId / familyName / variantRole）、マクロ名・XY軸名、プリセット読み込みのUndo / Redo、stateにメタデータを保存 | ✅ 試験済み（保存・再読込・上書き・削除・tmpが残らないこと、お気に入りの永続化、完全な復元、Undo / Redo、メタデータのstate往復） |
| 2-2 | 変調ルートのカーブ | SPEC §9.1のCurve（linear / exp / log / S）。マクロの割当はルート（source = マクロ）で表す | ✅ 試験済み（形、state往復、JSON往復） |
| 2-3 | ブラウザ | 名前検索、重み付きタグ（閾値60）のAND / OR / 除外、お気に入り、Factory / User、Family表示と前後移動、適合度順の並び、完全一致がない場合は近似候補と明示、似た音色の検索（属性ベクトルの距離、欠損は区別）、クリックで試聴、Revert | ✅ 検索は試験済み（D-029）。画面はFMLUMEのブラウザを踏襲し、タグの編集・Import / Exportも付けた。👂 実機での操作は未確認 |
| 2-4 | マクロ編集（MACROS） | 名称、割当（ターゲット、深さ、カーブ、極性）の追加・削除。Simpleページにプリセットのマクロ名を表示 | ✅ MACROSタブ：ソース（マクロ・XY・LFO・シーケンサー・ホイール・アフタータッチ）ごとに割当を編集。循環はエラー表示して元の割当を保つ。👂 実機での操作は未確認 |
| 2-5 | XYパッド | 2個（4軸、安定ID、オートメーション可）、変調ソース、軸名、Simpleページで操作 | ✅ `xy.1.x` 〜 `xy.2.y`。変調ソースとしての効きと、循環の拒否を試験済み |
| 2-6 | 独立プリセット | Sound-only / Motion を別に保存・読み込み（SPEC §12） | ✅ 持ち分だけが変わることを試験済み（D-030）。Space / FXはPhase 3 / 4A |
| 2-7 | Presence / Sparkle | ファクトリー音色にPRESET_DESIGN §4の割当を入れる | ✅ 全音色にSoundマクロ8個（両極性で50%が中立）を割り当て、FXマクロ4個を試作FXに割り当てた（`scripts/assign_factory_macros.py`）。50%で音が変わらないこと、Presenceを上げると前に出ることを試験済み。FXマクロのShimmer / Texture / Warmth / EchoはPhase 4Aまで割当なし。👂 効き具合は未試聴 |
| 2-8 | 40音色とFamily | Familyを含む40音色（候補）。試聴は少数ずつ | 🟡 7つのFamily（Soft / Bloom / Open / Tender）で20音色を追加し、Initを除いて40音色にした（`scripts/make_families.py`）。自動検証は合格。1回目の試聴で違いが小さすぎたため、変化幅を2段階で拡大し、音量合わせ（`scripts/calibrate_family_levels.py`）を追加した。👂 Frozen Glass / Warm Linen Familyは試聴済み（2026-11-26）。残り5 Familyは試聴待ちだった。<br>**2026-11-27：ユーザー指示で派生20音色を削除（D-055）**。工場プリセットはバリエーションを持たず、別々の即戦力の音色をそろえる方針に変更。代わりの音色はPhase 7で作る |

## Phase 3：Space Designer（2026-11-26、実装完了。Spaceプリセットは候補）

SPEC §15の完了条件：
- unity時の周波数特性
- モノラル
- 幅と奥行き
- 相関の計測

| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 3-1 | パラメータ | レイヤー別のDepth / Elevation / Diffusion。全体のPan / Width / Depth / Elevation / Diffusion / Size / Motion / Low Mono、クロスオーバー3つ、帯域ごとのWidth / Gain / Mono / Solo。安定ID、既定値は中立 | ✅ 39個を追加し、合計541個。Phase 2までのIDと並び順は変えていない。`docs/PARAMETER_IDS.md` を更新 |
| 3-2 | M/Sと4帯域イメージャー | 位相を揃えたクロスオーバーで、中立時の周波数特性が平坦。順序の制約、幅の積の上限 | ✅ LR4とAll-pass補償。44.1 k〜192 kHz、クロスオーバー3組で和の偏差 < 0.01 dB。順序が逆の指定は並べ直す。Width×帯域Widthは200%で頭打ち（試験済み） |
| 3-3 | モノラル互換 | Width、Diffusion、Low Mono、帯域Monoはモノラル合成を変えない | ✅ L+Rの差は1e-4未満（試験済み）。Width 0は完全なモノラル |
| 3-4 | Depth / Elevation | 中立で透明。音量の変化を抑える | ✅ 中立：振幅平坦、クロストークなし。音量：ピンクノイズでElevationは±1 dB以内、GlobalのDepthは±1.5 dB以内（D-032）。レイヤーのDepthはHall Mix 0でも残響が付く（試験済み） |
| 3-5 | Diffusion、Motion、Size | 過剰な逆相を作らない | ✅ DiffusionはSideにだけ足す（D-031）。Motionは幅と位置をゆっくり揺らす。Sizeは初期反射の間隔を変える |
| 3-6 | メーター | 相関、L/Rピーク、ベクトルスコープ。非RT側へ間引いて渡す。モノ互換の警告（保証ではないと明記） | ✅ 相関（+1 / −1 / 無相関 / 無音）とメーターの受け渡しを試験済み。相関が1秒以上マイナスなら警告を出す。MONO試聴ボタンあり |
| 3-7 | SPACEタブ、Simpleからの選択 | 全操作が実パラメータにつながっている。3D表示はしない | ✅ Global、4帯域、帯域表示（クロスオーバーをドラッグできる）、レイヤーA〜D、メーター。Simpleの情報行の右にSpaceの選択を置いた。👂 実機での操作は未確認 |
| 3-8 | Spaceプリセット | 10個（Intimate〜Mix Ready）。音色・Motion・FXを変えずに読み込める。Undoで戻せる。stateに名前が残る | ✅ 試験済み（持ち分、Undo、state往復、不正な中身の拒否）。ユーザーの保存（Save as：Space）もできる。👂 10個とも試聴済み（Frozen Glassで確認）。相関の調整はD-034。試聴1回目で「IntimateとSpaceなしの差が分かりにくい」とされたため、Intimateを Width 55・Depth −90 に強め、Depthの手前側の明るさを +1.5 → +3 dB（補正 −1 dB）にした。作り直し後の試聴でIntimate・Wide・DeepはOK（2026-11-26）。2組目のFloating / Grounded / Cloudは「違いが分からない」とされたので、強めた（D-035）。再試聴でもCloudは違いが分からないとされたので、Motionの周期を速め、Cloudを強めた（D-036）。2組目（Floating / Grounded / Cloud）は再試聴でOK（2026-11-26）。3組目（Horizon / Surrounding / Dreamscape / Mix Ready）は `renders/_review/03_Space_presets_3/` で試聴待ち。試聴前に、差が0.5 dB程度しかなかったHorizon（width 125・depth 60・size 85）とMix Readyを強めた。試聴で「あまり違いがわからない」とされたので、4つとも強めて再試聴待ち。Horizonはdepth 85・elevation 45・size 100・width 110。Surroundingはmotion 80・width 135。Dreamscapeはelevation 85・diffusion 75・motion 75・depth 70。Mix Readyは150 Hz以下 −4 dB、150〜500 Hz −5 dB、4 kHz以上 −4 dB、depth −35・width 90（音量は約−3 dB）。相関は0.15以上。再試聴でOK。**10個すべて試聴済み（status: listened、2026-11-26）** |
| 3-9 | 性能・検証 | p99 < 50%、auval、pluginval | ✅ p99 45.5%（D-033）。auval PASS、pluginval strictness 10 PASS（VST3 / AU） |

### 試験結果（2026-11-26）
- `sonoveil_tests`：すべて合格。Spaceの試験は8項目（`Tests/SpaceTests.cpp`）、Spaceプリセットの試験は1項目。
- ブロック長によらず出力が同じこと：Space単体（パラメータの平滑化を含む）、およびSpaceを有効にしたエンジン全体で確認した。

### 未検証・残課題
- 👂 Spaceプリセットの試聴（少数ずつ）。1回目は `renders/_review/03_Space_presets_1/`（Frozen Glassに、なし / Intimate / Wide / Deep）。
- Cubaseでの操作、オートメーション、プロジェクトの保存と再開。
- 試作のImager（FXタブ）とSpaceのWidthが重なっている。Phase 4AのFXシステムで整理する。
- SPEC §7の「メーターの非RTへの間引き転送」は実装した。ベクトルスコープは自動スケールで、形だけを示す（レベルは示さない）。

### 変更ファイル
- 新規：
  - `Source/DSP/Space/SpaceDsp.h`、`SpaceDesigner.h`、`StereoMeter.h`
  - `Source/UI/SpacePage.{h,cpp}`
  - `Tests/SpaceTests.cpp`
  - `Resources/Presets/Space/*.json`
  - `scripts/make_space_presets.py`
- 変更：
  - Engine、EngineParams、ParameterRegistry、PluginProcessor、StateIO
  - PresetLibrary（Kind::space、`factoryOf`）、Browser、Pages、PluginEditor
  - Tools/Bench、Tests/PresetTests、Tests/TestMain（SPACEのスナップショット）
  - CMakeLists.txt、docs

## Phase 4A：FXシステム（2026-11-26、実装完了。移行後の音は試聴で問題なし）

SPEC §15の完了条件：
- 順序変更
- tail
- 並列補償
- バイパスとstate復元

| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 4A-1 | FXタイプのレジストリ（Core、JUCE非依存） | タイプIDは安定した文字列。選択肢の並びは末尾にだけ追加する。タイプごとのパラメータ記述子（名前、範囲、単位、既定値、skew）とレイテンシ | ✅ `Core/FxTypes`。Off＋12タイプ（Hall / Room / Plate、Stereo / Ping Pong Delay、Chorus / Ensemble、Parametric / Tilt EQ、Compressor / Limiter、Stereo Imager）（D-037） |
| 4A-2 | 32スロットのパラメータ | レイヤーA〜D×4、Send A/B×4、Master×8。スロットごとにType / On / Mix / In / Out / P1〜P8。バスごとにOrder / Bypass。レイヤーからのセンドA/B、リターン、Bypass All、Spillover。安定ID | ✅ 442個を追加し、合計973個。`docs/PARAMETER_IDS.md` を更新。P1〜P8は、ホスト上でタイプの単位付きで表示する |
| 4A-3 | FXの処理 | 確保・ロックなし。NaN / 発散なし。ブロック長によらず出力が同じ | ✅ 全タイプを、既定値・最大・最小の3通りで試験済み（有限、上限内、ブロック長1 / 512 / ランダムで差 < 1e-5） |
| 4A-4 | バス、センド、順序変更 | センドはポストフェーダー、100% wet、相互フィードバックなし。順序変更とタイプ変更は短いクロスフェードでクリックが出ない | ✅ 試験済み（順序で結果が変わる、切り替え時の段差が信号自身の段差の1.5倍以内、Send Bの効果とリターン−60 dBで無音）。タイプの差し替えは非RTで作ったユニットを渡す（D-040） |
| 4A-5 | tail、バイパス、休止 | Spilloverを選べる。tailの長さをホストに報告する。空スロットと無音時は処理を止める | ✅ Spilloverあり：オフにしたHallが鳴り続ける。なし：20 ms以内に止まる。バイパス・バス・Bypass Allは入力と完全に一致する。無音0.25秒で休止し、入力で再開する。tailはリバーブとディレイから計算して報告する |
| 4A-6 | レイテンシの並列補償 | Limiterの先読み遅延を並列経路で揃える。ホストにレイテンシを報告する | ✅ Layer AだけにLimiterを入れても、2レイヤーの和はFXなしの72サンプル遅れと一致（試験済み）。ホストに72サンプルを報告し、stateの往復後も同じ |
| 4A-7 | 試作FXからの移行 | `proto.*` を削除し、state・プリセット・ルートを変換する。ファクトリー41音色の音が実質変わらない | ✅ 変換を試験済み（D-038）。全41音色×7フィクスチャを旧版と新版で書き出して比較：定常RMSの差 ≤ 0.5 dB、明るさの差 ≤ 82 Hz、相関の差 ≤ 0.12、自動チェックの不合格0。違いは処理順序（HallとEnsemble）だけ。👂 試聴で問題なし（2026-11-26、Frozen Glass / Open Horizon Bloom / Distant Memory Soft の旧版と新版を比較） |
| 4A-8 | FXタブ | バスの選択、チェーンの行（ドラッグで並べ替え、On、タイプ選択）、追加・削除・複製、パラメータ、Bypass | ✅ スナップショットで表示を確認（`advanced_fx.png`、`advanced_fx_send.png`）。👂 実機での操作は未確認 |
| 4A-9 | FXプリセット、性能、検証 | `fx.*` だけを持つ。p99 < 50%、auval、pluginval | ✅ kind `fx`（D-039、試験済み）。ファクトリーFXプリセットはPhase 5。基準パッチ（FX 8個）で p50 33.7%、p99 47.0%。auval PASS、pluginval strictness 10 PASS（VST3 / AU） |

### 未検証・残課題（Phase 4A）
- Cubaseでの操作、オートメーション、プロジェクトの保存と再開、レイテンシ補償の表示。
- SimpleページのFX選択（ファクトリーFXプリセットとあわせてPhase 5）。スロット単体・チェーン単体の保存もPhase 5（D-039）。
- 外部サイドチェーン（Sidechain Ducker）はPhase 5。
- テスト中に出る `juce_String.cpp:314` のアサーションは、Phase 4A以前からある（Presetsの独立プリセットの試験）。

## Phase 4B：モジュレーション（2026-11-26 着手）

SPEC §15の完了条件：
- 128ルート
- 循環の拒否
- Poly / Global
- 拍同期
- 長周期の試験

小さく区切って進め、区切りごとに報告する。

| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 4B-1 | ソースとデータモデル | ソースを増やす：LFO 8、MSEG 8、Random 4、Step 4、Follower 2、Math 8。Poly固定ソース：Velocity、Key、Note Random、レイヤーのAmp / Filterエンベロープ。モジュレーターごとのScope（Global / Poly）と時間モード（Free / Note Trigger / Transport / One Shot）。MSEGの点とStepの値は構造データとして、state・プリセットに保存する。コンパイラはMathとViaを含めて循環を拒否し、Polyのルートは音ごとのパラメータだけを対象にできる | ✅ ソースとパラメータ（D-041）、ModData（D-042）。コンパイラは、ルート・Via・Mathの入力を通る循環と、Poly → Globalを拒否する（試験済み）。128ルートまで |
| 4B-2 | Globalモジュレーター | LFO（0.001〜20 Hz、拍同期、Shape、Phase / Offset / Delay / Fade、Smoothing）、MSEG（128点、ループ / ピンポン / サスティン、リリース区間）、Random（S&H / Smooth / Walk / Organic、seedで再現）、Step（64ステップ、値 / 長さ / Glide）、Math（11種の演算）、Follower（前のブロックを観測）。拍同期と長周期を試験する | ✅ Globalで評価する（D-043）。試験済みの項目：拍同期（3連符、3/4の小節）、0.001 Hzで3時間、128小節同期で10時間、Randomの再現性、MSEGのサスティン / リリースの連続 / ピンポン、Math、Followerのブロック長不変。Polyスコープのモジュレーターは4B-3で音ごとに評価する |
| 4B-3 | Poly | 音ごとのモジュレーター状態。音ごとに変えられるパラメータ（Level、Pan、Fine、Cutoff、Resonance、PW、Mix、FM Index / Level / Feedback、WT Position、Noise Color など）。Poly → Globalは拒否する | ✅ D-044。試験済み：音ごとに違うオフセット（Velocity、Voice Phaseの付いたPoly LFO）、ブロック長不変、Polyのルートがないときはオフセットなし、Poly → Globalの拒否 |
| 4B-4 | Mod UI | モジュレーターの編集（LFO波形、MSEGの点、Step）。Matrix（並び替え / 検索 / 絞り込み / 無効化 / 削除 / 複製）。ソースをノブへドラッグして割り当てる。ノブの外周に変調範囲 | ✅ D-045。スナップショットで表示を確認（`advanced_modulation*.png`）。ドラッグでの割り当て、リングの範囲、Undo、Poly → Globalの拒否は試験済み。👂 実機での操作は未確認。LFOのCustom波形は未実装 |
| 4B-5 | Motionプリセット | SPEC §9.2の19個。Speed / Motionマクロ。対象のないルートは警告し、未適用のまま保持する | ✅ 19個（D-046）。持ち物、Undo、存在しない対象の保持と警告、Motion Speedを試験済み。👂 19個すべて試聴済み（2026-11-26、ヘッドフォン、Warm Linen、`renders/_review/05_Motion_1`〜`6`、3個ずつ）。調整の経緯は次のとおり。<br>・全体の深さは1.6倍に戻した（3倍も試した）。Oceanは浅くした。<br>・聞き取れなかったものを強めた。Flutterは約±19セントに、Aurora・MorphはVAの音色を動かすようにし、Stardustは音ごとの明るさを加えた。Ascend / Dissolve / Gravityは時間を短くし、深さを約2倍にした。<br>・強すぎたものは浅くした。Pulseは約±1.7 dBに、Orbit・Morphはピークを−3 dBFS以内に収めた。<br>・Seasonsは、周期を4小節に縮めた試聴版で確認した。<br>・揺れが音程まで届くかの試験を追加した（Poly LFO→fine）。<br>・書き出しツールの `SONOVEIL_RENDER_SET` は、Motionを読み込んだ後に適用するようにした。 |
| 4B-6 | 性能・検証・文書 | p99 < 50%、auval、pluginval | ✅ 基準パッチで p99 44.8%。Polyを12本にすると49.9%（D-044）。auval PASS、pluginval strictness 10 PASS（VST3 / AU） |

### 未検証・残課題（Phase 4B）
- 実機での操作は未確認：MODULATION / MOTIONタブ、ノブへのドラッグでの割り当て、変調リング。
- Cubaseでの確認（オートメーション、保存と再開、サイドチェーン入力のFollower）。
- LFOのCustom波形。
- Polyを多用したときの性能の余裕（12本で p99 49.9%）。
- Seasonsの本来の周期（32小節）での聴感。試聴は4小節版で行った。

## Phase 5：残りのFX（2026-11-26 着手）

SPEC §15の完了条件：
- 各アルゴリズムの音質の検証
- 安定性の検証
- レイテンシの検証

各区切りの共通の受入条件：
- 新しいタイプは、既定値・最大・最小で有限、上限内、ブロック長によらず同じ出力になる（4A-3の試験に自動で加わる）。
- タイプIDは安定させる。選択肢は末尾にだけ追加する（D-037）。
- 音は試聴まで候補とし、3つ程度ずつ試聴する。

| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 5-1 | リバーブ | Chamber、Cathedral、Dark、Shimmer（フィードバック内の音程変換と減衰制御）、Cloud（高密度の拡散）、Reverse（先読みなしの因果的な逆再生風）、Infinite / Freeze（明示的な解除とPanicで止まる）。Shimmerは最大設定でも発散しない。Freezeは保持中のレベルが安定する | ✅ 7タイプを実装し、試験済み（`Tests/Fx5Tests.cpp`）。<br>・Shimmer：最大設定（Shimmer 100%、Decay 15 s）で、ピーク1.4。入力中に増え続けず、入力が止まると消える。+12で440 Hzが+59 dB。<br>・Freeze：28秒保持して音量の変化が0.3 dB以内。凍結中は入力が混ざらない。解除すると減衰する。Panic（FXタブ）で解除し、すべての音とテールを止める。<br>・Reverse：インパルスへの応答のピークが1.1秒後（Hallは0.15秒）。<br>FXラックの休止判定は、タイプごとの無音区間（Reverseは4秒）を待つようにした。FXメニューはカテゴリー順に並べた。・リバーブの系統（単体、既定値、ノイズバースト）：T30はRoom 0.46 s、Chamber 0.72 s、Plate 0.94 s、Hall 1.36 s、Cathedral 2.22 s。重心はHall 818 Hz、Dark 230 Hz。Chamberは短く、Cathedralは長く、Darkは暗いことを試験で固定した。<br>👂 試聴の1回目（`06_Reverb_1`、Warm Linen）は「違いが分からない」。原因は2つ。① パッド自体のリリース（2秒）がリバーブの余韻を覆っていた。② Dark Reverbのファイルは、Render指定のタイプIDの誤り（`reverb.darkReverb`、正しくは `reverb.dark`）で中身がHallのままだった。Renderは不明なIDで止まるように直した。撮り直しは `renders/_review/06_Reverb_1b/`：Open Horizon、新しい試聴用フィクスチャ `stabs_100`（1拍鳴らして3拍休む）、リリース0.15 s、センド40%。✅ 聴感OK（Chamber / Cathedral / Dark Reverb）。<br>👂 試聴の2回目は `renders/_review/06_Reverb_2/`（同じ条件で、Shimmer / Cloud / Reverse Reverb）。✅ 聴感OK。Freezeは途中でオンにする操作が要るので未試聴（画面での操作、または書き出しツールの拡張が必要）。保持の動作は自動試験で確認済み。聴感はPhase 7で曲の中で確認する候補として残す（2026-11-27の試聴方針） |
| 5-2 | ディレイ | Tape、Diffusion、Multi Tap（タップごとの時間・gain・pan）、Reverse、Pitch（半音）、Modulated。フィードバックは安定範囲に制限する | ✅ Tape / Diffusion / Reverse / Modulated / Multi Tapを実装し、試験済み（`Tests/Fx5Tests.cpp`）。どのディレイもP1〜P4はTime L / Time R / Sync / Feedback。<br>・最初のエコーは設定時間どおり（500 msに対して488〜505 ms）。<br>・最大フィードバック（95 %、Reverseは90 %）でノイズを5秒入れても、ピークは0.9以下で、その後減衰する。<br>・Pitch Delayは実装したが、試聴で「かなり金属的で違和感がある」とされ、削除した（D-049）。<br>・Reverse：減衰する打音のエコーが後ろに向かって膨らむ。<br>・既存の不具合を修正：1秒を超えるような長いディレイで、入力が無音になると0.25秒でスロットが休止し、エコーが消えていた。ディレイは今の時間を「無音の間隔」として申告する。<br>・Multi Tap：ユーザーの選択で2タップ（タップごとに時間・レベル・パン）＋Feedback＋High Cut（D-048）。タップ1は250 msで左が+9.8 dB、タップ2は500 msで右が+9.8 dB。最大設定でも減衰する。<br>👂 試聴の1回目は `renders/_review/07_Delay_1/`（Open Horizon、stabs_100、リリース0.15 s、Send BにStereo / Tape / Diffusion / Modulatedを既定値で入れる）。センド35 %＋Hallでは「違いがよく分からない」とされ、センド60 %、Hallなしで撮り直した。✅ 聴感OK（Tape / Diffusion / Modulated）。2回目は `07_Delay_2/`（Reverse / Multi Tap）。✅ 聴感OK |
| 5-3 | モジュレーション系 | Dimension、Flanger、Phaser、Tremolo、Auto Pan、Vibrato、Rotary、Micro Pitch、Frequency Shifter（Hz指定、Pitch系とは別） | ✅ 9タイプを実装し、試験済み（`Tests/Fx5Tests.cpp`）。LFOのあるタイプはRate / Sync（テンポのSync）とStereo Phaseを持つ。Flanger / Phaserは出力がウェットだけで、スロットのMix 50 %で櫛形の谷ができる。<br>・Frequency Shifter：1 kHz＋100 Hzで、1.1 kHzが反対側の帯域より49 dB大きい。200 Hz / 5 kHzでも同じHzだけずれる（比率ではない）。Mirrorでは右が下にずれる。<br>・Vibrato 20 ct：+20.0 / −20.2 ct。Micro Pitch 10 ct：左 +10.1 ct、右 −10.2 ct。Tremolo 50 %：音量の振れ幅6.0 dB。Auto Panは深さ0 %で入力をそのまま通す。<br>・Flanger（±95 %）/ Phaser（90 %）/ Frequency Shifter（90 %）は最大フィードバックでもピーク1.8以下。<br>・モノラルのノイズを入れると、Dimension / Rotary / Flanger / Phaser / Micro PitchはL/Rの相関が0.25以下になる。音量の変化は±3 dB以内。<br>・Dimension：試聴で「効果が分からない」とされた。L/Rの相関がマイナス（−0.12）になる逆相のクロスフィードをやめ、Ensembleを外した基準で比べ直した（`08_Mod_1b_Dimension`）。違いは分かり、mode 4が良いとされたので既定をmode 4にした。✅ Flanger / Phaser / Dimension 聴感OK。<br>・Tremolo / Vibrato：試聴で「Tremoloは強すぎ、Vibratoは弱すぎ」とされた。案を比べて（`08_Mod_2b`）、TremoloはRate 2.5 Hz / Depth 30 %、Vibratoは30 ct（選ばれた40 ctより少し弱く）を既定にした。Auto Panは指摘なし。<br>・Micro Pitch / Frequency Shifter：試聴で「Micro Pitchは違いがよく分からない、Frequency Shifterは揺れすぎ」とされた。案を比べて（`08_Mod_3b`）、Micro Pitchは20 ct / 15 ms、Frequency Shifterは0.5 Hz / Mix 30 %を既定にした。Rotaryは聴感OK。✅ 9タイプとも聴感OK。<br>👂 試聴：`renders/_review/08_Mod_1/`（Dimension / Flanger / Phaser）、`08_Mod_2/`（Tremolo / Auto Pan / Vibrato）、`08_Mod_3/`（Rotary / Micro Pitch / Frequency Shifter）。Open Horizonのbright_100で、Master 3に既定値で入れた |
| 5-4 | テクスチャ | Tube / Tape Saturation、Soft Clip、Exciter、Bit Crusher、Lo-Fi、Wave Shaper、Resonator、Comb Filter、Formant Filter。必要なものはオーバーサンプリングする | ✅ 10タイプを実装し、試験済み（`Tests/Fx5Tests.cpp`）。Tube / Tape / Soft Clip / Wave Shaper / Exciterの曲線は2倍オーバーサンプリング（Phase 1のハーフバンド。15 kHzで0.000 dB）。<br>・Wave Shaper Soft +12 dBに7 kHz：5次の折り返し（13 kHz）は基音より−125 dB。<br>・既定値での音量（和音）：Tube −1.4 dB、Tape −1.8 dB、Soft Clip −0.1 dB、Exciter / Bit Crusher 0 dB、Lo-Fi −1.2 dB、Wave Shaper 0 dB。Tube / Tape / Wave Shaperは入力の音量に合わせる（Driveを変えても音量が変わらない。D-050）。Formant Filterも入力の音量に合わせる（Open Horizonで+0.9 dB）。Tube / Tapeの音量はDrive 0〜24 dBのどれでもbaseと同じ（RMS −21.5 dB）。<br>・Soft Clip：Ceiling −6 dB、Drive +24 dBでもピークは−6.00 dBFS。ハーフバンドの行き過ぎは最後に切る。Masterの後のGlobal Spaceが持ち上げることがあるので、最終出力の上限ではない。<br>・Exciterは帯域の包絡で正規化してから曲線に通すので、小さなパッドでも同じ割合の倍音が出る。300 Hzには何も足さない。Bit Crusher 4 bitで15値。<br>・Lo-Fiのヒスとクラックルは入力の包絡に比例し、音が止まると消える（スロットが休止できる）。<br>・Resonator（C3）：130.8 Hzが155 Hzより+19 dB。Comb 220 Hz：440 Hzが330 Hzより+16 dB。Formant：AとIで1150 / 2100 Hzの比が52 dB違う。Comb ±95 %、Resonator 5 s、Wave Shaper Fold +36 dBでもピーク1.4以下。<br>👂 試聴済み（ユーザー）：10タイプすべてOK。`renders/_review/09_Texture_2/`、`09_Texture_3/`（Open Horizon）。Tube / Tapeは「違いが分からない」を受けて音量の自動補正を入れ、`09_Texture_1c/`（Tube 12 / 15 / 18 dB）で「12で分かる」。24 dBは歪みすぎ。Warm Linen / Init / Morning Dewでも比べたうえで、既定値のまま確定（D-050） |
| 5-5 | ダイナミクス / リズム | Transient Shaper、Trance Gate / Volume Shaper（テンポ同期、最大64ステップ、smoothing）、Sidechain Ducker（外部入力。ないときは内部のテンポ同期モード）、Envelope Filter || ✅ 5タイプを実装し、試験済み（`Tests/Fx55Tests.cpp`）。Trance Gate / Volume Shaperのパターン（64ステップ）は、スロットごとの構造データ `FxData` に持つ（D-051）。stateの `<FXDATA>`、Full Sound / FXプリセットの `payload.fxData` に保存。FXタブで描いて編集する。<br>・Trance Gate：独自パターン（1 / 0 / 0.5 / 0）で、開いたステップは入力どおり、閉じたステップは−126 dB、0.5は−6.0 dB。Steps 4で4ステップごとに繰り返す。Depth 70 %で、閉じた部分は10.5 dB下がる。曲の位置が同じなら同じゲイン。<br>・Volume Shaper（既定は拍ごとの立ち上がり）：拍の頭は、拍の3/4の位置より23 dB小さい。<br>・Sidechain Ducker：Autoで外部入力がなければ、拍ごとに下がる（内部モード）。外部入力では、入力のパルスに合わせて−6 dB下がり、拍では下がらない。Externalで入力がないときは、そのまま通す。<br>・Envelope Filter：大きな音で中心周波数が977 Hz、小さな音で353 Hz。Transient Shaper：Attack +100で、立ち上がり10 msが本体より15.5 dB大きい。−100で−9.5 dB。Sustain +100で、減衰が8.4 dB高く保たれる。定常音は0.03 dBしか変わらない。<br>・パターンのJSONの往復、範囲外とNaNの拒否、stateとFXプリセットの保存、Undo、Motionプリセットには入らないこと、Full Soundを読むと既定に戻ることを確認。<br>・あわせて、ホストのブロックがエンジンのブロックより長いとき、2番目以降の塊でも曲の位置がブロック先頭のままだった問題を直した（アルペジエーターとゲートにも効く）。<br>👂 試聴済み（ユーザー）：5タイプすべてOK、既定値のまま。`renders/_review/13_Dyn_1/`（Open Horizon。Trance Gate / Volume Shaper / Sidechain Ducker（内部））、`13_Dyn_2/`（Starlit ArpのLayer BにTransient Shaper +30 / +100 / −60）、`13_Dyn_3/`（Open Horizonの短い和音にEnvelope Filter）。Transient Shaperは、立ち上がりの遅いパッドではMasterに入れてもほぼ効かない（変化分は−34〜−38 dB）。粒の立ったレイヤーに入れて使う。外部サイドチェーンとパターン編集のマウス操作は、自動テストと画面の書き出しだけで、ホスト（Cubase）では未検証 |
| 5-6 | EQ / 空間 | Mid/Side EQ、Bass Mono、Stereo Decorrelator、Depth Designer、Vocal Space（1〜4 kHz付近の可変減衰）、Multiband Stereo Imager || ✅ 6タイプを実装し、試験済み（`Tests/Fx56Tests.cpp`）。空間系（Bass Mono / Decorrelator / Multiband）はSideだけを変え、帯域を分けるときはMidにも同じ全域通過をかける。<br>・中立の設定（Mid/Side EQが平坦、Bass Mono / Multibandが100 %、Depth 0、Decorrelator 0、Vocal Space 0 dB）では、5つの周波数でL / Rとも0.000 dBの変化。<br>・モノラルの和は、Bass Mono 0 %、Decorrelator 100 % Wide、Multiband 0 / 200 %でも0.05 dB以内（Decorrelatorはサンプル単位で同一）。<br>・Bass Mono：60 HzのSideが−32 dB、1 kHzは変わらない。Multiband：低域0 %で60 HzのSideが−32 dB、高域200 %で8 kHzのSideが+5.9 dB。<br>・Decorrelator 100 %：モノラルのノイズでL/Rの相関が0.01。Low Cut（24 dB/oct）より下の50 Hzはモノラルのまま。<br>・Depth Designer：遠く（+100 %）で8 kHzが250 Hzに対して−10.5 dB、1 kHz以下の音量は−2.4 dB、相関0.83→0.91。近く（−100 %）で+2.9 dB、音量+2.0 dB。<br>・Vocal Space（Mid、2.5 kHz、−4 dB）：2.5 kHzが−4.00 dB、250 Hzは−0.05 dB。Side指定ではモノラルの音は変わらない。Mid/Side EQ：Side High +6でMidは変わらず、SideはSide Low Cutで60 Hzが−10 dB以上。<br>👂 試聴済み（ユーザー）：6タイプすべてOK、既定値のまま。`renders/_review/14_Spatial_1/`（Bass Mono / Decorrelator / Multiband）、`14_Spatial_2/`（Depth Designer / Vocal Space / Mid/Side EQ）。First Lightのbright_100で、Master 3に既定値（Mid/Side EQだけはSide High +4 dB、Side Low Cut 150 Hz）。Open Horizonのようにもともと広い音色（相関0.01）では、広がり系の差はほとんど出ない |
| 5-7 | Spectral Blur | STFTの重畳加算によるスペクトルの平滑化。窓・ホップ・レイテンシを検証し、並列経路の補償とホストへの通知を行う || ✅ 実装・試験済み（`Tests/Fx57Tests.cpp`）、ユーザー試聴で承認（2026-11-27、4回目）。Hann窓（解析と合成）、ホップN/4、重畳加算の係数1/1.5。左右を1回の複素FFTで処理。FFT Size：Small / Medium / Large（48 kHzで1024 / 2048 / 4096）。<br>・レイテンシはFFTの長さによらず一定：44.1 kHzで4096、48 kHzで4458、96 kHzで8916サンプル。ユニット、FXラック、プラグインの報告値が一致し、stateの往復でも保たれる。<br>・**Time / Blurは「尾」だけに効く（D-053）**。今鳴っている音はそのまま通し、消えていった分（周波数ビンごとの包絡線との差）を、最後の周波数で鳴り続ける減衰音として足す。尾が出るのは周辺±100 Hz（50 msで平均）が約8 dB以上下がったときだけで、約0.25秒かけて立ち上がる。Blurはこの尾を周波数方向に広げる（Time 0ではBlurも効かない）。<br>・Blur / Time / Diffuseが0なら、3つのFFTの長さすべてで入力を遅らせたものと1e-7以内で一致。Mix 50 %でも櫛形にならない。<br>・デチューンした和音を伸ばしたとき、Blur 100 / Time 70でも倍音の間（770 Hz）は3倍音の−68.8 dB下（入力は−75.6 dB。旧方式は約−40 dBでノイズになった）。入力が止まった後、Blur 100はBlur 0より770 Hzが+15.7 dB。Time 50 %：止まって0.5秒後に−3.9 dB。Diffuse 100 %：L/Rの相関0.03。<br>・Open Horizon（bright_100）の倍音の間の床：元−53.4 dB、既定値−58.6 dB、強め−55.1 dB。修正前の強めは−34.9 dB（この値は計測スクリプトの誤りで、Open Horizonの派生音色（Soft / Bloom / Tenderのどれか、当時はまだあった）を測っていた。同じ派生での修正後は元−50.8 / 強め−52.7 dB）。100 Hz未満は手を付けず、200 Hzまでで効き始める。Diffuseは300 Hz〜1.5 kHzで効き始める。<br>・既定値（ウェットのみ）の音量：ノイズ+0.0 dB、和音−0.0 dB。Mix 50 %ではOpen Horizonが+2.2 dB（ウェットが元の音と揃うため）。再生中にFFTの長さを変えても有限で、音量が元に戻る。<br>・処理の重さ：1インスタンス（ステレオ）でリアルタイムの0.77〜0.83 %（M1 Max）。<br>👂 試聴：`renders/_review/15_Spectral_d/`（2と3は音量をbaseにそろえた） |
| 5-8 | テンプレートとFXプリセット | 複合テンプレート（Bloom、Dissolve、Halo、Drift、Freeze）。FXプリセット10個（Frozen Air ほか）。スロット単体・チェーン単体の保存。SimpleからのFX選択。FXだけ読み込むときに、関連するマクロや変調を適用するかどうかを表示する | ✅ 完了（D-054）。<br>✅ `fxChain` / `fxSlot` の種類：保存（`captureFxChain` / `captureFxSlot`、`saveUserPart`）、読み込み先の指定（`PartTarget`）、スロット数の確認、パターンとルートの移動、「マクロ・変調も適用」の切り替え。試験：`Tests/Fx58Tests.cpp`、`Tests/FxTests.cpp`（FXプリセットの変調の扱い）。<br>✅ テンプレート5種（`Resources/Presets/Chains/`、`tools/make_fx_presets.py`で生成）。Open HorizonのMasterで、音量はbaseとの差±1 dB以内（Dissolve / FreezeはFXの出力で調整）。👂 ユーザー試聴で承認（2026-11-27、`renders/_review/16_Templates_a` / `_b`）。<br>✅ FXプリセット10個（FX全体、`Resources/Presets/FX/`）。Open Horizonで音量はbaseとの差+0.1〜−1.2 dB（Pulsing Starsはゲートで−2.0 dB）。👂 Frozen Air / Velvet Cloud / Endless Sky / Neon Dream / Old Memories / Ocean Floorはユーザー試聴で承認。Crystal Garden / Silent Prayer / Behind the Vocalは計測のみの候補（candidate、Phase 7で曲の中で試聴）。Pulsing Starsは、既定のゲートパターン（裏拍に休み）が「サイドチェーンのベースみたい」と指摘され、全ステップ均等のパターン（プリセットのfxData）、深さ20 %、ゲート長60 %、なめらかさ60 %に変更して承認（深さ12 %と比較、`renders/_review/17_FX_d/`）。<br>✅ 画面：SimpleのFXパネルにFXプリセットの選択と「+ Mod」（マクロ・変調も適用）。各プリセットが運ぶマクロ／変調を一覧に表示し、読み込み後に「適用した／適用しなかった」をステータスに出す。FXページの「Chain」メニュー（テンプレート・自分のチェーンの読み込み、+ Mod、このチェーンの保存、FX全体の保存）、スロットの右クリックにスロットプリセットの保存／読み込み。Browserの種類表示にFX Chain / FX Slot。<br>未検証：メニューやダイアログのマウス操作（スナップショットで配置のみ確認）。<br>・FX全体のプリセットを読み込んでも、音色のSoundマクロ（Presence、Airなど）からFXへのルートは残す（音色のもの） |
| 5-9 | 性能・検証・文書 | p99 < 50%、auval、pluginval | ✅ 基準パッチ（SPEC §14、FX 8個）で p50 33.7%、p99 45.3%（60秒）。Phase 5のFXで最も重い8タイプ（Spectral Blur、Shimmer、Hall、Reverse Reverb、Cloud、Freeze、Ensemble、Exciter）に替えた `sonoveil_bench 60 15 heavy` で p50 36.5%、p99 48.2〜48.5%（30秒の計測では47.8〜50.0%とばらつく）。FX単体の負荷は最大でSpectral Blurの0.93%（リアルタイム比、ステレオ1インスタンス）で、負荷の大半はボイス。auval PASS、pluginval strictness 10 PASS（VST3 / AU）。自動テスト 549,538件合格 |

### Phase 5の完了記録（2026-11-27）
- 実装：残りのFX 43タイプ（5-1〜5-7、全55タイプ、Pitch Delayは試聴で削除、D-049）、Trance Gate / Volume Shaperのパターン（FxData、D-051）、Spectral Blur（D-053）、FX Chain / FX Slotプリセットとテンプレート5種、FXプリセット10個（D-054）。工場のバリエーション音色を削除（D-055）。
- ビルドと試験：`scripts/build.sh release`、`build/Release/sonoveil_tests_artefacts/Release/sonoveil_tests`、`PLUGINVAL_STRICTNESS=10 scripts/validate.sh Release`、`sonoveil_bench 60` / `sonoveil_bench 60 15 heavy`。
- 試験：自動テスト 549,538件合格。auval / pluginval（strictness 10）合格。

### 未検証・残課題（Phase 5）
- ~~聴感の候補~~：Freezeの保持、FXプリセットのCrystal Garden / Silent Prayer / Behind the Vocal → ✅ 問題なし（ユーザー、2026-11-30）。
- 実機での操作：FXページのChainメニュー、スロットプリセットの保存・読み込み、保存ダイアログ、SimpleのFXプリセット選択と「+ Mod」、Trance Gate / Volume Shaperのパターン編集のマウス操作。
- Cubaseでの確認：Sidechain Duckerの外部サイドチェーン入力、Spectral Blurのレイテンシ補償、保存と再開。
- 性能の余裕：Phase 5の重いFXを8つ並べるとp99が48〜50%で、目標の50%に近い。Phase 6の機能を足すときは再計測する。
- 工場のFull Soundは20音色＋Init（D-055）。代わりの即戦力の音色はPhase 7で作る。

## Phase 6：Sound Explorer、Chord Smoothing（2026-11-27 着手）

SPEC §15の完了条件：seedの再現、CPUの検証、和音の切り替えの試験（Morphの端点一致は、Morphを作らないので対象外）。

範囲の変更：
- A/B Morph（SPEC §10）は作らない（ユーザー指示、D-056）。
- Note Expression / MPEは作らない（任意項目、D-057）。未実装として記録する。
- ポリフォニック・アフタータッチ（SPEC §4）は一部対応（2026-11-29）：最も強く押している鍵の値をAftertouchソースへ渡す（全音共通）。音ごとに効かせるソースは未実装。

| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 6-1 | Chord Smoothing | 既定オフ。30 msの窓で新しい和音を検出し、発音は遅らせない。離した非共通音のリリースを短縮する。押鍵・サステイン中の音、共通音、FXのテールは触らない。ブロック長によらない | ✅ 実装・試験済み（`Tests/Phase6Tests.cpp`、D-057）。<br>・Cメジャーを離してFメジャー（4秒のリリース）：0.5〜1秒後にE4は−76 dB、G4は−82 dB。共通音のC4は±0.0 dB。窓が閉じる前（30 ms以内）は変化なし。<br>・新しい和音の最初の100 msはオフと0.01 dB差（遅れなし）。時間100 msは1500 msより20 dB以上速く消える。<br>・押したままの音、サステインペダルで伸びている音は変わらない（0.5 dB以内）。ブロック長256と61で差2.4e-7。<br>・画面：LAYERSページの上の行に、Voices（同時発音数、これまで画面になかった）、Chord Smoothingのスイッチ、時間のスライダー。<br>聴感の確認は、新しい試聴方針により候補として残す（和音の切り替えで濁りが減るかは、Phase 7で曲の中で確認） |
| 6-2 | Sound Explorer | 選んだタグと実用的な制約（Background / Supportを初期有効）から、許容範囲内の合成パラメータ・レイヤーバランス・Motion / FX / Spaceのテンプレートを規則で組み、8候補を試聴。seed固定、パラメータ／レイヤーのロック、作り直し、保存、Undo。音量差を抑え、危険なフィードバックや共鳴を制限する。外部の生成AIは使わない | ✅ 実装・試験済み（`Source/Presets/Explorer.*`、`Tests/Phase6Tests.cpp`、D-058）。<br>・同じ依頼で同じ8候補（JSONが一致）、seedを変えると変わる、8候補とも読み込める、音量は目標−17.3 dBFSの±2 dB以内（実測はすべて−17.3）。8候補の生成は約1.5秒（裏のスレッド）。<br>・タグの効き方：カットオフの平均はBright 5.2 kHz、Dark 0.6 kHz。Airyは必ずノイズの空気を入れ、Warm / Calmでは入れない。GlassyはFMの比が2以上。Soft / CalmはHardよりアタックが遅い。StillはMotion Still。Pulsingは8候補中4つにリズムのMotionかFX。<br>・安全：レゾナンス12 %以下、FMのindex 1.5以下、Practicalでカットオフ6 kHz以下、頼まれていないリズムのFXは選ばない。<br>・ロック：レイヤーAとFXをロックすると、その値とFXへのルートは今の音色のまま。<br>・画面：ブラウザのExplore（Generate 8、Practical、ロック7つ）。スナップショット `browser_explore.png` で配置を確認。マウス操作は未検証。<br>・書き出しツール：`SONOVEIL_RENDER_EXPLORE="Warm,Dreamy@7#1"`。<br>👂 試聴（`renders/_review/18_Explorer/`、Warm＋Dreamy、Cold＋Glassy＋Airy、Dark＋Mysterious＋Evolvingの各1候補）でユーザーが「良い感じ」（2026-11-27）。FX込みの音量はOpen Horizonより0.4〜2 dB小さい（合わせるのは発音だけ） |
| 6-3 | 性能・検証・文書 | p99 < 50%、auval、pluginval | ✅ 基準パッチ（SPEC §14）で p50 33.6%、p99 44.6%（60秒）。Phase 5の重いFX 8つの `heavy` は p99 48.4〜49.9%（3回、Phase 5の48.2〜48.5%とほぼ同じで、目標ぎりぎり）。Sound Explorerは裏のスレッドで動き、音声スレッドの負荷にならない。auval PASS、pluginval strictness 10 PASS（VST3 / AU）。自動テスト 550,642件合格 |

### Phase 6の完了記録（2026-11-27）
- 実装：Chord Smoothing（D-057）、Sound Explorer（D-058）、LAYERSページのVoices / Chord Smoothing。A/B Morphは作らない（D-056）、Note Expressionは作らない（D-057）。
- 試験：自動テスト 550,642件合格。auval / pluginval（strictness 10）合格。

### 未検証・残課題（Phase 6）
- ~~聴感の候補~~：Chord Smoothingで和音の切り替えの濁りが減るか → ✅ 問題なし（ユーザー、2026-11-30）。
- 実機での操作：ブラウザのExplore（Generate、ロック、候補の試聴と保存）、LAYERSページのVoices / Chord Smoothing。
- 性能：重いFXを8つ並べるとp99が50%に近い（48〜50%）。Phase 7の性能の最適化で余裕を作る。
- Sound Explorerの規則は、タグと聴感の一致を人の試聴で調整する（SPEC §6）。今回は3候補だけ試聴。

## Phase 7：実用プリセットの拡充、楽曲内試聴、性能、ホスト互換、配布準備（2026-11-27 着手）

SPEC §15の完了条件：
- Cubase（VST3）と、AU対応ホスト（Logic等）での検証
- auval / pluginval
- 署名 / 公証
- 回帰試験

ユーザーの決定（2026-11-27）：
- 楽曲内試聴の伴奏は、暫定ガイドを自作する（ピアノ風・ベース・ドラム・主旋律）。ユーザーの曲での確認は未検証として残す。
- Full Soundの工場音色は、まず40（今の20＋20）まで作る。曲の中で試聴してから、その先を決める。

| # | タスク | 受入条件 | 状態 |
|---|---|---|---|
| 7-1 | 回帰試験 | 全工場プリセット（Full / Motion / Space / FX / Chain）を固定のフィクスチャで書き出し、指標（RMS、ピーク、明るさ、相関、テール、非有限値）を基準ファイルと比べる。意図した変更は基準の更新として記録する。CTestから実行できる | ✅ `sonoveil_render --regress Tests/baselines/render_metrics.json`（CTestの `render_regression`、Releaseのみ）。107ケース：Full Sound 21音色×（bright_100 wet / dry、stabs_100 wet）、Motion 19（Warm Linen）、Space 10（Open Horizon）、FX 10とChain 5（Open Horizon、stabs_100）。8スレッドで約20秒。2回の実行で基準ファイルがバイト単位で一致。許容差：RMS ±0.2 dB、ピーク ±0.5 dB、明るさ ±3 %、相関 ±0.03、モノラル損失 ±0.2 dB、テール ±1.5 dB（−90 dBFS未満は無音扱い）、非有限値0。基準の欠け・余り・値のずれを検出することを、わざと崩した基準で確認。意図した変更は `--update` で更新し、理由を記録する |
| 7-2 | 楽曲内試聴の仕組み | 暫定ガイド（ピアノ風・ベース・ドラム・主旋律）を、PRESET_DESIGN §6の3つの進行でつないだ曲として合成する（素材は自作、外部サンプルなし）。音色ごとに、PADなし / PAD −12 dB / PAD −18 dBのWAVを書き出す。ガイドは全音色で同一 | ✅ `tools/Song.h`、`sonoveil_render --song <出力先> [名前]`。Aメロ（明るい進行）→ Bメロ（展開）→ サビ（明るい進行）→ Cメロ（切ない進行）→ Cmaj7、100 BPM、17小節（約41秒＋余韻6秒）。ピアノ風（倍音の加算、非調和性つき）、ベース（コードの最低音、E1〜D#2）、ドラム（キック・スネア・ハイハットを合成）、主旋律（「あー」の母音のフォルマント、ビブラート、レガート）。セクションごとに伴奏の密度を変える。ガイドの音量はRMS −20 dBFS。PADの「0 dB」は、工場音色の中央値（bright_100の定常RMS −19.3 dBFS）がガイドと同じ大きさになる固定ゲインで、全音色に同じゲインをかける（音色ごとの音量差は残る）。`SONOVEIL_RENDER_*` の上書き（FXプリセットなど）も使える。乱数は固定seedで、毎回同じ。全21音色で、PAD −12 dBのミックスのピークは−3.3〜−4.7 dBFS。👂 ユーザー試聴で承認（2026-11-27、「良いね！！」）：ガイドの音と、PAD −12 / −18 dBの基準（`renders/_review/19_Song_guide/`、Warm Linen / Frozen Glass / Open Horizon） |
| 7-3 | Full Soundの追加20音色 | PRESET_DESIGN §5の主カテゴリの不足分を埋める、別々の即戦力の音色（バリエーションは作らない）。自動検証（ピーク、RMS、相関、モノラル）に合格。状態は候補 | ✅ 20音色（21〜40）を追加し、合計40音色＋Init（`scripts/make_factory_p7.py`、`scripts/calibrate_p7_levels.py`、D-059）。カテゴリ：基本アナログ5、煌めき1、暖かい4、切ない4、空気感3、時間変化2、特殊1。全41音色×8フィクスチャで自動検証に合格（詳細は `docs/PRESET_REVIEW.md`）。既存のVelvet Stars / Quiet Bloomのピーク超過を音量だけで直した。回帰試験の基準を更新（167ケース）。自動テスト 575,748件合格。状態はすべて候補。👂 試聴の1回目（`renders/_review/20_Song_new_1/`、曲の中、PAD −12 dB）：Distant Signal / Evening Haze / Thin Airはユーザーが「問題ない」（2026-11-27）。残り17音色は7-5で少しずつ |
| 7-4 | FX / Motionの不足分 | FXプリセット20（今10）、Motion 20（今19）。計測で確認し、候補として記録 | ✅ FXプリセット10個（F11 Morning Light 〜 F20 Cinematic Air、`tools/make_fx_presets.py`）。Open Horizon（stabs_100）で元の音との音量差は+0.4〜−1.8 dB（既存10個は+0.1〜−2.0 dB）。Soft Focusは+2.1 dB、Distant Hillsは−2.8 dBだったので、Imagerの出力で補正した。ピーク−4.5 dBFS以下、相関0.34〜0.66。Motion 20個目のGlimmer（上のレイヤーだけが音ごとにゆっくり光る。`scripts/make_motion_presets.py`）：Warm LinenでStillとの差が−14 dB（Breathe −12、Stardust −9。最初の深さでは−22 dBで、ほとんど動かなかった）。既存のFX・Motion・Chainのファイルは変わっていない。試験の個数（Motion 20、FX 20）を更新。回帰試験178ケース、自動テスト 575,803件合格。状態は候補。👂 Slow Swirl / Wide Chorus / Soft Focusはユーザーが「問題ない」（2026-11-28、`renders/_review/21_Song_FX_1/`、Warm Linen、曲の中）。残りは7-5で |
| 7-5 | 楽曲内試聴 | 7-2の書き出しで、候補を少数ずつ試聴してもらう（危なそうなものと、代表的なもの）。評価をPRESET_REVIEWに記録。Phase 5 / 6の残り（Freeze、Crystal Garden / Silent Prayer / Behind the Vocal、Chord Smoothing）も含める | 🟡 Phase 5 / 6の残りは✅ すべて問題なし（ユーザー、2026-11-30、スタンドアロン、`docs/PRESET_REVIEW.md`）。工場音色は129のうち30を試聴、残りは計測のみ（D-063） |
| 7-6 | 性能の最適化 | 重いFX 8つの `heavy` でp99に余裕を作る（当初の目標 < 45%）。基準パッチのp99も悪化させない。出力はブロック長不変の試験と回帰試験で変わらないことを確認 | ✅ 見送り（ユーザーの判断、2026-11-28）：SPECの目標（p99 < 50 %）は満たしているので、今は最適化しない。7-7のCubaseでの実測で問題が出たら、内部の2倍オーバーサンプリングをFM・歪みのあるレイヤーに限る案（ボイスの負荷2〜3割減の見込み、高域がわずかに変わるので試聴が必要）を検討する。計測：基準 p99 45.6 %、heavy 48.6 %、FXなし 43.8 %（負荷の大半はボイス）。プロファイル（FXなし）：FM 25 %、ボイスのフィルター 22 %、VA 12 %、ノイズ 5 %、WT 5 %、ボイスの定期更新 5 %、ADSR 3 %。フィルターの分岐をループの外に出す変更は、変更前と交互に計測して p50 が +0.5〜0.8ポイント遅くなったので戻した。計測中はウイルス対策ソフトのスキャンでマシンの負荷が高く（load average 8〜10）、単発の数値は±1〜2ポイントぶれる。比較は必ず変更前後を交互に実行する |
| 7-7 | ホスト互換 | Cubase（VST3）：読み込み、オートメーション、保存と再開、レイテンシ補償、サイドチェーン。Logic（AU）：読み込み、保存と再開。手順書を用意し、結果を記録 | ✅ 手順書 `docs/HOST_TEST.md`（Cubase 12項目、Logic 6項目、記録表）。<br>✅ Cubase：12項目すべてOK（ユーザー、2026-11-29）。途中の指摘2件を修正して再確認（D-069：開き直すとInitになる → ホストのプログラムを1つに、マクロで「*」が付かない → 変更の印）。重い3音色の同時再生でReal Time 12.4 %、ASIO Guard 51.8 %、ドロップアウトなし。<br>✅ Logic：L1 認識・L3 テンポ同期・L5 保存と再開がOK（ユーザー、2026-11-30）。L2・L4・L6はLogicでは未確認で、Cubaseの結果とauval・pluginvalで代用（ユーザーの判断） |
| 7-8 | 配布準備 | 製品版ID（`Snvl` / `info.cheebow.sonoveil`）の外部製品との衝突調査と確定（ユーザー承認）。Developer IDでの署名、公証、staple。インストーラ（pkg）。バージョン番号 | 🟡（2026-11-28）<br>・IDの衝突調査：ウェブ検索で `Chbw` / `Snvl` / SONOVEIL の他社での使用は見つからない。この Mac のAU 842個のうち、`Chbw` はユーザーの製品（FMLUME / POLYBRISK / FXtend と各Dev版）だけで、`Snvl` は未使用。ユーザーの承認で確定（2026-11-28、D-060）。<br>・`scripts/package.sh`（POLYBRISKと同じ手順、REUSE_LOG）：Universal（arm64 + x86_64）の製品版をビルドし、Developer ID Application（Hardened Runtime）で署名し、Developer ID Installerで署名したpkgを作る。`codesign` / `pkgutil --check-signature` で確認済み。`spctl` は公証前なので「Unnotarized Developer ID」で拒否（想定どおり）。<br>・バージョンは0.1.0（ユーザーの指示、FMLUME / POLYBRISKと同じ、D-060）。<br>・未実施：公証。Cubaseでの確認と曲の中の試聴が終わった最終版だけを出す（ユーザーの選択）。そのときにnotarytoolのキーチェーンのプロファイル名を確認する |
| 7-9 | 最終検証・文書 | 自動テスト、回帰試験、auval、pluginval（strictness 10）、署名の検証（`spctl`）。残課題の一覧 | 🟡 自動で確かめられる範囲は合格（2026-11-29、コミット 826986e の時点）。<br>・単体テスト：Release 690,643件、Debug（JUCEのassertあり）も全件合格。<br>・回帰試験：442ケース（全工場プリセット：Full 129、Motion、Space、FX、Chain）、ずれなし。<br>・auval：`aumu Snvd Chbw`（Dev版、Release）AU VALIDATION SUCCEEDED。<br>・pluginval strictness 10：Dev版のVST3とAU、製品版（Universal、署名済み）のVST3、いずれもSUCCESS。<br>・配布物：`scripts/package.sh` で製品版（SONOVEIL / `Snvl` / info.cheebow.sonoveil、0.1.0、arm64＋x86_64）。VST3・AU・アプリはDeveloper ID Application（Hardened Runtime、タイムスタンプ付き）で署名し、`codesign --verify --deep --strict` 合格。pkgはDeveloper ID Installerで署名、`pkgutil --check-signature` で有効。`spctl` は「Unnotarized Developer ID」で拒否（公証前なので想定どおり）。<br>・修正：インストーラーの最低OSが12.0で、ビルド（`CMAKE_OSX_DEPLOYMENT_TARGET` 13.0）・サイトと食い違っていた → 13.0に。<br>・未検証：公証とstaple（最終版で行う、7-8）、製品版AUのauval（インストールが必要。Dev版と同じコード）、x86_64での動作（この Mac はApple Silicon）、楽曲内試聴の残り（7-5） |
| 7-10 | 3〜4レイヤーの20音色、カテゴリ、タグの整理（D-062） | 工場のFull Soundを60＋Initに。41〜60は3〜4レイヤー（厚い重ね / オクターブ / 鍵盤で分ける / 強さで分ける / パッド＋リズム、各4）。プリセットに主カテゴリ（8つ）、ブラウザで絞り込み。全タグが2音色以上。21〜40の2つ目のレイヤーが鳴っていなかった不具合を修正し、音量を合わせ直した | ✅ 自動検証（ピーク −3 dBFS以下、RMSは中央値±4 dB以内）、テスト（カテゴリ、タグ、レイヤー数、レイヤーBの指定）、回帰試験の基準を更新。状態はすべて候補。👂 未試聴（21〜40は音が変わったので聴き直しが必要。リズムのレイヤーがパッドより約3 dB下かは、レイヤーの音量設定で合わせただけで計測していない） |
| 7-11 | MotionとSpecialの20音色（D-064） | 工場のFull Soundを80＋Initに。61〜70はMotion（LFO、Random、MSEG、Step Seq、Poly LFO）、71〜80はSpecial（非整数比のFM、音程のあるノイズ、色を付けるFX）。全タグが2音色以上 | ✅ 自動検証（ピーク −3 dBFS以下、RMSは中央値±4 dB以内）、テスト、回帰試験の基準を更新。状態は候補。👂 代表の音色だけ試聴を依頼（D-063） |
| 7-12 | Airy / Sparkle / Lyrical / Warmの20音色（D-065） | 工場のFull Soundを100＋Initに。和音を担うFMは整数比のみ。工場プリセットを自然順に並べる | ✅ 自動検証（bright_100のRMS −19.3 dBFS、ピーク −4.2 dBFS以下、相関0.34〜0.99、モノラル損失 −1.7 dB以内）、単体テスト655,030件、回帰試験の基準に追加（既存の値は不変）。状態は候補。👂 代表の5音色だけ試聴を依頼（D-063） |
| 7-13 | 101〜128の28音色（D-066） | 工場のFull Soundを128＋Initに（目標達成）。全8カテゴリが16音色 | ✅ 自動検証（bright_100のRMS −19.3 dBFS、ピーク −4.2 dBFS以下、相関0.40〜0.97、モノラル損失 −1.5 dB以内）、単体テスト690,637件、回帰試験の基準に追加（既存の値は不変）。状態は候補。👂 代表の5音色だけ試聴を依頼（D-063） |

### UIの見直し（2026-11-28 着手、`docs/UI_REDESIGN.md`）
ユーザーの評価「事務的すぎる」「ノブが小さすぎて触れない」「ごちゃごちゃしている」を受け、全ページを共通の規則で作り直す。

| # | 内容 | 状態 |
|---|---|---|
| UI-1 | 共通の土台：ノブの直径をL 64 / M 46 / S 34に固定（`ui::knobSize`）。入りきらない分はサブ画面へ。自動テスト（`Tests/UiTests.cpp`）で、表示中のノブがすべて34 px以上であることを、既定・最小・スタンドアロン（鍵盤あり）・スタンドアロン最小の4つの大きさで検査する。スタンドアロンは鍵盤の分だけウィンドウを高くした。変調ソースの帯はタブの行の右端へ移した | ✅（テストはLAYERSのみ。ページを作り直すごとに追加） |
| UI-2 | LAYERS（2026-11-28 ユーザー指摘「Voicesも選択できそう」→ 区画をカードと違う枠なしの設定欄に変更）：左にレイヤーのカード（On、方式、小さな波形、音量）とVoices。右に選んだレイヤーの編集（OSC / FILTER・ENV / RHYTHM / LAYER）。OSCは大きな波形表示＋Mのノブ。FMはアルゴリズム図（クリックでオペレーターを選択）、出力波形、オペレーターの8つのノブとエンベロープのグラフ。FILTER・ENVは特性カーブとエンベロープのグラフ（ドラッグで編集）。LAYERはPan / Width / Transpose / Fine、このレイヤーのSpace、鍵盤とベロシティの範囲 | ✅ 画面の書き出しで配置を確認。全方式×全サブ画面で最小のノブは34 px（S）。👂 操作感はユーザーの確認待ち |
| UI-3 | Simple：上段左にSOUND（出力のステレオの様子を光の点と輝きで描く`SoundView`：左右＝L−R、上下＝L+R、モノラルは縦の線。音色の情報、レイヤーA〜Dのチップ＝方式・音量・ARP / GATE、クリックでAdvancedのLAYERSへ。MOTION / SPACEの選択）、上段右にMACROS（主要4つは特大XL 92 px、追加4つはM）。下段にFX（プリセット＋FXマクロ8つをM）とXY。下半分の空白を解消 | ✅ ノブは全16個が34 px以上（テスト、既定・最小）。絵は試験信号で書き出して確認。👂 見た目・操作感はユーザーの確認待ち |
| UI-4 | SPACE：ステージ（左右の広がり×手前と奥）で音の雲をドラッグ（中心＝Pan / Depth、両端＝Width）。Diffusion＝にじみ、Elevation＝上の輝き / 下の影、Size＝部屋、Motion＝ゆらぎ。レイヤーA〜Dの点もドラッグでPan / Depth（重なる点は表示だけずらし、ドラッグは相対）。帯域の絵で帯をクリックして選択・上下ドラッグで幅、選んだ帯のGain / Mono / Soloだけを表示。Globalは小さいノブ8つの1列。レイヤー別の欄（ノブ20個）は外した | ✅ 書き出しで配置を確認。ノブは34 px以上（テスト）。👂 操作感はユーザーの確認待ち |
| UI-5 | FX：スロットにタイプ別の絵（`Source/UI/FxViz.*`）。リバーブ＝直接音・初期反射・減衰する残響（Pre-Delay / Decayをドラッグ、Tone＝色、Diffusion＝粒、Reverse＝膨らむ、Freeze＝保持、Shimmer＝きらめき）。ディレイ＝L / Rのエコー（最初のエコー＝時間、2番目＝Feedback）。EQ＝特性カーブ（Low / Mid / Highの点）、Tilt。Compressor / Limiter＝入出力の曲線。歪み系＝伝達曲線。揺れ系＝動くLFO。それ以外は名前と種類のカード。パラメータはM（1列5個）、Mix / Input / OutputはS。説明文はツールチップへ | ✅ 全55タイプでノブは34 px以上（テスト）。👂 操作感はユーザーの確認待ち。残り（Exciter、Bit Crusher、Resonator、Spatial系など）の専用の絵は未実装。修正（2026-11-28）：EQの点がドラッグで変な位置へ飛ぶ不具合（ドラッグ用の変換が描画中だけ有効な範囲を参照していた）、リバーブのDecayの点が動かない不具合（時間軸がDecayに合わせて伸縮→段階的な目盛り、ドラッグ中は固定）、Pre-Delayは相対ドラッグ（約150 pxで全範囲）。ドラッグの追従をテストで検査（EQ・Tilt・Hall・Compressor・Limiter）。残り22タイプの絵を追加（`Source/UI/FxVizMore.cpp`）：広がり系＝周波数ごとのステレオ幅の帯（Imager / Bass Mono / Decorrelator / Multiband Imager）、Micro Pitch＝左右にずれた2つの声、Freq Shifter＝ずれた倍音、Exciter・Comb・Resonator・Formant・Envelope Filter・Mid/Side EQ・Vocal Space＝特性カーブ（DSPと同じBiquad / 式で計算）、Bit Crusher＝階段波、Lo-Fi＝揺れと雑音の波形、Spectral Blur＝にじんだスペクトル、Transient Shaper / Trance Gate / Volume Shaper / Ducker＝実際のユニットを試験信号で動かした音量の変化、Depth Designer＝遠近の床と音の位置、Multi Tap＝時間×定位のタップと帰還。全タイプで点のドラッグをテスト。Pulse Widthは波形がPulseのときだけ操作可能（他の波形では効かないため暗く表示）。広がり系の絵は横＝L〜R、縦＝周波数に変更（ユーザー指摘：横に操作する方が自然）。ノイズは波形（同じスペクトルの30 ms）＋スペクトル。STAGEの点A〜Dに凡例とマウスオーバーでエンジン名。不具合修正：Motion / Space / FXの選択でSound's ownに戻せなかった→メニュー先頭に「Sound's own …」を追加（`restoreSoundsOwn`：音色のプリセットからその部分だけを再読込、Undo可。Initなど元のプリセットが不明なときは選べない）。テストで元の値・ルート数に戻ることを確認 |
| UI-6 | MODULATION / MOTION / MACROS（`docs/UI_REDESIGN.md`）：MODULATIONは変調元のカード（種類ごと）＋大きな図とMのノブ＋見出し付きのMatrix。MOTIONは「いま動いているもの」のレーン表示とSpeed / Motion（L）。MACROSは16マクロのノブのタイル＋XY / 演奏系ソースのチップ（「Other Sources」、種類ごとの固定2段、選択中は点灯。2026-11-30 ユーザー指摘で変更）＋割り当ての行 | ✅ ノブは34 px以上（テスト、既定・最小、変調元の種類ごと）。LFOの図のドラッグでPhase / Offsetが変わる（テスト）。書き出しで配置を確認（`advanced_modulation*.png`、`advanced_motion*.png`、`advanced_macros*.png`）。👂 見た目・操作感はユーザーの確認待ち |

### 全機能の見直し（2026-11-28〜29、`docs/REVIEW_2026-11-28.md`）
約90件の指摘のうち、対応しないと決めた2件（M13、F10）を除いてすべて修正した。所有の規則はD-061。✅ 単体テストと音の回帰試験（基準値の更新は1回目の修正分だけ。2回目は更新なしで通過）。👂 音の変化の試聴、Logic / Cubaseでの確認は未実施（REVIEWの9章・10章に一覧）。

### 残課題（2026-11-29、最終検証の時点）
人の作業が必要なもの：
- ~~ホスト互換（7-7）~~：Cubase（VST3）12項目は完了（2026-11-29）。Logic（AU）はL1・L3・L5が完了（2026-11-30）、L2・L4・L6はLogicでは未確認（Cubaseとauval・pluginvalで代用）。
- **公証（7-8）**：最終版を `NOTARY_PROFILE` 付きで `scripts/package.sh`。notarytoolのキーチェーンのプロファイル名を確認する。そのあと `spctl --assess --type install` が通ることを確認。
- **試聴**：工場音色129のうち、人が聴いたのは30（`docs/PRESET_REVIEW.md`）。残りは計測だけ（D-063の方針で、全部は聴かない）。Phase 5 / 6の聴感の候補（Freeze、Crystal Garden / Silent Prayer / Behind the Vocal、Chord Smoothing）は問題なし（2026-11-30）。
- **UIの操作感**：UI-2〜UI-6の見た目・操作感はユーザーの確認待ち（スナップショットとテストでは配置とドラッグの追従だけを確認）。
- **紹介サイトの公開先**：OGPのURLは仮（`https://cheebow.github.io/SONOVEIL/`、D-068）。ダウンロードのリンクは公開時に入れる。

作っていないもの（決定済み）：Note Expression / MPE（D-057）、音ごとのポリフォニック・アフタータッチ（最も強い鍵の値だけ）、LFOのCustom波形、フィルターのカーブ可変（D-021）、A/B Morph。

分かっていて残っているもの：
- 性能：重いFXを8つ並べるとp99が48〜50 %（目標50 %の内側。最適化は見送り、7-6）。Cubaseの実測（最も重い3音色を同時に、ASIO Guard 51.8 %、ドロップアウトなし）では問題なし。
- ブラウザのタグが最初に開いたとき出ないことがあった件は、開くたびに並べ直すことで回避した。根本の原因は特定できていない（D-067）。
- 状態を読み戻したとき、足りないパラメータを既定値にしても知らせを出さなくなった（D-067）。古い版のプロジェクトを開いたとき、音が以前と違うかは、既定値が以前の動作と同じであることに依存する（新しいパラメータは既定で以前と同じ動作になるように足すこと）。

## リリース前の品質改善（2026-11-30、コミット済み。DAWでの実機確認待ち）
CheebowAudioKitのレビューで見つかった問題と同種の問題を点検し、11件を修正した。詳細、根拠、検証結果は `docs/PRE_RELEASE_QUALITY_REPORT.md`、判断は `docs/DECISIONS.md` D-070。
- 修正：`SeqLocked` の置き換え（`Core/LatestValue.h`）、刻みの丸め、値の文字列の解釈、状態の厳密な検証、ホストの状態スレッドへの対応、ユーザープリセットのフォルダーのロックと版の照合、同名保存の確認、長いMIDIメッセージ、製品版IDでのコピー禁止。
- 検証：全テスト1,094,041件成功。工場音色129のレンダリング516本が修正前とビット単位で一致。パラメーター定義1,175個と画面62枚が修正前と同一。ASan / UBSanの検出0、TSanの警告0、pluginval strictness 10（VST3）成功。
- 未検証：DAWでの動作（保存の確認ダイアログ、別スレッドからの状態設定）、AUのpluginvalとauval（インストールが必要）、配布ビルドの作り直し。聴感の確認はしていない（波形が同一のため）。
- 判断待ち：別のプリセットと同じ名前で保存するときの確認（操作の変更）。

### レビュー指摘への対応（2026-11-30、コミット済み）
Codexのレビュー（`docs/PRE_RELEASE_QUALITY_REVIEW.md`）で正式リリース前に必要とされたR-01〜R-07を修正した。詳細は `docs/PRE_RELEASE_QUALITY_FIX_REPORT.md`、判断はD-071。同名保存の確認は正式採用になった。
- 修正：状態復元とプリセット変更の適用順序（`applyLock`、世代つきの保留）、状態の数値の範囲検査、復元直後のFXとレイテンシ、プリセットの安全な書き込み、ロックを取れないときは変更しない、版照合（削除済みを作り直さない、プロジェクトから復元した音色の保存確認、Importは別保存）、Exploreのワーカーの所有と停止。`LatestValue` は契約の記述と静的検査だけを訂正。
- 追加したテスト：`StateOrderTests.cpp`、`PresetGuardTests.cpp`、`ExploreLifecycleTests.cpp`。
- 意図して変わる出力：状態を復元した直後の最初の数十ミリ秒（古いFXのフェードとドライ区間が無くなる）。工場音色のレンダリングは基準と一致。
- 未検証：DAWでの動作、AUのpluginvalとauval、モジュールのアンロード、ロック非対応ボリュームの実機、配布ビルド。手動確認の手順は修正報告の §6。
- 着手していない（次回アップデート）：JUCEラッパーのRT改善、過密MIDI（2026-12-17 に対応、D-100）、大きなブロックのサイドチェーン、−59.9 dBの表示、JSONの重複キー、Similarの問題、Dev版と製品版の保存先の分離。

### 最終レビューへの対応とコミット（2026-11-30、コミット済み。DAWでの実機確認待ち）
最終レビュー（`docs/PRE_RELEASE_QUALITY_FINAL_REVIEW.md`）は、R-01〜R-07の解消を確認し、リリース前に必ず修正する問題は無いと判定した。ユーザーの判断で、N-2だけを正式リリース前に修正した。詳細、コミット一覧、手動確認のチェックリストは `docs/PRE_RELEASE_COMPLETION_REPORT.md`、判断はD-072。
- 修正（N-2）：Undo / Redoで戻したユーザー音色は、このインスタンスが読み込んだ版または保存した版を使う。プロジェクトと一緒に来た音色は、Undo / Redoを挟んでも保存前に確認が出る。状態とプリセットの形式は変えていない。
- 追加したテスト：`PresetGuardTests.cpp` の「N-2」。修正を外すと失敗することを確認。
- テストの修正：R-01の並行テストが、負荷の高いときに初期音色Initを読んで失敗することがあった（製品コードの問題ではない）。
- コミット：`d2838e3` の上に8つ（コード7、文書1）。コードの最終コミットは `d7bfc39`。各コミットでビルドと関連テストを確認。
- 検証（最終コミット）：全テスト1,094,643件成功、ASan / UBSanの検出0、TSanの警告0、pluginval strictness 10（VST3）成功。レンダリング516本と画面62枚の比較は再実行していない（音源エンジンを変えていないため）。
- 未検証：DAWでの動作、AUのpluginvalとauval、モジュールのアンロード、配布ビルド。聴感は未確認。
- DAWで確認する：N-1（発音中の状態復元で、音が通っているスロットにFXがフェードなしで入る）。気になる音が出たらリリース前に修正する。
- 次回アップデート：N-3（保存中のロック）、N-4（テスト用の注入口、一時ファイルの掃除、`settings.json` が読めないときのFavorite）、およびこれまで次回対応とした項目。

## 割当のない部品の無効表示と、工場音色のXY（2026-11-30、コミット `e24cd74` `d79f9ec`）
判断は `docs/DECISIONS.md` D-073。

- **無効表示**：Simpleで、何も動かさないマクロのノブとXYパッドを薄く表示し、マウスで動かせなくした。クリックするとAdvancedのMACROSが、そのソースを選んだ状態で開く。割当の追加・削除、プリセットやFX / Motionプリセットの読み込みに追従する（ルートが変わったとき、およびリングの更新と同じ周期）。
  - 変更：`Source/Core/ModRouting.h`（`mod::sourceInUse`）、`Source/UI/Common/Widgets.h/.cpp`（`HostKnob::setUnassigned`）、`Source/UI/ModAssign.h/.cpp`（`XYPad::setAssigned`）、`Source/UI/Pages.h/.cpp`（`SimplePage::refreshAssigned`）、`Source/PluginEditor.cpp`。
- **工場音色のXY**：129件（Init含む）すべてに、XY 1＝Brightness / Blend（1レイヤーの4件はCharacter）、XY 2＝Width / Distance を割り当て、軸名（`xyNames`）を入れた。
  - 変更：`scripts/assign_factory_xy.py`（新規。何度実行しても同じ結果）、`Resources/Presets/Factory/*.json`（追加はXYのルートと `xyNames` だけ。ルートの最大は49本 → 63本、上限128本）。
- **試験**：`Tests/Mod4BTests.cpp`（`sourceInUse`）、`Tests/PresetTests.cpp`（工場音色の全件で、XY 4軸に対象と軸名があり、読み込み後も有効で、すべてbipolar）。
- **コマンドと結果**：
  - `scripts/build.sh`（Debug）：成功。
  - `scripts/test.sh release`：2 / 2 成功（`sonoveil_tests`、`render_regression`）。レンダリングの基準値（`Tests/baselines/render_metrics.json`）は更新していない。XYが中央のとき、工場音色の計測値は変更前と同じ範囲に収まっている。
  - `scripts/test.sh`（Debug）：1件失敗（`Realtime / processBlock makes no heap call`、全音色で24回）。準備したブロック長を超える1024サンプルのブロックでJUCEのアサーション（`juce_AudioProcessLoadMeasurer.cpp:103`）がログを出し、その出力がヒープを使う。ログのアサーションは259回で、129音色 × 2回とほぼ一致する。Releaseでは成功する。今回の変更の前からDebugで同じだったかは確かめていない。
- **画面の確認**：Standalone（Debug）を起動してSimpleを撮影した。XYの割当がない保存済みの状態（Distant Memory、編集あり）で、Motion、Shimmer、Texture、Warmth、Echoが薄く、XY 2個が「No targets」と表示されることを確認した。
- **未検証**：無効な部品のクリックでMACROSが開くこと、割当を足すと有効に戻ること、工場音色を読み込むとXYが有効に表示されること（画面では未確認。割当があることは自動試験で確認済み）、FXプリセット読み込みでXY 2が無効表示になること、片軸だけ割当があるときの表示、DAWでの動作、auval / pluginval（`scripts/validate.sh`）。
- **聴感**：XYを動かしたときの音は未試聴（`docs/PRESET_REVIEW.md`）。
- **残課題**：FXマクロのShimmer / Texture / Warmth / Echo（全件）とMotion（72件）は、割当がないまま（無効表示）。既に保存されたプロジェクトやユーザー音色にはXYの割当は入らない（状態に保存されたルートが使われるため）。

### プリディレイの割当を外した（2026-11-30、ユーザーの試聴による。コミット `d79f9ec`）
- **指摘**：XY 2の縦（Distance）を動かすと「ピッチがずれて聞こえる」。原因は、リバーブのプリディレイ（遅延時間）を動かす割当。遅延時間を動かすと、動いている間だけ残響の音程が滑る。
- **XY 2のY（Distance）**：プリディレイ +0.3 を外し、リバーブのトーン −0.2（暗く）に差し替えた。送り量 +0.25 はそのまま。`scripts/assign_factory_xy.py` を直して再実行。
- **FXマクロ Depth（`macro.fx.4`）**：同じ割当（プリディレイ +0.3）が全129件にあったので、ユーザーの指示で直した。プリディレイを外し、Hallの残響の長さ（Decay、`fx.sendA.1.p2`）+0.15 に差し替えた。トーン −0.2 はそのまま。Decayはフィードバックの量を変えるだけで、遅延時間は動かさない（`Source/DSP/FX/Reverb.h`）。`scripts/assign_factory_macros.py` の該当行も直した（このスクリプトは再実行していない。プリセットは該当ルートだけを書き換えた）。
- **対象外**：FXプリセット5件とChain 1件のDepthは、対象がDepth DesignerのDistanceなど別のパラメーターなので変えていない。
- **結果**：`scripts/test.sh release` は 2 / 2 成功（レンダリング回帰試験の基準値は更新していない）。
- **未試聴**：差し替え後のXY 2の縦と、Depthを動かしたときの音。Decayの量（+0.15）は候補値。

### XY 2の量を上げた（2026-11-30、ユーザーの試聴と計測による。コミット `d79f9ec`）
- **指摘**：Drifting Oscillatorsで、軸名は出ているがXY 2を動かしても変化が分からない。
- **計測**（一時的な試験で実測し、試験は外した。Release、48 kHz、C2・C3・E3・G3を4秒押して離す。mid / side は押している2〜4秒のRMS、tailは離して2〜4秒後のRMS）：

| 設定 | 位置 | mid | side | tail |
|---|---|---|---|---|
| 中央 | 50 % | −20.2 dB | −31.1 dB | −74.5 dB |
| Width +0.25（変更前） | 0 % / 100 % | −19.5 / −22.2 | −35.4 / −30.0 | — |
| Width +0.4（変更後） | 0 % / 100 % | −19.5 / −23.3 | −40.8 / −29.7 | — |
| Distance 送り +0.25（変更前） | 0 % / 100 % | −20.1 / −20.1 | −33.6 / −27.0 | −87.9 / −68.7 |
| Distance 送り +0.5（変更後） | 0 % / 100 % | −20.1 / −19.8 | −33.6 / −23.8 | −87.9 / −65.1 |

- **分かったこと**：割当は動いている（変更前の値は、FXマクロのWidth / Spaceを同じだけ動かしたときと一致）。この音色は残響が小さく（tailが音の本体より約55 dB低い）、マクロと同じ量では変化が聞き取れなかった。
- **変更**：`scripts/assign_factory_xy.py` で Width +0.25 → +0.4、Distanceの送り量 +0.25 → +0.5。全129件を更新。
- **注意**：Widthを広い側の端にすると、midが約3 dB下がる（Imagerの音量補正による）。
- **未試聴**：量を上げたあとの音。残響の小さい音色では、Distanceの変化はまだ控えめな可能性がある。

### XY 2にSpace Designerの幅と奥行きを足した（2026-11-30、ユーザーの試聴と計測による。コミット `d79f9ec`）
- **指摘**：量を上げても「XY 2がまだ控えめ」。
- **計測**（一時的な試験。条件は前項と同じ。値は 0 % / 100 % の位置）：

| 音色 | 軸 | 候補 | side | tail |
|---|---|---|---|---|
| Drifting Oscillators | X | 変更前 | −40.8 / −29.7 dB | — |
| Drifting Oscillators | X | ＋`space.width` 0.4（採用） | −54.8 / −24.6 dB | — |
| Drifting Oscillators | X | ＋`space.diffusion` 0.5 | −40.8 / −28.3 dB | — |
| Drifting Oscillators | Y | 変更前 | −33.6 / −23.8 dB | −87.9 / −65.1 dB |
| Drifting Oscillators | Y | ＋`space.depth` 0.5（採用） | −34.6 / −18.0 dB | −88.9 / −59.0 dB |
| Drifting Oscillators | Y | ＋`fx.sendA.return` 0.15 | −33.6 / −19.2 dB | −87.9 / −60.2 dB |
| Warm Linen | X | 変更前 → 採用 | −42.2 / −26.3 → −56.1 / −21.2 dB | — |
| Warm Linen | Y | 変更前 → 採用 | −28.6 / −23.8 → −29.6 / −19.0 dB | −99.7 / −67.0 → −100.7 / −61.3 dB |

- **変更**：XY 2のXに `space.width` +0.4、Yに `space.depth` +0.5 を足した（全129件）。Space Designerの奥行きは、遠近のための処理（高域の減衰、初期反射、ホールへの送りの倍率）で、遅延時間は動かさない。
- **副作用**：遠い側の端でmidが約1.5〜2 dB上がり、近い側の端で約1 dB下がる（2音色の実測）。狭い側の端ではほぼモノラルになる。
- **挙動の変化**：この2本は `fx.*` ではないので、FXプリセットやチェーンを読み込んでも残る。XY 2はFXプリセットの読み込み後も無効表示にならない（D-073に追記）。
- **未試聴**：変更後の音。

### ユーザーの確認（2026-12-01）
XY 1、XY 2 は試聴でOK（2026-11-30）。残っていた FXマクロ Depth の音と、無効表示の操作についても「問題なさそうです」（2026-12-01、詳細は `docs/PRESET_REVIEW.md`）。DAWでの動作は今回の変更後に確認していない。

### auval / pluginval（2026-12-01）
`scripts/validate.sh Release`（Dev版、コミット a3250f1 と同じ内容のReleaseビルド）：auval `aumu Snvd Chbw` 合格、pluginval strictness 5 と 10（`PLUGINVAL_STRICTNESS=10`）でVST3・AUとも合格。

### 製品版の作り直し（2026-12-01）
`scripts/package.sh`（`SIGN_APP`・`SIGN_PKG` あり、公証なし）、コミット 1e50101 の内容。出力 `build/dist/package/SONOVEIL-0.1.0-macOS.pkg`（Universal、arm64＋x86_64）。
- VST3・AU・アプリ：`codesign --verify --deep --strict` 合格。pkg：`pkgutil --check-signature` で有効。`spctl` は「Unnotarized Developer ID」で拒否（公証前なので想定どおり）。
- 製品版VST3：pluginval strictness 10 合格。バイナリに工場音色のXYルート（`xy.2.y`）が入っていることを確認。
- 未検証：公証とstaple、製品版AUのauval / pluginval（インストールが必要）、インストーラーからのインストール、x86_64での動作。

未実行（Dev版・製品版とも）：今回の変更後のDAWでの動作。

### 作業用ファイルの整理（2026-12-01）
Git管理外の不要なものを削除した（ユーザーの指示）：`build/qa`・`build/qa-asan`・`build/qa-tsan`・`build/qa-base`・`build/Site` とそのログ、`renders/` 全体（直下の古い書き出しと、試聴用の `renders/_review/`）。この文書や `docs/PRESET_REVIEW.md` にある `renders/_review/...` は、試聴に使ったファイルの記録で、ファイル自体はもうない。`../CheebowAudioKit/evidence/SONOVEIL/build/qa-evidence/`（品質確認の証跡）は残してある。

## ホスト通知の追加修正（2026-12-01〜02、コミット済み。L-1 は未解決）
**完了の状況（2026-12-02）**：独立最終レビュー `docs/PRE_RELEASE_HOST_NOTIFICATION_FINAL_REVIEW.md`（条件つき承認）のあと、ユーザーの判断で次のとおり確定した（D-075）。詳細は `docs/PRE_RELEASE_HOST_NOTIFICATION_COMPLETION_REPORT.md`。
- `HostNotifier`、`ApplyScope`、`callbackLock` の再帰化を正式採用。L-2〜L-5 は既知の制限として許容。
- **JUCE は改変しない。** 最終レビューが勧めた JUCE の最小パッチ（B 案）は採用していない。
- **L-1（JUCE のレイテンシーのデータ競合）は未解決。正式リリース前の判断事項として残る。** 通知時のラッパーとホストの読み取りが `applyLock` の外に出たことで、基準にはなかった競合の経路が増えている。開発元へ報告するための資料は `docs/JUCE_LATENCY_THREAD_SAFETY.md`（未投稿）。
- 追加：Undo の通知の中でホストが復元した状態の由来の回帰テスト（`hostnotify`、計 227 件）。L-1 の再現（`sonoveil_tests --known-issue …`、`scripts/verify_juce_latency_race.sh`、`tools/juce_latency_race/`。通常のテストには含めない）。
- 下の「検証」の「TSan 7 グループ警告 0」は、**レイテンシーの読み取りを 1 か所外した場合に限った結果**。L-1 が解消した証拠ではない。
- 正式リリース可能とは判断していない。

以下は、修正時点（独立レビューの前）の記録。
調査 `docs/PRE_RELEASE_HOST_NOTIFICATION_REVIEW.md`（判定 C）への対応。詳細は `docs/PRE_RELEASE_HOST_NOTIFICATION_FIX_REPORT.md`、決定は D-074。
- 修正：`applyLock` を持ったままホストを呼ばない（`Source/Plugin/HostNotifier.*`、`ApplyScope`）。レイテンシーは値の確定をロックの中に残し、通知だけを外へ出した。`callbackLock` を再帰ロックにした。
- 追加テスト：`Tests/HostNotificationTests.cpp`（カテゴリ `hostnotify`、198 件。止まるしかない 2 件は子プロセスで実行）。
- 検証（基準 `70907e6`、Git 管理外の `../CheebowAudioKit/evidence/SONOVEIL/build/host-notify-fix/`）：全テスト Release 1,099,403 件成功・失敗 0。ASan + UBSan 1,099,400 件成功・検出 0。TSan 7 グループ警告 0。pluginval strictness 10（VST3）合格。音声回帰 442 ケース失敗 0。全工場音色のレンダリング 516 本、状態 129 件、パラメーター定義 1,175 行 × 2、識別子が基準と一致。修正を外す確認 13 通りすべてで失敗を確認。
- 未検証：DAW での動作、実際のラッパーを組み込んだ実行、AU の pluginval / auval（インストールが必要）、x86_64、聴感。

## ゼロレイテンシー化（2026-12-04、D-076。L-1 は設計で回避）
ユーザーの判断で、検討 `CheebowAudioKit/docs/SONOVEIL_ZERO_LATENCY_PROPOSAL.md` の C 案を実装した。詳細と検証の結果は `CheebowAudioKit/docs/SONOVEIL_ZERO_LATENCY_IMPLEMENTATION_REPORT.md`。**正式リリースの判断ではない。**
- 変更：Spectral Blur（55）を削除（DSP、定義、表示）。Limiter は先読みなし・即時のアタック（遅延線を削除）。`setLatencySamples` の呼び出しをすべて削除（報告は常に 0）。保存された 55 は Off として読む（`fx::migrateRemovedTypes`。ホストの状態とプリセットのファイル）。Frozen Lake を Cloud で、C02 Dissolve を Diffusion Delay と Cloud で作り直した（生成スクリプトから。ほかのプリセットに差分なし）。
- テスト：`Tests/ZeroLatencyTests.cpp`（`zerolatency`）を追加。全種類・全サンプルレートでレイテンシー 0、素通りの経路が遅れない、プロセッサーが報告も通知もしない、Limiter（インパルス、サイン波、急なピーク、Ceiling、Release、ステレオリンク、ブロック長、ヒープ、有限）、55 の移行、以前の L-1 の再現（X1、X2a、X2b）を通常のテストにしたもの。`hostnotify` はレイテンシーの通知を前提にしたテストを、値の通知を使う形に書き換え、模擬のホストが常にレイテンシーを読む。`Tests/Fx57Tests.cpp`（Spectral Blur）と `Tests/KnownIssueLatencyRace.cpp`（`--known-issue`）は削除（コミット `bddff53` に残る）。
- 検証（Git 管理外の `../CheebowAudioKit/evidence/SONOVEIL/build/zero-latency/`、自動コピー OFF、一時 HOME）：全テスト Release 1,100,757 件成功・失敗 0。ASan + UBSan 1,100,758 件成功・検出 0。TSan：`zerolatency` 3 回、`hostnotify` 8 回、ほかの 6 カテゴリで警告 0。JUCE だけの最小再現は警告 1（JUCE の問題は未解決）。pluginval strictness 10（VST3）合格、報告レイテンシー 0。音声の回帰 442 ケースのうち、変わったのは Frozen Lake の 3 件と C02 の 1 件だけ（基準はその 4 件だけ更新）。パラメーター 1,175 個の ID・順序は同じで、FX Type の選択肢から Spectral Blur が抜けただけ。
- 未検証：DAW での動作、AU の pluginval / auval（インストールが必要）、x86_64、聴感（Frozen Lake と C02 の試聴用の音は用意した）。

## 0.1.1 のリリース候補（2026-12-04、D-077。署名・公証済みの pkg まで）
- 最初の正式公開版は 0.1.1（未公開の 0.1.0 とは仕様が違う）。製品の名前、Bundle ID、VST3 のクラス ID、AU の ID は変えていない。
- 配布候補は `1606997`（版の変更）のソースから、`scripts/package.sh` と同じ CMake の引数・ジェネレーター（Unix Makefiles）で、Universal、製品版の識別子でビルドした（CheebowAudioKit `build/rc-sv011/`、自動コピー OFF）。テストの修正 `65c86c9`（x86_64 で定数の畳み込みと実行時の計算を比べていた 4 件。製品のコードは同じ）を足した。
- 検証、署名・公証、pkg の SHA-256、インストール前のバックアップ、既知の制限は `CheebowAudioKit/docs/SONOVEIL_RELEASE_CANDIDATE_REPORT.md`。サイト（`site/index.html`）の記述を 0.1.1 に合わせた（FX 54 種類、129 音色、Universal、レイテンシーの意味）。サイトは公開していない。
- インストール、公開リポジトリーへの push、タグ、リリースはしていない。

## CheebowAudioKit SDK 0.8.0 と厳密な数値の解析（2026-12-06、D-080）
Kit の段階 6F-5。SDK を 0.5.0 → 0.8.0（`1351eb3`。無効な値の欄は操作で何もしない）、数値の解析を Kit の strict（`readAsWritten`）の上の薄い層に（`c74d513`）。
- 検証（CheebowAudioKit `build/s6f5/`、自動コピー OFF、公開 SDK から取得）：全テスト arm64・x86_64 で失敗 0、音声の回帰 442 件、pluginval strictness 10（VST3）合格、構成の検査 8 / 8。PluginLab（音声 358・状態 167、全 129 音色、旧状態からの移行 14 件）、パラメーターの一覧、画面 62 枚（等倍・2 倍）、ホストの全 1,175 パラメーターと FX の枠の表示と入力、画面の値の欄の操作が移行前と一致（無効な欄の意図した変更を除く）。詳細は `CheebowAudioKit/docs/COMMONIZATION_6F_5_SONOVEIL_REPORT.md`。
- 版（0.1.1）、識別子、パラメーター、形式、音色、DSP は変えていない。リリース、署名、公証、インストールはしていない。

## Preset Level（2026-12-11、D-088。枝 `feature/preset-level`、コミット `96e62eb`）
音色ごとの音量の補正 `preset.level`（−24〜+24 dB、既定 0 dB）。FMLUME・POLYBRISK と同じ役割。

| 項目 | 状態 |
|---|---|
| パラメーター（末尾に追加、versionHint 2、オートメーション可、Mod の行き先ではない） | ✅ 公開済みの 1,175 個の定義は変更前と一致（`--dump-host-params` の差は末尾の 1 行だけ） |
| 信号の位置（エンジンの出力の後、OUT と同じ段。上限とメーターの前） | ✅ 正負のゲインが、Master の Limiter を通した音をそのまま拡大・縮小する。メーターは Preset Level の後 |
| 0 dB で今までと同じ出力 | ✅ 変更前後の書き出し 8 本（4 音色 × FX あり・なし）がバイトまで一致。`render_regression`（全 129 音色）合格 |
| プリセットと DAW の状態の保存・復元、値のない旧データは 0 dB | ✅（旧データは、値の行を除いた状態・プリセットで確かめた。0.1.2 の実物の DAW プロジェクトでは未確認 👂） |
| Motion・Space・FX・Chain・Slot・Sound only の読み込みと Sound's own で値を保つ。Full Sound の読み込みで復元 | ✅ 収録の Motion・Space・FX プリセットすべてで確認 |
| OUT との独立 | ✅ 別のパラメーター、ゲインは掛け算。OUT が −inf dB なら無音のまま |
| オートメーション | ✅ 20 ms で滑らかに変わる（段差なし）。pluginval strictness 5（VST3）合格 |
| UI（LAYERS の ALL LAYERS のノブ、ダブルクリックで 0 dB） | ✅ 既定と最小の大きさで表示・大きさ・重なりなし・1 回のジェスチャー。スナップショットで目視。👂 実機での操作感は未確認 |

- 検証（Standard のうち必要なもの）: arm64 Release の全ターゲットのビルド、`ctest` 3 / 3（`sonoveil_tests`、`sonoveil_no_test_hooks`、`render_regression`）、`Tests/PresetLevelTests.cpp`、pluginval strictness 5（VST3、ビルドしたままのもの）。自動コピー OFF、`HOME`・`CFFIXED_USER_HOME`・`TMPDIR` は空のフォルダー。
- 実施していないもの: x86_64、サニタイザー、AU の auval と AU の pluginval（インストールが要る）、PluginLab、Deep、CI、実際の DAW での確認（オートメーションの書き込み、0.1.2 で保存したプロジェクトを開く）。聴感の確認はしていない。
- Factory の音色は変えていない（どれも値を持たず、0 dB）。ユーザーガイドの LAYERS の画面画像（`site/assets/screens/`）は古いまま（製品ページは公開のときに作り直す）。
- OUT が Full Sound のプリセットに保存され、読み込みで置き換わること（D-088 の (7)）は、下の D-089 で対応した。
- 版（0.1.2）、既存のパラメーター、形式、Kit・Shared は変えていない。push、リリース、インストールはしていない。

## OUT をプリセットから切り離す（2026-12-11、D-089。枝 `feature/preset-level`）
OUT はどの種類のプリセットにも保存せず、音色の読み込みと Undo・Redo では変えない。DAW の状態には保存する。0.1.2 までの Full Sound に入っている OUT は、読み込むときにそのプリセットの Preset Level へ足す。

| 項目 | 状態 |
|---|---|
| Full Sound の読み込み（Factory、User、＜ ＞、メモリー上の音色）、部分プリセット、Undo・Redo で今の OUT を保つ | ✅ |
| 保存する Full Sound（メモリー、JSON、ファイル）に OUT を書かない | ✅ |
| 0.1.2 までの Full Sound: OUT → Preset Level。OUT が 0 dB なら 0.1.2 と同じ音 | ✅ 書き出しの差は相対 1e-6 未満（ビット一致ではない: OUT の「0 dB」は、読み込みの後は内部で −0.0000014 dB で、0.1.2 でも同じ。ゲインの積の最後の桁が違う） |
| 二重に掛からない（読み込み直し、保存し直し、保存したファイルの読み込み） | ✅ |
| 範囲に入らない値（−24 dB より下など）は端に収めて通知。0 dB なら何も足さない。範囲外の値のファイルは今までどおり断る | ✅ |
| DAW の状態: OUT と Preset Level を保存したとおりに戻す。0.1.2 のプロジェクト（OUT = プリセットの値、Preset Level なし）は同じ音 | ✅ ビット一致（状態から Preset Level の行を除いて作った旧形式で確認。0.1.2 の実物のプロジェクトでは未確認 👂） |
| パラメーターの ID・順序・範囲・versionHint | ✅ 表は変えていない（OUT は先頭、versionHint 1） |

- 検証: arm64 Release の全ターゲットのビルド、`ctest` 3 / 3（`sonoveil_tests` 1,107,580 件・失敗 0、`sonoveil_no_test_hooks`、`render_regression`。読み込みの経路を変えたので、全音色の回帰も 1 回実行した）。新しいテストは `Tests/PresetLevelTests.cpp` の「OUT is not part of a preset」5 項目。既存の `Tests/PresetTests.cpp` の「保存した User プリセットは全パラメーターを持つ」は、OUT を除く数に直した（意図した変更）。
- 繰り返していないもの: pluginval（パラメーターの定義と状態の形式は D-088 のときから変えていない）、変更前後のパラメーター定義の比較、画面のスナップショット（UI は変えていない）。実施していないものは D-088 と同じ（x86_64、サニタイザー、AU、PluginLab、Deep、CI、実際の DAW、聴感）。
- 残る点（D-089 の (3)）: 0.1.2 のプロジェクトで、OUT ≠ 0 dB で保存した User プリセットを使っている場合、プリセット名に「 *」が付く。そのプロジェクトで同じプリセットを読み込み直すと補正が二重になる（OUT を 0 dB に戻せば解消）。

## モジュレーションの操作と見え方（2026-12-12、D-090。シリーズ共通モジュレーション M3。枝 `feature/mod-ui-m3`）
MODULATION と MACROS を、同じ `modRoutes` を見せる 2 つの画面としてそろえた。新しいデータ・保存形式・DSP の変更はない。

| 項目 | 状態 |
|---|---|
| MODULATION を SOURCES / MATRIX のサブタブに分け、スクロールしない（ページ送り、絞り込み: 検索・ソース・行き先の区分・Voice / Global、件数「N of M (M / 128)」） | ✅ テスト: 128 ルートが既定・最小の大きさで全部どこかのページに 1 回ずつ出る、スクロールバーなし、絞り込みで隠れた行へ移ると絞り込みを外す |
| MACROS の TARGETS を同じ表に（スクロールしていた一覧を置き換え）、Show in Matrix、マクロの実効値「now」 | ✅ テスト: MACROS と MATRIX が同じルートを出し、片方の編集がもう片方に出る。1 回の編集が Undo の 1 回分 |
| ドラッグ: ソースの帯（Advanced の全タブ）、モジュレーターのカード、MACROS のマクロの持ち手とボタン（Simple の持ち手は D-093 で取りやめ） | ✅ ドラッグ中に置ける・置けないノブを示す（スナップショット `drag_hint_*.png`）。置けない組み合わせはルートを作らない（テスト） |
| ノブの右クリック: Reset・Type、マクロ系とモジュレーターのルート（Amount・Polarity・On・Remove・行へ移る）、Add modulation（使えないものは理由つきで選べない）、Matrix に出す | ✅ テスト: メニューの項目と、選んだときの変更・古い項目が別のノブのルートを変えないこと |
| リング: 範囲、音ごとのルートの範囲（外の弧）、実効値の点（音声スレッドが書いた値。音ごとはいちばん新しく弾いた音） | ✅ テスト: マクロの実効値 = 基準 + 量、表示する音、音がないとき点なし。エディターの開閉で音が変わらない（ビット一致） |
| 理由の表示（作る前と、行ごと） | ✅ テスト: 音ごと → Global、循環、128 本、Off |
| MSEG の ADSR などのひな形（既存のデータだけ） | ✅ テスト: 点と Sustain、検証、Undo |
| パラメーター（ホストの一覧と内部の一覧） | ✅ 変更前のビルドの `--dump-host-params`・`--dump-params` とバイト単位で同じ |
| Factory の音 | ✅ 変更前のビルド（`main` `3579939`）の `sonoveil_render` と、書き出しの 2,064 ファイル（全音色 × 試験の演奏 × wet / dry）がすべてビット一致 |
| 音声スレッドの確保 | ✅ `Tests/RealtimeTests.cpp`（全音色の processBlock、メーターの書き込みを含む）でヒープの呼び出し 0 |

- 検証（Standard のうち必要なもの）: arm64 Release の全ターゲットのビルド、`sonoveil_tests` 全件（1,107,700 件・失敗 0。新しいテストは `Tests/ModUiTests.cpp` の 8 項目）、pluginval strictness 5（VST3、ビルドしたままのもの。エディターの項目を含む）、変更前のビルドとの全 Factory 音色の書き出しの比較、パラメーターの一覧の比較。自動コピー OFF、`HOME`・`CFFIXED_USER_HOME`・`TMPDIR` は空のフォルダー。インストール済みのプラグインは前後で変わっていない。
- 計測（直していない。PS-002 R27）: Global のモジュレーションとホストのブロックの大きさ。LFO 1 > Space Width、0.5 秒で、16 と 256 サンプルの差の最大 7.9e-4、16 と 1000 で 3.4e-3（ピーク 0.23）。
- 実施していないもの: x86_64、サニタイザー、AU（auval・pluginval。インストールが要る）、PluginLab、Deep、CI、実際の DAW での操作感の確認（ドラッグ、右クリック、点の動き）。
- 既存のテストの直し: `Tests/UiKitTests.cpp` のドロップの後のメッセージとツールチップの文言を、新しい文言に合わせた（意図した変更）。
- ユーザーガイドの画面の画像（`site/assets/screens/`）は古いまま（公開のときに作り直す）。

## 0.2.0：ソースのチップの割り当ての数とソースの側の一覧（M5.1、D-098、2026-12-12）

- 帯のチップに割り当ての数の印。印のクリックで、そのソースの全部の割り当ての一覧（Amount、Pol、On / Off、Go、Matrix、削除）。Go は行き先のタブ・レイヤー・表示を開いてノブを示す（値は変えない）。ノブのない行き先は「Matrix only」。
- 選んだソースのグループと違うグループを出しているときも、選んだソースのチップが帯に残る。Escape は一覧 → 選択の順に閉じる・解除する。
- DSP、パラメーター、プリセットの形式、保存する状態は変えていない。テストは `sonoveil_tests`（UI の 2 項目を追加）。画像は `sonoveil_tests --snapshot` の `m51_*.png`。
- 残っていること: レイヤーのカードの Level のスライダーのように、リングの付かない部品が行き先の割り当ては、Go で部品を示さず、Matrix へ移る。

## 0.2.0：Factory の音色 16（129〜144、D-097、2026-12-12）

- 各カテゴリに 2 音色（合わせて 144 と Init）。既存の 129 件のファイルは変えていない。作り方と計測は `docs/PRESET_REVIEW.md` の「0.2.0：129〜144 の 16 音色」。
- 検証: `sonoveil_tests` 全件、`sonoveil_render --regress`（490 項目。既存の 442 項目は基準のまま合格、新しい 48 項目を基準に足した）。新しい音色の全フィクスチャーの書き出しの計測（ピーク、クリップ、非有限値、DC、余韻、テンポ同期、ベロシティ・ホイール・マクロへの反応、類似度）。
- 実施していないもの: 人による試聴（16 音色とも「候補」）、x86_64、pluginval、実際の DAW。README とサイトの「129 の音色」の表記は、公開の後に直す。
