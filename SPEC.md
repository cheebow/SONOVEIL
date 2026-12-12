# SONOVEIL — 開発仕様書

- プロジェクト名：SONOVEIL（ソノヴェール）
- 仕様バージョン：0.3
- 対象：Claude Codeによる段階的実装
- 優先順位：音質、楽曲内での使いやすさ、安定性、編集自由度

## 1. 製品定義

Evolving Texture Synthesizer。J-POP・アイドル楽曲の作曲・編曲を第一用途とする。劇伴、アンビエントは副用途。楽曲のAメロ・Bメロ・サビごとにコードを薄く鳴らし、感情と空気感を下塗りする。主旋律や他楽器を支えることを最優先とする。PADを主用途とし、テクスチャー、サウンドスケープ、ドローン、リズミックPADにも対応する。万能シンセ化は目的としない。シリーズの現役製品はPOLYBRISK、FMLUME、SONOVEILの3つ。STRIWEAVEは開発対象外。音色、時間変化、空間、エフェクトを独立してデザインできる。Bright、Cold、Airyなど聴感的な属性で音色を選択・編集する。Padshopは製品コンセプトの参考であり、グラニュラー合成や既存製品のUI・素材の模倣は行わない。

出力は通常の2chステレオのみ。HRTF、バイノーラル、Atmos、サラウンド、物理的上下定位は対象外。Elevationは軽さ・浮遊感の印象を操作するマクロであり、上下定位を保証しない。外部サンプルライブラリやクラウドサービスは必須としない。

## 2. 技術基盤

- C++20、JUCE、CMake、Git。JUCEの採用バージョンは実装開始時に固定しライセンスを確認する。
- macOS Apple Siliconネイティブ、AUv2 Instrument / VST3 Instrument / 開発用Standalone。Intel Universal対応は将来検討。最低OSは暫定macOS 13。Cubaseを主要検証ホストとする。
- MIDI入力、ステレオ出力、任意の外部ステレオサイドチェーン入力（ホスト対応時）。音声入力を要求しない。
- サンプルレート44.1/48/88.2/96/192kHz、可変ブロックサイズ。ホストの再生位置、BPM、拍子、オフラインレンダリングに対応。
- 音声スレッドではメモリ確保、ロック、ファイルI/O、ログ出力、UI呼び出しを禁止。初期化時にバッファ・FFT・ディレイ等を確保。構造変更は非RTで構築し、ブロック境界で安全に交換、旧構造は非RTで解放する。
- DSPとUIを分離。パラメータは安定したIDを持ち、JUCE APVTS等でホストオートメーションを公開。DSPの変調値を基底値に書き戻さない。連続値は平滑化。構造パラメータは原則非オートメーション。
- 外部素材・DSPライブラリのライセンスを記録する。製品名、Bundle ID、AU識別子、VST3 IDは配布前に確定し以後維持する。公開形態（商用/無償/OSS）は未決定。

## 3. 信号経路

```mermaid
flowchart TD
 MIDI --> Voices[Polyphonic Voice Engine]
 Voices --> A[Layer A: VA default]
 Voices --> B[Layer B: FM default]
 Voices --> C[Layer C: WT default]
 Voices --> D[Layer D: Noise default]
 A --> F[Layer FX and Spatial Mix]
 B --> F
 C --> F
 D --> F
 F --> M[Dry Mix]
 F --> SA[Send A FX]
 F --> SB[Send B FX]
 SA --> M
 SB --> M
 M --> MF[Master FX]
 MF --> S[Global Space Designer]
 S --> O[Preset Level / Output Gain / Safety / Meter]
```

Preset Level（音色ごとの音量の補正、−24〜+24 dB、既定 0 dB、D-088）は、Master FXの後、Output Gain（OUT）と同じ段に掛かる単純なゲイン。音色（Full Sound）とDAWの状態に保存し、Motion・Space・FXの差し替えでは変わらない。OUT（Output Gain）は全体の音量で、どの種類のプリセットにも保存せず、音色の読み込みやUndo・Redoでは変えない。DAWの状態には保存する（D-089）。0.1.2までのFull Soundに入っているOUTの値は、読み込むときにそのプリセットのPreset Levelへ足す。

各レイヤーはボイス内で生成・フィルター・AMP処理し、レイヤー単位で全ボイスを加算した後にインサートFX・空間処理を適用。各レイヤーから独立したポストフェーダーセンドA/Bへ送る。センドは100% wet、相互フィードバックなし。センドリターンとドライを合成してマスターへ。Space Designerは最終段の空間制御。専用空間処理と自由配置のImager FXは併用可能。

## 4. 音源エンジン

4レイヤー。各レイヤーは個別に有効化、Solo/Mute、音量、パン、幅、Depth、Elevation、センド量、移調（±24半音）、微調整（±100 cent）、キー/ベロシティ範囲を設定。各スロットは合成方式を自由に選択可能。初期配置はA=VA、B=FM、C=Wavetable、D=Noise。Additiveも選択可能。A/Bのみ有効な軽量パッチを標準とし、C/Dは必要な場合だけ追加する。役割名（Body/Shimmer等）はプリセット内の編集可能な表示名であり固定しない。

| Engine | パラメータ |
|---|---|
| VA | 2 oscillator、Sine/Triangle/Saw/Pulse、pulse width、mix、unison、detune、drift |
| FM/PM | 2〜4 operator、ratio、index、feedback、operator envelope、level、detune、stereo unison |
| Wavetable | position、interpolation、warp、unison、detune、内蔵テーブル選択 |
| Additive | 16〜32 partials、spectral tilt、odd/even、inharmonicity、octave mix |
| Noise | white/pink/brown、color、resonance、stereo decorrelation、slow amplitude variation |

### 4.1 VA/FMハイブリッド（製品の核）
- Phase 1ではVAを音の身体、FMを透明感・きらめきとして使う並列レイヤー方式を優先する。両者に独立したAMP/Filter ADSRを持たせ、FMの倍音が遅れて現れる音色や、余韻だけ残る音色を作れるようにする。FMレイヤーの乾いた出力だけでも煌めきを表現できること。Shimmer Reverbは別機能。
- FMはデジタルPM実装を基本とし、直列2OP、直列3/4OP、2組並列、複数modulator→carrier等の固定アルゴリズムを候補とする。各OPはsine、独立level/ADSR、ratio（整数・非整数）、必要に応じfeedback。ratio初期値1、範囲0.125〜16、index初期値0、範囲0〜8 radを暫定とする。整数比中心の穏やかなプリセットを優先し、非整数比・feedbackは控えめに使用。indexとoperator levelは連続変調可能。alias、音量、DC、feedbackを試験する。
- POLYBRISKのVA/フィルターとFMLUMEのFM/PMコードを調査し、ライセンス・依存・音質・RT安全性が合えば再利用する。6OP自由接続型全体の移植は必須ではない。
- Hybrid BalanceはVA/FMのレイヤーゲインを補間するマクロとして実現可能。独立したモーフDSPは不要。等電力を出発点とし、相関によるピーク増加を検証する。一般のSound Morphingとは別機能。
- Cross Modulation（VA→PM等）は後期の任意研究項目。初期製品の完成条件に含めない。実装する場合はDC除去、帯域制限、oversampling、ピッチ安定性、循環禁止を検証する。
- 方式切替は構造変更として非RTで準備し、安全に交換。方式ごとに固定parameter ID群を持つ。非アクティブ方式の値は保持し処理しない。変調先が無効になったルートは警告付きで休止し、復帰時に再検証する。

VAの鋸歯・矩形は帯域制限、WTは帯域制限済みテーブル・フレーム補間、AdditiveはNyquist超過partialを除外。FMはエイリアスを抑える品質モードを設ける。内蔵WTは自作または許諾済み素材。レイヤー共通フィルター：LP/HP/BP/Notch、12/24dB/oct、cutoff、resonance、drive、key tracking。独立したAMP ADSRとFilter ADSR（attack/decay/release 1ms〜120sを目安、対数UI、カーブ可変）。

- 16/32/64音の選択、初期32音。1 MIDIノートで有効レイヤーを発音。レイヤー間でノートIDを共有する。unison最大8を暫定上限とし、CPU制限を設ける。
- Note On/Off、同音再打鍵、CC64、CC1、Pitch Bend、Channel/Poly Aftertouch、All Notes Off、All Sound Off対応。MPE/Note Expressionは対応ホストで後期実装。発音イベントはサンプルオフセットを尊重。
- ボイススティールはリリース中かつ小音量のボイスを優先し、短いフェードでクリックを抑える。ノートオフで共有FXテールを切らない。
- Chord Smoothing：オプション。新規ノート群の検出窓（暫定30ms、発音自体を遅延させない）に基づき、既にノートオフした非共通音の残存リリースを短縮。押鍵・サステイン中の音を勝手に切らない。無効が初期値。共有FXテールは対象外。

## 5. 感覚的ブラウザー

音色タグは複数選択可能。分類を排他的に強制しない。

| 分類 | 初期タグ |
|---|---|
| 明暗 | Bright, Dark, Neutral |
| 温度 | Warm, Cold |
| 質感 | Soft, Hard, Smooth, Rough, Glassy, Airy, Clear, Hazy |
| 密度 | Thin, Thick, Dense, Sparse, Light, Full, Rich |
| 感情 | Happy, Sad, Nostalgic, Dreamy, Mysterious, Calm, Hopeful, Tender, Peaceful, Bittersweet, Melancholic |
| 青春感・輝き | Fresh, Innocent, Youthful, Sparkling, Shimmering, Glowing |
| 用途 | Verse, Pre-Chorus, Chorus, Bridge |
| 存在感 | Background, Support, Featured |
| 動き | Still, Flowing, Evolving, Pulsing, Swirling, Gentle |
| 空間 | Wide, Narrow, Near, Distant, Floating, Grounded, Intimate, Deep, Open |
| 素材 | Organic, Metallic, Digital, Analog |
| 雰囲気 | Cinematic, Ethereal, Cosmic, Fantasy |

タグは0〜100の重み付きメタデータとして保存、初期のタグ一致閾値は60。AND検索を初期値にし、OR切替、除外タグ、名前検索、お気に入り、ユーザー/Factoryフィルタ、試聴、類似音色検索を提供。類似度は正規化した属性ベクトルの距離で計算（欠損値は区別）。選択タグとの適合度で順位付けし、完全一致がない場合の近似候補は明示する。タグは聴感の主観的記述であって物理量ではない。編集後のタグを自動断定せず、ユーザーが修正できるようにする。

Sound Explorer（後期）：選択タグと実用的なBackground/Support制約（初期有効）から許容範囲内の合成パラメータ・レイヤーバランス・Motion/FX/Spaceテンプレートをルールベースで生成し、8候補を試聴。seed固定、パラメータ/レイヤーロック、再生成、保存、Undo。音量差を抑え、危険なfeedbackや共鳴を制限。外部生成AI不要。タグと聴感の一致は人による試聴で調整する。

## 6. マクロと編集

Simple画面は4マクロを常時表示し、追加4マクロは展開する（合計8）。初期名称は既存シリーズ準拠のBrightness、Attack、Release、Character、追加枠の例はPresence、Sparkle、Motion、Air。Presenceは初期ファクトリーパッチで常時表示枠に割り当ててもよい。各プリセットは名称・範囲・複数ターゲットへの深さ・カーブ・極性を変更可能。ユーザーが再割り当てできる。FX画面はSpace、Shimmer、Width、Depth、Movement、Texture、Warmth、Echoの8マクロを別バンクとして扱う。両バンクは合計16の独立した安定IDを持つ（以前の8個案を拡張する暫定決定）。同じ対象への複数割当はMod Matrixで合成し、意味の重複をプリセット設計で避ける。

Presence、Sparkle、Crystal、Warmthの意味・割当・品質基準は `PRESET_DESIGN.md` を参照。専用マクロは既存8枠を利用し、追加の固定IDを増やさない。

XY Pad 2個（4軸）を任意ターゲットにアサイン。ドラッグ、軸名変更、ホストオートメーション、モジュレーション入力に対応。Simple/Advancedは同一エンジン・同一状態で、切替による音色変化は禁止。

## 7. Space Designer

通常ステレオのみ。レイヤー別Pan、Width、Depth、Elevation、Diffusionと、全体のPan、Width、Depth、Elevation、Diffusion、Size、Motion、Low Monoを装備。Depthは高域減衰・直接音/残響バランス・初期反射を連動（共有リバーブへの依存関係を明示）。Elevationは低域の重み、Air、倍音、帯域別幅を限定的に連動。Depth/Elevationは中立値で透明、音量変動を抑える。実際の高さの知覚は保証しない。

- M/S：M=(L+R)/2、S=(L-R)/2、Sにwidth係数、L'=M+S'、R'=M-S'。0%=mono、100%=原幅、200%=最大拡張。純モノ信号の幅はM/Sだけでは増えないため、必要に応じて別のdecorrelatorを使用。
- 4帯域Imager：初期クロスオーバー120Hz/600Hz/3kHz、変更可、順序制約あり。位相整合したクロスオーバーで中立時の周波数特性を検証。帯域ごとにwidth、mono、gain、solo。Low Monoは低域のSideを抑制。グローバル幅と帯域幅の積に上限を設ける。
- Stereo Decorrelatorは短いall-pass/変調ディレイ等。過剰な逆相生成を避け、mono試聴・相関メーター・ベクトルスコープ・L/Rピークを表示。メーターは非RTへ間引き転送。モノ互換性の警告は音の保証ではない。
- Spaceプリセット：Intimate, Wide, Horizon, Floating, Grounded, Cloud, Deep, Surrounding, Dreamscape, Mix Ready。音色・Motion・FXを変更せず読み込み可能。必要な空間用処理は専用Spaceブロック内で完結させ、FXチェーンを勝手に置き換えない。

## 8. FXシステム

レイヤー各4、Send A/B各4、Master 8、合計32スロット。全スロット同一レジストリから選択（外部sidechain等は対応バス限定）。ドラッグによる順序変更、追加、削除、複製、個別/全体バイパス、Wet/Dry、入力/出力gain、FX単体/チェーン保存。センドでは最終出力をwetとして扱う。FX状態はボイス単位ではなくバス単位。空スロット・無音時に不要な処理を停止する。バイパスのtail spilloverは選択式。FX交換・順序変更は短いクロスフェード。Freezeは明示的解除とPanicで停止。

| 共通エンジン/分類 | 提供モード・種類 |
|---|---|
| Reverb | Room, Hall, Plate, Chamber, Cathedral, Shimmer, Cloud, Dark, Reverse, Infinite/Freeze |
| Delay | Stereo, Ping Pong, Tape, Diffusion, Multi Tap, Reverse, Pitch, Modulated |
| Modulation | Chorus, Ensemble, Dimension, Flanger, Phaser, Tremolo, Auto Pan, Vibrato, Rotary, Micro Pitch, Frequency Shifter |
| Texture | Tube Saturation, Tape Saturation, Soft Clip, Exciter, Bit Crusher, Lo-Fi, Wave Shaper, Resonator, Comb Filter, Formant Filter |
| Dynamics/Rhythm | Compressor, Limiter, Transient Shaper, Trance Gate, Volume Shaper, Sidechain Ducker, Envelope Filter |
| EQ/Spatial | Parametric EQ, Tilt EQ, Multiband Stereo Imager, Stereo Decorrelator, Mid/Side EQ, Bass Mono, Depth Designer, Vocal Space |

50種以上は派生モードを含む目標。各タイプはパラメータdescriptor（安定ID、範囲、単位、既定値、平滑化、変調可否、レイテンシ）を登録する。最低パラメータ：
- Reverb：Size, Decay, PreDelay, Damping, Diffusion, Mod Rate/Depth, Mix, Freeze（対応時）。FDN/all-passベースを第一候補。Shimmerはfeedback内ピッチ変換と減衰制御。Cloudは高密度拡散。Reverseはバッファによる因果的な逆再生風で先読みなしのモードを基本とする。
- Delay：Time L/R, Sync, Feedback, HP/LP, Mod Rate/Depth, Mix。feedbackは安定範囲へ制限。Pitchは半音、Multi Tapはtap毎の時間・gain・pan。
- Modulation：Rate/Sync, Depth, Feedback（適用時）, Stereo Phase, Mix。Texture：Drive/Amount, Tone, Mix、必要に応じoversampling。Frequency ShifterはHz指定、Pitch系とは区別。
- Dynamics：Threshold, Ratio, Attack, Release, Knee, Gain（適用時）。Gate/Shaper：テンポ同期の編集可能な最大64step/カーブ、smoothing。Sidechain：外部入力がない場合は内部テンポ同期モードまたは明示的バイパス。
- EQ：周波数、gain、Q、filter type。Vocal Spaceは1〜4kHz周辺等の可変減衰を用意し、実際のボーカル検出は初期対象外。
- **レイテンシーなし（D-076、製品仕様）。** SONOVEILはホストへレイテンシーを報告しない（常に0）。先読みや窓処理などで処理レイテンシーを持つFXは入れない（Spectral Blurは初回リリース前に削除。Limiterは先読みなしで、即時のアタック）。動的なレイテンシー変更もしない。今後、レイテンシーを持つFXを追加する場合は、この仕様の変更として改めて判断する。フィルターの群遅延、Pre-Delay、ディレイのような音としての遅れはレイテンシーではない。

複合エフェクト/チェーンテンプレート：Bloom（倍音・残響の立ち上がり）、Dissolve（拡散）、Halo（微小ピッチ/倍音/残響）、Drift（緩やかな変調）、Freeze（残響保持）。初期は既存DSP＋Motionのテンプレートとし、独立DSPへの拡張可。
FXプリセット：Frozen Air, Velvet Cloud, Endless Sky, Neon Dream, Old Memories, Ocean Floor, Crystal Garden, Silent Prayer, Pulsing Stars, Behind the Vocal。感覚タグで検索。FXのみ読み込み時、関連マクロ/変調の適用可否を表示。

## 9. モジュレーション基盤

| Source | 最大数（初期設計上限） |
|---|---:|
| LFO | 8 |
| MSEG | 8 |
| Random | 4 |
| Step Sequencer | 4 |
| Envelope Follower | 2 |
| Math | 8 |
| XY | 2 pads / 4 axes |
| Macro | 16 (2 banks) |
| MIDI / Key Track / Note Random / Voice Index / Note Expression | 固定ソース群 |

各レイヤーのAmp/Filter ADSRも変調ソース。モジュレーターはPoly/Globalのスコープと、Free/Note Trigger/Transport/One Shotの時間モードを別々に持つ。TransportはGlobalを初期値。Global Note Triggerは最初の押鍵でリセットするモードを基本とし、全ノートリトリガーも選択可。

LFO：0.001〜20Hz、テンポ同期（音符分割〜128小節、拍子対応）、Sine/Triangle/Saw/Square/S&H/Custom、phase/offset/delay/fade、ユニ/バイポーラ、voice phase offset、smoothing。Custom波形はMSEG同様の編集UIを利用可。
MSEG：最大128点、時間（秒/拍）、直線/曲線/step、snap、時間伸縮/振幅反転、loop start/end、ping-pong、sustain点、note-off release区間。点の時刻は昇順、ループの長さは正、ノートオフ時は現在値からリリースへ連続遷移。Globalの場合はゲート定義を明示。
Random：S&H、Smooth Random、bounded Random Walk、Organic Noise。rate/amount/smoothing/seed。固定seedとイベント列で再現性を確保、Transport同期モードでは位置から決定的に値を算出（履歴依存型は別扱い）。
Step Sequencer：最大64step、拍同期、値/長さ/glide、loop、リトリガー。Envelope Follower：dry layer bus/master pre-FX/外部sidechain等の定義済み観測点、attack/release/sensitivity。音声経路の循環を避けるため前ブロックまたは定義済み遅延を使用する。
Math：Add, Multiply, Min, Max, Invert, Quantize, Slew, Clamp, S&H, Lag, Curve。入力/出力スコープを検証、出力を有限範囲へ制限。

### 9.1 ルーティング

最大128ルート（性能試験後見直し）。Source、Destination、Amount（-1..1）、Polarity、Curve、Via、Smoothing、Enabledを持つ。Viaは0..1へ正規化した係数としてdepthに乗算する。対象の正規化領域で `effective = clamp(base + sum(amount * shapedSource * via), 0, 1)` を基本式とし、descriptorのマッピングで物理単位へ変換。pitch/cutoff等は知覚に合うレンジを定義。基底値はホスト・UIの値であり変調とは独立。離散的なFXタイプ/レイヤー有効化/ルーティング変更等は変調不可。Freeze等の離散操作はホストのイベントとして扱う。

Global→Global/Poly、Poly→Polyを許可。Poly→Globalは初期は禁止、後期に明示的な集約（mean/max/last-note）ノードを導入。各FXは原則Global。モジュレーター自身のrate/depth等、マクロ、XY、Mathへの変調可。Source/Via両方を含む依存グラフを非RTで構築し、循環参照を拒否、トポロジカル順序で評価。エラー時は旧グラフを保持。制御レートは暫定16サンプル間隔、必要な対象はサンプル単位補間。Pitch/AMP等の滑らかさを試験。速度が異なる処理はサンプルレート非依存にする。

### 9.2 UIとMotion

ソースのドラッグ＆ドロップでノブに割当、外周リングに変調範囲、ツールチップで全割当と深さ、リアルタイム値表示。Matrixでは並び替え/検索/フィルタ/個別無効/削除/複製。LFO波形、MSEG点、Step、XYの編集。UIは音声スレッドに直接アクセスせず低頻度のスナップショットを使用。

> **追記（2026-12-12、D-090。シリーズ共通モジュレーション M3）**: MODULATION は SOURCES / MATRIX のサブタブに分け、スクロールしない（表はページ送り。絞り込み: 検索・ソース・行き先の区分・Voice / Global、件数）。MACROS の TARGETS も同じ表で、同じ `modRoutes` を見せる。ノブの右クリックに、そのノブへのルート（マクロ系とモジュレーターを分けて）・量・極性・On・削除・追加・Matrix への移動を加える。リングは範囲・音ごとの範囲・いまの値（音声スレッドが書いた値。音ごとのルートはいちばん新しく弾いた音）を示す。ドラッグ中は置ける・置けないノブを示し、置けない組み合わせはルートを作らない（音ごとのソース → Global は作らない）。Mod Envelope の ADSR は作らず、MSEG にひな形を置く。データ・保存形式・DSP は変えない。
Motionプリセット：Still, Breathe, Drift, Bloom, Ocean, Flutter, Aurora, Seasons, Stardust, Storm, Pulse, Ascend, Dissolve, Gravity, Chaos, Orbit, Tide, Rise, Morph。Speed/Motionのマクロで全体の時間尺度と深さを調整。秒/テンポ同期の区別を維持。プリセット読み込み後は自由編集。対象が存在しないルートは警告付きで未適用として保持し、勝手に別の対象へ接続しない。

## 10. Sound Morphing

> **変更（2026-11-27、ユーザー指示、docs/DECISIONS.md D-056）**：A/B Morphは作らない。以下は記録として残す。

後期機能。A/Bに完全な音色スナップショットを保持し、0〜100%をオートメーション/マクロ/XYで変調。初期実装は独立した2エンジンの等電力クロスフェード（両者が相関する場合の音量増加に配慮）。両側でMIDI/Transportを同期し、ノートオフ/FXテールを維持する。CPU負荷を計測し品質制限を設ける。後期に同一構造の連続パラメータ補間を追加可。異なるFX/波形等の離散値は補間しない。A/B端点で元音色が再現されることを検証。

## 11. UI

`UI_GUIDELINES.md` を必須仕様とする。POLYBRISK・FMLUMEの実装済みUIを優先して、ヘッダー、フッター、ノブ、マクロ、ブラウザ、FX、変調表示、操作体系を統一する。既存コードが参照できない場合は暫定共通コンポーネントを作り、差分を記録する。色・サイズは既存実装に合わせる（暫定アクセント #80C4E1、標準1200×800、最小1000×650）。

SimpleはSoundマクロ4個を常時表示し、追加4個は展開表示。初期名称はBrightness、Attack、Release、Character（既存製品の実装を確認し必要なら調整）。FXマクロ8個は別パネル。マクロはプリセットごとに名称・割り当てを変更できる。SimpleからMotion/Space/FXプリセット、XY、Morphへアクセスできる。AdvancedはLAYERS、MODULATION、MOTION、SPACE、FX、MACROSの専用ページ。Browserは両モードから共通アクセス。Simple/Advancedは同一DSP・stateを操作し、切替で音が変わらない。

ノブ数値入力、既定値復帰、Undo/Redo、キーボードフォーカス、ツールチップ、コンテキストメニュー、HiDPI、色以外の識別手段。音色/FX/Motion/Spaceロックを用意。描画はUIスレッド、画面非表示時にアニメーション停止。共通化の設計は `COMMON_ARCHITECTURE.md` 参照。

## 12. プリセットと状態管理

Full Sound / Sound-only / Motion / Space / FX / LFO / MSEG / Random / XYを別保存可能。Full Soundは全設定、タグ、seed、マクロ、ルーティングを含む。Sound-onlyは合成と基本レイヤーミキサー、Motion/Space/FXは各領域のみを所有する。FXスロットIDとタイプIDを区別。プリセット読み込みは事前検証して原子的に適用し、Undo可能。独立プリセット間の参照は安定した論理パス＋期待タイプで解決し、欠損参照を報告。Full Soundは他ファイル参照なしで復元できる。

JSON形式（人が編集可能）、schemaVersion、uuid、kind、name、author、tags、payload。ホストstateは完全なスナップショットをシリアライズ。ロード時にサイズ/型/範囲/有限値/ID重複/循環を検証。不明フィールドは互換性方針に従い保持または無視、未知バージョンは明示エラー。ファイル保存はatomic rename。Factoryは読み取り専用、UserはApplication Support配下。検索インデックスは非RTで再構築。初期Factory目標：Full 120（Phase1は20、Phase2で40）、Motion 20、Space 10、FX 20。将来のFull 300は拡張目標。実用音色95%以上を目指し、Sound Familyと品質基準は `PRESET_DESIGN.md` に従う。実際の音質とタグは試聴確認し、件数のために未調整音色を量産しない。

```json
{
  "schemaVersion": 1,
  "uuid": "example-only",
  "kind": "fullSound",
  "name": "Frozen Horizon",
  "tags": {"Cold": 90, "Airy": 85, "Dreamy": 80, "Background": 90},
  "familyId": null, "variantRole": null,
  "payload": {
    "layers": [], "fxBuses": [], "space": {},
    "modulators": [], "routes": [], "macros": [], "xy": [], "seed": 42
  }
}
```
上記は構造例であり、有効な完成プリセットではない。実装時にJSON Schemaと実例を追加する。

## 13. リポジトリ構造（案）

```text
CMakeLists.txt
CMakePresets.json
SPEC.md
CLAUDE.md
UI_GUIDELINES.md
COMMON_ARCHITECTURE.md
PRESET_DESIGN.md
docs/ARCHITECTURE.md
docs/PRESET_SCHEMA.md
docs/DSP_TEST_PLAN.md
Source/
  PluginProcessor.*
  PluginEditor.*
  Core/                 # state, parameter descriptors, transport
  DSP/Voice/            # voice allocation, oscillators, filters, envelope
  DSP/Modulation/       # graph compiler, evaluators, sources
  DSP/FX/               # registry, buses, individual processors
  DSP/Space/            # M/S, crossover, decorrelation, meters
  Presets/              # storage, search, migration
  UI/                   # views, widgets, modulation editing
Resources/Presets/
Resources/Wavetables/
Tests/                  # unit tests and offline render tests
scripts/                # build, validation, render fixtures
```
依存関係はCore→DSP/Presets→Plugin integration→UIの順（Coreは上位に依存しない）。テスト用DSPはホストなしで実行できるようにする。

## 14. 性能・安全性

Eco/Normal/High。品質モードはunison、oversampling、リバーブ密度、FFT等に反映するが音程やテンポを変えない。NaN/Inf、denormal、feedback暴走、過大出力を防止。最終段に任意の安全リミッター（初期有効、閾値とgain reduction表示、先読みなし・レイテンシーなし）、Panic、master gain。完全無音とFreeze/テールを区別して休止。FXのtail lengthはホストへ報告し、無限残響の扱いを文書化。固定seedによるオフライン再現性をテスト。
性能の暫定検証機：M1 Max/64GB、48kHz/256 samples、Cubase。Normalで8音コード、4レイヤー、有効FX8個、変調32ルートを基準パッチとし、音声コールバックp99がブロック時間の50%未満を目標（未測定）。最大構成、複数インスタンス、長時間リリース、Freezeを別途ストレス試験。測定方法と実測値を記録、達成できない場合は品質/上限の見直しを提案し無断変更しない。

## 15. 実装順序と完了条件

| Phase | 作業 | 完了条件 |
|---|---|---|
| 0 | 既存2製品のUI調査、CMake/JUCE、Plugin shell、Core descriptor、state、テスト基盤 | AU/VST3/Standaloneビルド、ホスト認識、state往復 |
| 1 | まずVA/FMの2レイヤー、voice、ADSR、filter、基本mixer、LFO/Mod Graph基盤、Ensemble/Hall/Imager試作。聴感ゲート後に4スロットと残り方式、20プリセット | 発音・ノートオフ・サステイン・再打鍵・voice steal、無音/異常値試験、VA/FMの混合音質と下塗り用途の聴感承認 |
| 2 | Browser、重み付きタグ、Sound Family、Presence/Sparkleマクロ、XY、Simple/Advanced、40プリセット | タグ組合せ検索、Family検索・切替、マクロ/DAW再現、独立state保存 |
| 3 | Stereo Space、4band Imager、meters、Space presets | unity時の周波数特性、mono、幅/奥行き、相関計測 |
| 4A | FX registry、32slots、send、主要Reverb/Delay/Chorus/EQ/Dynamics | 順序変更、tail、並列補償、バイパスとstate復元 |
| 4B | MSEG、Random、Step、Math、Follower、全Mod UI、Motion presets | 128route、循環拒否、Poly/Global、拍同期、長周期試験 |
| 5 | 残りFX、Shimmer/Cloud、特殊テンプレート（Spectral Blurは実装後、D-076で削除） | 各アルゴリズムの音質・安定性・レイテンシ検証 |
| 6 | Sound Explorer、A/B Morph、Chord Smoothing、任意Note Expression | seed再現、端点一致、CPU検証、コード切替テスト |
| 7 | 実用プリセット拡充・楽曲内試聴、性能最適化、ホスト互換、配布準備 | Cubase VST3・AU対応ホスト別検証、auval/pluginval、署名/公証、回帰試験 |

CubaseではVST3を検証し、AUはLogic等の対応ホストまたはauvalで検証する。Phase4A/4Bは共通parameter registryを利用する。各Phase完了時に実装内容、テスト結果、未解決項目、次のPhaseを記録する。未実装機能を動くように見せるUIやダミーDSPを完成扱いしない。

## 16. 必須テスト

- Unit：パラメータ変換/クランプ、ADSR、oscillator frequency、filter安定性、M/S往復、クロスオーバー、mod graph順序・循環、MSEG loop/release、seed、preset migration/search。
- Offline render：単音/和音、長音120秒、ノートオフ、テンポ変更/拍子変更、transport seek/loop、異なるブロックサイズ、極端な共鳴/feedback、FX切替、Morph端点。クリック/alias/NaN/Inf/無音異常を検証。
- Host：Cubase VST3でプロジェクト保存再開、複数インスタンス、automation、オフライン書き出し、サイドチェーン。AUは別ホストまたはauval。pluginval利用可能なら実行。実行できない試験は未検証と明示。
- 聴感：Cold/Warm、Airy/Dense、Near/Farの差、長時間の飽きにくさ、ボーカル/ベースとの干渉、mono時の消失、スピーカーとヘッドホンでの確認。Elevationの物理定位は合格条件にしない。

## 17. 未決定事項

製品ID、既存UIとの具体的差分、最低macOS、配布/ライセンス形態、性能上限、Factoryプリセット最終数、具体的DSPアルゴリズムの品質選定。これらのうち技術的既定値は暫定提案であり、変更時は理由を記録する。製品名はSONOVEILとする。商標の正式調査は未実施。配布識別子は既存製品との衝突確認後に固定する。

## 18. 音質優先の開発ゲート

Phase 1の前半でVAとFMの2レイヤー、基本ADSR/フィルター、Ensemble/Hall/Imagerの最小試聴経路を構築する。Cold/Airy、Warm/Soft、Clear/Sparkling、Bittersweet、Thin/Intimate、Wide/Openなど最低6パッチを試聴できる状態にし、持続音の質感、コードの濁り、音量、リリースを確認する。これは後続FX基盤の試作であり、ダミーを製品実装扱いしない。ユーザーの聴感レビューを待つ段階では、未承認と記録し、独立したテスト・修正以外の大規模拡張を優先しない。Phase 1後半で残り2スロットと追加方式を実装し、20パッチへ拡張する。聴感評価は単体だけでなく、PRESET_DESIGN.mdの楽曲内テストに従う。各段階で実音声WAVを書き出せる検証手段を用意する。
