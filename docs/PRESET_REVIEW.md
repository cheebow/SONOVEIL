# プリセットの試聴レビュー記録

PRESET_DESIGN §6に基づく。状態は **候補 → 自動検証済み → 人による試聴済み → 承認済み** の順に進む。Claude Codeは人による試聴結果を記入しない（捏造しない）。

## Phase 1前半：試聴ゲート用の音色（SPEC §18）
自動検証：`sonoveil_render`（48 kHz、ブロック長256、velocity 90）。ピーク−3 dBFS以下、bright_100の定常RMSが中央値±4 dB以内、非有限値なし、DCほぼ0。全候補が合格（2026-11-25、詳細は `renders/summary.md`）。

| # | 名前 | 狙い（タグ） | 状態 | 自動検証 | 人による試聴 | 評価（1〜5、評価者・日付・環境・コメント） |
|---|---|---|---|---|---|---|
| 00 | Init | Neutral | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 01 | Frozen Glass | Cold / Airy / Glassy / Background | 人による試聴済み | ✅ 2026-11-25 | 問題なし（ユーザー 2026-11-25） | ユーザー 2026-11-25：「音色問題ないです」。点数は未記入 |
| 02 | Warm Linen | Warm / Soft / Analog / Support | 人による試聴済み | ✅ 2026-11-25 | 問題なし（ユーザー 2026-11-25） | ユーザー 2026-11-25：「音色問題ないです」。点数は未記入 |
| 03 | Morning Dew | Clear / Sparkling / Bright / Fresh | 人による試聴済み（改訂2） | ✅ 2026-11-25 | 問題なし（ユーザー 2026-11-25） | ユーザー 2026-11-25：「エレピすぎる」→ 立ち上がりの打鍵感（比率7＋速い減衰）をやめ、比率2・4の持続する煌めきに変更。改訂2を試聴し「問題ない」 |
| 04 | Distant Memory | Bittersweet / Nostalgic / Hazy / Dark | 人による試聴済み（改訂2） | ✅ 2026-11-25 | 改訂2：良い（ユーザー 2026-11-25） | ユーザー 2026-11-25：「Open Horizonとあまり違いがわからない」→ 暗く、霞んで、中央寄りに（明るさ 371 Hz、相関 0.51）。改訂2をユーザーが試聴し「良いです！」。点数は未記入 |
| 05 | Paper Moon | Intimate / Tender / Thin / Verse | 人による試聴済み（改訂2） | ✅ 2026-11-25 | 改訂2：良い（ユーザー 2026-11-25） | ユーザー 2026-11-25：「Paper Moon感がない、はかなさがほしい」→ パルス波から三角波＋サイン波へ。揺らぎを足し、上に乗る倍音が持続中に消えていくようにした。／2回目「月の煌めきみたいなのがほしい」→ 2オクターブ上のFMを3声デチューンし、うなりで瞬かせる。改訂2をユーザーが試聴し「良いです！」。点数は未記入 |
| 06 | Open Horizon | Wide / Open / Bright / Chorus | 人による試聴済み（改訂2） | ✅ 2026-11-25 | 改訂2：良い（ユーザー 2026-11-25） | ユーザー 2026-11-25：「Distant Memoryとあまり違いがわからない」→ 明るく、とても広く、FMで5度の色を加えた（明るさ 989 Hz、相関 0.16、モノラル時の損失 −2.4 dB）。改訂2をユーザーが試聴し「良いです！」。点数は未記入 |

**2026-11-25：6音色すべてをユーザーが試聴して問題なしとしたため、Phase 1前半の聴感ゲート（SPEC §18）を通過。** 状態は「人による試聴済み」。「承認済み」は、楽曲内での試聴（ボーカル・ベース・ドラムと重ねる確認）の後に付ける。

## Phase 1後半：追加の14音色（PRESET_DESIGN §5の候補名を基に）
2026-11-25 ユーザー：「似た音色が多い。動きのある音色や、FMの部分だけにアルペジオのようなものがないと、みんな似てしまう」。
→ レイヤー別のアルペジエーターとリズムゲート、ステップシーケンサーを追加し（D-028）、似ていた7音色（Winter Sun / Pale Horizon / Soft Clouds / Tender Light / Gentle Tide / Clear Sky / Evening Haze）を、動きのある音色（07, 11, 12, 14, 17, 19, 20）に作り替えた。
自動検証：全20音色が合格（ピーク−3 dBFS以下、RMSは中央値±4 dB以内）。10 msごとの音量変動の指標は、持続系が約0.2、動きのある音色が0.3〜0.9。
初回は、単音で鳴るアルペジオが5音のパッドに埋もれて刻みが聞こえなかったため、アルペジオとパッドのバランスを補正した。
2026-11-25 ユーザー（2回目）：「パッドというより、アルペジオ音色に聞こえる。あくまでもパッドで、アルペジオはうっすらと」。
→ パッドを主役に戻した。アルペジオは柔らかく、ゲートは浅く、シーケンスは小さくした。動きの指標（dry）は、補正前の0.6〜0.9から0.23〜0.34になった（持続系は約0.2）。
2026-11-25 ユーザー（3回目）：「まだアルペジオがデカすぎる」。Starlit ArpのLayer Bを −12.2 dB にしたスクリーンショットで「このくらいでいい」と提示された。
→ これを基準にした：単音のアルペジオはパッドのレイヤーより約3 dB下、和音の刻み（Glass Chords）は約10 dB下。ゲートの深さは25%。ユーザーの設定値での動きの指標は0.22で、パッドと同じ。
2026-11-25 ユーザー（4回目）：「Pulse Garden、Heartbeat Glow：この2つはただのパッドに聞こえる」（ゲートの深さ25%の版）。
→ パッド（A）にはゲートをかけず、1オクターブ上の層（B、パッドより約3 dB下）にだけ深さ100%のゲートをかける構成に変えた。アルペジオと同じ考え方。
2026-11-25 ユーザー（5回目）：「だいたい良いと思いますが、人間、こんなふうに音色を一気に与えられても判断できません」。
→ 試聴の依頼の仕方を改める（少数ずつ、聴く観点と比較対象を添える）。今の20音色は「だいたい良い」として候補のまま保留する。個別の試聴は、楽曲内での試聴（PRESET_DESIGN §6）を行うときに、まとめて少数ずつ行う。

| # | 名前 | 狙い（タグ） | 構成 | 状態 | 自動検証 | 人による試聴 | 評価 |
|---|---|---|---|---|---|---|---|
| 07 | Starlit Arp | Sparkling / Pulsing / Fresh / Chorus | VA FM(arp) | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 08 | Golden Dust | Sparkling / Glowing / Warm / Support | VA Noise | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 09 | Velvet Stars | Soft / Shimmering / Dreamy / Background | WT FM ＋lfo2 | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 10 | Silent Snow | Cold / Calm / Background / Still | Add Noise | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 11 | Raindrop Steps | Flowing / Calm / Sparkling / Background | WT FM(arp) | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 12 | Pulse Garden | Pulsing / Chorus / Hopeful / Bright | VA(gate) FM | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 13 | Fading Aurora | Evolving / Ethereal / Cinematic / Shimmering | WT FM ＋lfo1 | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 14 | Glass Chords | Glassy / Pulsing / Clear / Pre-Chorus | VA FM(arp) | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 15 | Quiet Bloom | Evolving / Soft / Bridge / Tender | VA FM | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 16 | Blue Veil | Mysterious / Cold / Hazy / Background | WT ＋lfo1 | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 17 | Tide Sequence | Flowing / Pulsing / Evolving / Support | VA ＋seq1 | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 18 | First Light | Fresh / Innocent / Bright / Pre-Chorus | Add FM | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 19 | Music Box Dream | Innocent / Dreamy / Sparkling / Fantasy | Add FM(arp) | 候補 | ✅ 2026-11-25 | 未実施 | — |
| 20 | Heartbeat Glow | Warm / Pulsing / Tender / Bridge | VA(gate) FM | 候補 | ✅ 2026-11-25 | 未実施 | — |

## Phase 2：Sound Family（7 Family、追加20音色）

> **2026-11-27：この20音色はユーザー指示で削除した（docs/DECISIONS.md D-055）。以下は記録として残す。**
`scripts/make_families.py` で、既存の音色の骨格（方式、比率、音程）を保ったまま、Soft / Bloom / Open / Tender のバリエーションを作った。全40音色（Initを除く）が自動検証に合格（2026-11-25）。
試聴は、Familyごとに4音色ずつ、元の音色と比べながら行う（1回目はFrozen Glass。`renders/_review/01_Frozen_Glass_family/`）。

| Family | 元の音色（役割） | 追加 | 状態 |
|---|---|---|---|
| Frozen Glass | Frozen Glass（open） | Soft / Bloom / Tender | 候補。1回目（2026-11-26）：「違いはあるが、聴き比べないとわからない」→ 変化幅を拡大。2回目：「違う音色に聞こえる。もう少し違ってもいい」→ さらに拡大。3回目：「良い感じです」→ **人による試聴済み**（2026-11-26） |
| Warm Linen | Warm Linen（soft） | Bloom / Open / Tender | 1回目：「良い感じです」→ **人による試聴済み**（2026-11-26） |
| Paper Moon | Paper Moon（tender） | Soft / Bloom / Open | 候補 |
| Open Horizon | Open Horizon（open） | Soft / Bloom / Tender | 候補 |
| Velvet Stars | Velvet Stars（soft） | Bloom / Open / Tender | 候補 |
| Distant Memory | Distant Memory（bloom） | Soft / Open / Tender | 候補 |
| Starlit | Starlit Arp（open） | Soft / Tender | 候補 |

試聴の観点（PRESET_DESIGN §6）：コード適性、低音量での適性、主旋律を邪魔しないか、低域、高域と煌めき、リリース、Motion、ステレオとモノラル、実用性。3以上で暫定合格、1〜2があれば要修正。

試聴の方法：
- WAV：`build/Release/sonoveil_render_artefacts/Release/sonoveil_render renders` を実行すると `renders/<NN 名前>/` に出力される（`*_dry.wav` はEnsembleとHallなし）。
- DAW / Standalone：ヘッダーの `<` `>` か、プリセット名のメニューで切り替える。

### 2026-11-26 Family変化幅の拡大
1回目の試聴でユーザーから「多少の違いはあるけど、似ている。聴き比べないとわからないレベル」との指摘があった。このため `scripts/make_families.py` を変更し、各役割で複数の要素を同時に大きく動かすようにした。全Family（20音色）を再生成している。
- Soft：
  - カットオフ×0.35、レゾナンス0。
  - アタックを+1秒以上、リリースを×1.5。
  - FM/Additiveレイヤーを−8 dB。
  - Hallを暗く、Ensembleを+15。
- Bloom：
  - カットオフ×0.2から、フィルターエンベロープ+3（アタック4秒）で開く。
  - FMの倍音はアタック4秒、index×1.6、レイヤー+2 dB。
  - Hallを+8、残響時間を+2秒。
- Open：
  - カットオフ×2.5。
  - VAのunisonを+2、spreadを+35、detuneを×1.4。
  - 幅を140、Hallを+10、Hallを明るく。
- Tender：
  - unisonを2以下、detuneを×0.5、driftを+30。
  - 幅を60（ほぼ中央）、Hallを−15、残響時間を×0.6、Ensembleを0。
  - アタックを×0.5、ベロシティ感度を55。

Frozen Glassの計測値（bright_100、wet）：
| 音色 | 明るさ | RMS | 左右の相関 |
|---|---|---|---|
| 元 | 819 Hz | −20.0 dB | 0.50 |
| Soft | 425 Hz | −22.6 dB | 0.26 |
| Bloom | 859 Hz（時間で変化） | −19.9 dB | 0.35 |
| Tender | 571 Hz | −22.2 dB | 0.98 |

自動チェックの不合格は0件。他のFamilyは未試聴。

### 2026-11-26 さらに拡大（2回目の試聴後）、音量合わせ
2回目の試聴でユーザーから「違う音色に聞こえる。もう少し違ってもいい」との回答があり、変化幅をさらに広げた。
- Soft：カットオフ×0.25、煌めきのレイヤーを−12 dB、アタックを+1.5秒、Hallをより暗く。
- Bloom：カットオフ×0.12から、フィルターエンベロープ+4（アタック5秒）で開く。FMのindexを×2、Hallを+12、残響時間を+3秒。
- Open：カットオフ×3.5、unisonを+3、spreadを+45、detuneを×1.7、幅135、煌めきのレイヤーを+5 dB。
  - 幅は160でも試したが、L/R相関が負になりモノラル互換が崩れたため135にした。
- Tender：unisonを1、driftを+45、幅60、Hallを−20、残響時間を×0.45、アタックを×0.35、ベロシティ感度を65。
  - 結果はほぼモノラルになった（相関1.00）。

音量の合わせ方：
- 音量差で音色の判断がぶれないよう、`scripts/calibrate_family_levels.py` を追加した。
  - Familyの元の音色を基準に、全レイヤーのレベルで派生音色の音量をそろえる。
  - 目標はSoftが−2 dB、Tenderが−1 dB、その他が±0 dB。ピークは−4 dBFS以下に抑える。
- 補正値は `scripts/family_level_trim.json` に書き出し、`make_families.py` が読み込む。
- Velvet Stars Bloomだけはピークの上限に当たり、基準より約−1.8 dBになっている。

全プリセットのレンダリングで、自動チェックの不合格は0件。

## Phase 7：追加の20音色（候補）

`scripts/make_factory_p7.py` で生成（D-059）。PRESET_DESIGN §5の主カテゴリのうち、最初の20音色で足りない分を埋める：基本アナログ5、透明感・煌めき1、暖かい・柔らかい4、切ない・叙情的4、薄い・空気感3、自然な時間変化2、特殊1。バリエーション音色は作らない（D-055）。

自動検証（2026-11-27、`sonoveil_render`、全フィクスチャ）：
- bright_100の定常RMSは全20音色で−19.3 dBFS（中央値にそろえた）。標準の和音（bright / sad / develop / 180 BPM / rootless）でのピークは−3.7 dBFS以下。
- 全41音色×8フィクスチャ×wet / dryで、非有限値0、DCほぼ0、ピーク−1 dBFS超えなし（Initを除く）。
- 低域のL/R相関は最小0.20（Silk Strings）、モノラル時の損失は最大−2.2 dB（同）。
- Thin Air / Paper Lantern / Morning Mistは、ハイパスを音程に追従させた（キートラック100 %）。固定のハイパスでは、低域を削った分を持ち上げた音量が高音域でそのまま出て、C6の和音でピークが+2〜+5 dBFSになったため。
- 曲の中（`sonoveil_render --song`）でのPADの音量は−19.0〜−20.0 dBFS。

**2026-11-29 修正（D-062）**：この20音色は、2つ目のレイヤーの設定を書いていたのに、オンにする指定がなく鳴っていなかった（下の「構成」の2つ目の方式が無音だった）。オンにして音量を中央値に合わせ直した。音が変わったので、これ以前の計測値は使えない。人による試聴は、下の Thin Air だけ（2026-11-29）。

| # | 名前 | カテゴリ | 狙い（タグ） | 構成 | 状態 | 人による試聴 |
|---|---|---|---|---|---|---|
| 21 | Winter Sun | 基本アナログ | Analog / Bright / Warm / Chorus | VA（saw×4）＋FM | 候補 | 未実施 |
| 22 | Soft Clouds | 基本アナログ | Soft / Calm / Verse / Background | VA（pulse＋tri）＋FM | 候補 | 未実施 |
| 23 | Pale Horizon | 基本アナログ | Hopeful / Pre-Chorus / Evolving | VA（フィルターが遅れて開く）＋FM | 候補 | 未実施 |
| 24 | Silk Strings | 基本アナログ | Smooth / Warm / Full / Support | VA（saw×6）＋VA sub、Tape Saturation | 候補 | 未実施 |
| 25 | Clear Sky | 基本アナログ | Bright / Fresh / Clear | VA（saw＋1オクターブ上のpulse）＋FM、Tilt EQ | 候補 | 未実施 |
| 26 | Silver Lining | 透明感・煌めき | Sparkling / Clear / Hopeful | VA（tri）＋FM（比5、減衰） | 候補 | 未実施 |
| 27 | Tender Light | 暖かい・柔らかい | Tender / Soft / Intimate / Verse | VA（tri＋sine）＋FM | 候補 | 未実施 |
| 28 | Amber Room | 暖かい・柔らかい | Warm / Intimate / Organic | Additive＋VA sub、Tube Saturation | 候補 | 未実施 |
| 29 | Hearthside | 暖かい・柔らかい | Warm / Thick / Grounded | WT＋VA（1オクターブ下） | 候補 | 未実施 |
| 30 | Soft Wool | 暖かい・柔らかい | Warm / Soft / Hazy | VA＋Noise（brown） | 候補 | 未実施 |
| 31 | Evening Haze | 切ない・叙情的 | Hazy / Nostalgic / Bittersweet | VA（drift大）＋FM、Tape Saturation、Tape Delay | 人による試聴済み | 問題なし（ユーザー 2026-11-27、曲の中、PAD −12 dB、`20_Song_new_1`） |
| 32 | Faded Letter | 切ない・叙情的 | Melancholic / Tender / Bridge | WT（Vocal）＋FM | 候補 | 未実施 |
| 33 | Last Train | 切ない・叙情的 | Distant / Nostalgic / Thin | VA（細いpulse）＋FM、Depth 50、Tilt EQ | 候補 | 未実施 |
| 34 | Rain Window | 切ない・叙情的 | Sad / Intimate / Verse | Additive（奇数倍音）＋Noise | 候補 | 未実施 |
| 35 | Thin Air | 薄い・空気感 | Thin / Airy / Light | VA（tri、ハイパス）＋Noise | 人による試聴済み | 問題なし（ユーザー 2026-11-29。2つ目のレイヤーを鳴らし、音量を+8.9 dB補正した版。薄すぎないかを確認） |
| 36 | Paper Lantern | 薄い・空気感 | Light / Innocent / Floating | Additive（オクターブ）＋FM（2オクターブ上） | 候補 | 未実施 |
| 37 | Morning Mist | 薄い・空気感 | Airy / Floating / Ethereal | WT（Glass、ハイパス）＋Noise | 候補 | 未実施 |
| 38 | Gentle Tide | 自然な時間変化 | Flowing / Calm / Evolving | VA＋FM、LFOでフィルターとFMの量 | 候補 | 未実施 |
| 39 | Drifting Leaves | 自然な時間変化 | Evolving / Organic / Gentle | VA（PWM）＋Additive（わずかに非調和） | 候補 | 未実施 |
| 40 | Distant Signal | 特殊・実験的 | Mysterious / Cosmic / Cinematic | FM（比1.41）＋Noise（音程付き）、Diffusion Delay | 人による試聴済み | 問題なし（ユーザー 2026-11-27、曲の中、PAD −12 dB、`20_Song_new_1`） |

## Phase 7：FXプリセット10個とMotion 1個（候補）

`tools/make_fx_presets.py`（F11〜F20）、`scripts/make_motion_presets.py`（M20 Glimmer）。自動検証は `docs/IMPLEMENTATION_STATUS.md` の7-4。

| 種類 | 名前 | 狙い | 状態 | 人による試聴 |
|---|---|---|---|---|
| FX | Morning Light | 短く明るいPlate、かすかなエコー | 候補 | 未実施 |
| FX | Soft Focus | 高域を丸め、ゆっくりしたDimensionと拡散 | 人による試聴済み | 問題なし（ユーザー 2026-11-28、Warm Linen、曲の中、PAD −12 dB、`21_Song_FX_1`） |
| FX | Small Room | 近く小さなRoom、少し狭く | 候補 | 未実施 |
| FX | Golden Hour | Tubeの色、Ensemble、Chamber | 候補 | 未実施 |
| FX | Distant Hills | 遠く、長いHall、低域はモノラル | 候補 | 未実施 |
| FX | Glass Hall | 明るい長いPlate、Micro Pitch | 候補 | 未実施 |
| FX | Slow Swirl | とても遅いPhaserとAuto Pan | 人による試聴済み | 問題なし（ユーザー 2026-11-28、Warm Linen、曲の中、PAD −12 dB、`21_Song_FX_1`） |
| FX | Echo Valley | 付点8分のPing Pong＋Hall | 候補 | 未実施 |
| FX | Wide Chorus | Dimension、Decorrelator、低域モノラル | 人による試聴済み | 問題なし（ユーザー 2026-11-28、Warm Linen、曲の中、PAD −12 dB、`21_Song_FX_1`） |
| FX | Cinematic Air | 長いCathedralと薄いShimmer | 候補 | 未実施 |
| Motion | Glimmer | 上のレイヤーだけが音ごとにゆっくり光る | 候補 | 未実施 |

## Phase 7-10：3〜4レイヤーの20音色（D-062）

`scripts/make_factory_p8.py` で生成。5種類×4音色：厚い重ね、オクターブの重ね、鍵盤で分ける、強さで分ける、パッド＋リズム。

自動検証（2026-11-29、`sonoveil_render`、全フィクスチャ）：bright_100の定常RMSは中央値（−19.3 dBFS）から0.1 dB以内。ピークは−3 dBFS以下。非有限値なし。L/R相関0.15未満・モノラル損失3 dB超はなし。

試聴の方針（2026-11-29、ユーザー）：「全部チェックするのは大変なので、必要なものだけ指示を仰いで。最終的には128音色まで揃えたいので、全部はコストが高すぎる」。→ 作り方ごとに不安のある音色だけを挙げて聴いてもらい、残りは計測で確認して未試聴のまま記録する。

**2026-11-29 ユーザーの試聴（7音色、21〜40の Thin Air を含む）**：「Night Drive：アルペジオが大きい。これ以外はOK」。
→ Night Drive のアルペジオ（Layer C）を −4.5 dB、FMの変調指数を 0.9 → 0.65、ディレイへのセンドを 18 → 10 % にした。レイヤー単独の計測（`sonoveil_render --layers`、bright_100、FXあり）で、アルペジオの層は RMS −37.0 → −41.6 dBFS、ピーク −19.6 → −24.3 dBFS。同じ試聴でOKだった Fireflies のアルペジオ（RMS −41.3、ピーク −26.5）とほぼ同じにした。全体の音量は変わらない（−19.3 dBFS）。修正版をユーザーが試聴し「OKです」（2026-11-29）。

参考（レイヤー単独の計測、bright_100）：アルペジオの層のRMSは、Starlit Arp −37.3、Music Box Dream −37.2、Clockwork Garden −39.1、Slow Engine −39.2、Fireflies −41.3、Night Drive（修正後）−41.6 dBFS。RMSが同じでも、暗いパッドの上で明るい音（Night Driveは2オクターブ上がりのFM、ディレイつき）は前に出て聞こえる。RMSだけで合わせない。

| # | 名前 | 種類 | カテゴリ | 構成 | 状態 | 人による試聴 |
|---|---|---|---|---|---|---|
| 41 | Deep Meadow | 厚い重ね | Analog | VA＋FM＋WT＋Noise | 人による試聴済み | 問題なし（ユーザー 2026-11-29。4層で濁らないか） |
| 42 | Crystal Canopy | 厚い重ね | Sparkle | VA＋FM＋WT＋Noise | 候補 | 未実施（Deep Meadowと同じ作り） |
| 43 | Velvet Night | 厚い重ね | Warm | VA＋VA（−1 oct）＋WT＋Noise | 候補 | 未実施 |
| 44 | Northern Lights | 厚い重ね | Special | Add＋FM＋WT＋Noise | 候補 | 未実施 |
| 45 | Twin Rivers | オクターブ | Analog | VA×2（0 / +1 oct）＋VA（−1 oct） | 候補 | 未実施 |
| 46 | Glass Tower | オクターブ | Sparkle | FM×3（0 / +1 / +2 oct） | 人による試聴済み | 問題なし（ユーザー 2026-11-29。高域が痛くないか） |
| 47 | Choir Stairs | オクターブ | Lyrical | WT×2（Vocal）＋Add（−1 oct） | 候補 | 未実施 |
| 48 | Still Water | オクターブ | Airy | Add×2＋VA（sine −1 oct） | 候補 | 未実施 |
| 49 | Ember and Frost | 鍵盤で分ける | Warm | VA（〜E4）＋Add（C4〜）＋FM（全域） | 人による試聴済み | 問題なし（ユーザー 2026-11-29。C4付近の切り替わり） |
| 50 | Split Horizon | 鍵盤で分ける | Analog | VA（〜F#4）＋WT（C4〜）＋Noise（C4〜） | 候補 | 未実施 |
| 51 | Valley Fog | 鍵盤で分ける | Lyrical | WT（〜F4）＋FM（C4〜）＋Noise | 候補 | 未実施 |
| 52 | Lantern Path | 鍵盤で分ける | Airy | Add（〜E4）＋VA（C4〜）＋FM（C4〜） | 候補 | 未実施 |
| 53 | Soft Spoken | 強さで分ける | Warm | VA＋VA（vel 80〜）＋FM（vel 105〜） | 人による試聴済み | 問題なし（ユーザー 2026-11-29。強さで層が増えるときの跳ね） |
| 54 | Rising Sun | 強さで分ける | Analog | VA＋VA（vel 75〜）＋Noise（vel 75〜） | 候補 | 未実施 |
| 55 | Glass Petal | 強さで分ける | Sparkle | Add＋FM（vel 70〜）＋WT（vel 100〜） | 候補 | 未実施 |
| 56 | Grey Morning | 強さで分ける | Lyrical | WT＋VA（vel 80〜）＋Noise | 候補 | 未実施 |
| 57 | Night Drive | パッド＋リズム | Rhythm | VA＋FM＋FM（arp）＋VA（gate） | 人による試聴済み | 2026-11-29「アルペジオが大きい」→ 修正（上記）。修正版：問題なし（ユーザー 2026-11-29「OKです」） |
| 58 | Fireflies | パッド＋リズム | Rhythm | WT＋Add＋FM（arp）＋Noise（gate） | 人による試聴済み | 問題なし（ユーザー 2026-11-29。ランダムな高い音がうるさくないか） |
| 59 | Clockwork Garden | パッド＋リズム | Rhythm | VA＋WT＋Add（arp）＋VA（gate） | 候補 | 未実施 |
| 60 | Slow Engine | パッド＋リズム | Rhythm | VA＋VA（sub）＋WT（gate）＋FM（arp） | 候補 | 未実施 |

## Phase 7-11：MotionとSpecialの20音色（D-064）

`scripts/make_factory_p9.py` で生成。Motion 10（61〜70）、Special 10（71〜80）。

自動検証（2026-11-29、`sonoveil_render`、全フィクスチャ、wet / dry）：bright_100の定常RMSは−19.3 dBFS（Old Broadcastだけ−19.5）。標準の和音のピークは−3 dBFS以下（最大 Ghost Station −3.9）。非有限値なし、DCほぼ0。L/R相関は0.39〜0.97、モノラル損失は最大−1.6 dB（Ghost Station）。既存の音色の回帰試験の値は変わっていない（基準には追加だけ）。

試聴を依頼するもの（作り方が初めてか、計測では判断できないもの）：Slow Kaleidoscope（Poly LFOで音ごとに位置が動く）、Turning Tide（押している間に7秒で開く）、Ghost Station（Frequency Shifterのうなり）、Iron Choir（Cの音に固定したResonator：ほかの調で濁らないか）、Old Broadcast（Lo-Fiのノイズとクラックル）。残りは計測だけで候補のまま。

| # | 名前 | カテゴリ | 動き / 色 | 状態 | 人による試聴 |
|---|---|---|---|---|---|
| 61 | Breathing Field | Motion | LFO（フィルター）、Random Smooth（WT）、LFO（空気の音量） | 候補 | 未実施 |
| 62 | Slow Kaleidoscope | Motion | Poly LFO×2（音ごとのWT位置とPan） | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 63 | Turning Tide | Motion | MSEG（押している間に7秒で開いて保持） | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 64 | Wandering Light | Motion | Random Walk（Pan）、Random Organic（FM）、LFO（Additiveの傾き） | 候補 | 未実施 |
| 65 | Ocean Floor | Motion | LFO（ノイズの色、フィルター）、Random Smooth（WT） | 候補 | 未実施 |
| 66 | Swaying Reeds | Motion | LFO（2層のPanを逆向きに）、LFO（傾き） | 候補 | 未実施 |
| 67 | Unfolding Petals | Motion | MSEG（16秒の往復ループ、WT位置とFM） | 候補 | 未実施 |
| 68 | Passing Weather | Motion | Random Smooth×2（2層の音量を入れ替え）、LFO（ノイズの色） | 候補 | 未実施 |
| 69 | Rotating Prism | Motion | LFO×3（WT、Pan×2）、Phaser | 候補 | 未実施 |
| 70 | Long Exhale | Motion | Step Seq（1小節ごと、グライド100 %）、LFO | 候補 | 未実施 |
| 71 | Ghost Station | Special | 整数比のFM（2）＋小さな非整数比のFM（1.41、1オクターブ上）、音程のあるノイズ、Frequency Shifter、Reverse Reverb | 人による試聴済み | 問題なし（ユーザー 2026-11-29、4回の修正後「良いです」） |
| 72 | Iron Choir | Special | Vocal WT＋Formant、金属的なFM（3.5）、Resonator（C、Octaves） | 人による試聴済み | 問題なし（ユーザー 2026-11-29。Cに固定したResonatorでも濁らない） |
| 73 | Frozen Lake | Special | 倍音のずれたAdditive、Cloud、Shimmer（D-076でSpectral BlurからCloudへ作り直し） | 候補 | 未実施 |
| 74 | Starfield | Special | FMのベル＋音程のあるノイズ（+2 oct）、Shimmer | 候補 | 未実施 |
| 75 | Undertow | Special | Comb（110 Hz）、Frequency Shifter | 候補 | 未実施（Ghost Stationの結果を受けてFrequency Shifterを弱めた） |
| 76 | Old Broadcast | Special | バンドパス、Lo-Fi（揺れ、ノイズ、クラックル）、Tape | 人による試聴済み | 問題なし（ユーザー 2026-11-29、3回の修正後「良い感じ」。ノイズとクラックルを最大、ヒス −8.4 dB、トーン8 kHz、ラジオボイスEQ） |
| 77 | Signal Bloom | Special | Reverse Delay | 候補 | 未実施 |
| 78 | Glass Machine | Special | FM（3、7）、Comb（880 Hz） | 候補 | 未実施 |
| 79 | Deep Space | Special | Cloud、Frequency Shifter、音程のあるノイズ | 候補 | 未実施（同上） |
| 80 | Hollow Moon | Special | ノイズ＋Formant（母音をLFOで動かす）、奇数倍音のAdditive | 候補 | 未実施 |

**2026-11-29 ユーザーの試聴（5音色）**：「Ghost Station ちょっと気持ち悪い」「Old Broadcast ノイズもプチプチもほとんど感じない。むしろもう少し強めてもよいのでは」「他はOK」。
- Ghost Station：Frequency Shifter（0.4 Hz、L / R逆向き、Mix 35 %）を外した。左右で逆にずれる音がうなり合うのが原因と判断した。謎めいた感じは、非整数比のFM、音程のあるノイズ、逆再生リバーブで残す。
- 同じFrequency Shifterを使う Undertow（0.15 Hz、Mix 30 %）と Deep Space（0.25 Hz、Mix 25 %）も、左右同じ向き・より遅く・薄くした（0.1 Hz / 18 %、0.12 Hz / 15 %）。この2つは聴いてもらっていない。
- Old Broadcast：Lo-Fiのノイズ 20 → 55 %、クラックル 15 → 50 %（1秒あたり約4.5回 → 約15回）、揺れ 45 → 55 %。ヒスの層を+5 dB。ノイズの量は計算上 約+9 dB。全体の音量は −19.3 dBFS に合わせ直した。
- 修正した4音色は、全フィクスチャでピーク −3 dBFS以下、相関・モノラル損失も問題なし。修正版は未試聴。

**2026-11-29 Old Broadcast（2回目）**：ユーザー「もっと強めて」（1回目の修正版を聴いて）。Lo-Fiのノイズ 55 → 100 %、クラックル 50 → 100 %（1秒あたり約15回 → 約30回）、揺れ 55 → 65 %。ヒスの層 −25 → −19 dB。Lo-Fiのノイズとクラックルはこれで上限。（このときの計測は再ビルド前の古いプリセットで測っていたので無効。工場プリセットはビルド時に組み込まれる。）

**2026-11-29 Old Broadcast（3回目）**：ユーザー「ノイズを−8.4くらいにしても良いかも。Lo-Fiのトーンも8 kHzくらい。ラジオボイス的なEQがあっても良いのかも」。ヒスの層 −19 → −8.4 dB（トリム前の値）、Lo-Fiのトーン 4.5 → 8 kHz。マスターのスロット5にParametric EQ（ローカット 300 Hz、250 Hz以下 −4 dB、1.6 kHz +5 dB（Q 1.0）、3.5 kHz以上 −10 dB）。再ビルドしてから計測：bright_100の定常RMS −19.3 dBFS、ピークは全フィクスチャで −3.5 dBFS以下（最大 low_high）、相関 0.87〜0.94、モノラル損失 −0.3 dB以内。回帰試験で変わったのはOld Broadcastだけ。修正版は未試聴。

**2026-11-29 Old Broadcast**：3回目の修正版をユーザーが試聴して「良い感じ」。人による試聴済みにした。

**2026-11-29 Ghost Station（2回目）**：ユーザー「エフェクトが強すぎて、下の音程がはっきりしない感じ」。原因は二つと判断：深い残響と、比1.41のFMが音の0.41倍の位置（基音より下）に作る成分。FMのIndex 0.6 → 0.4、Hall 24 → 17 %・5.5 → 4 s、Reverse Reverbへの送り（A / B）25 / 25 → 12 / 20 %・Decay 5 → 3.5 s・Size 70 → 55 %、低い正弦波の層 −18 → −15 dB、Width 125 → 115 %。再ビルドしてから計測：bright_100の定常RMS −19.3 dBFS、ピークは全フィクスチャで −6.4 dBFS以下、相関 0.91〜0.96、モノラル損失 −0.2 dB以内。回帰試験で変わったのはGhost Stationだけ。修正版は未試聴。

**2026-11-29 Ghost Station（3回目）**：ユーザー「ベースではなく、コードの和音がよくわからない感じ」。比1.41のFMは、和音の各音に倍音列から外れた成分を付けるので、それが互いにぶつかって和音が読めなくなる。主役の層AのFMを比2（整数比）・Index 0.45にした。非整数比の色は新しい層D（FM 比1.41、Index 0.5、1オクターブ上、−24 dB、アタック2秒）に移した。層単独の音量はA −20.3、D −37.8 dBFS（Aより約17 dB下）。再ビルドしてから計測：bright_100の定常RMS −19.3 dBFS、ピークは全フィクスチャで −5.8 dBFS以下、相関 0.91〜0.95、モノラル損失 −0.2 dB以内。回帰試験で変わったのはGhost Stationだけ。修正版は未試聴。

**2026-11-29 Ghost Station（4回目）**：ユーザー「謎めいた感じが足りない」。和音の芯（層A、整数比のFM）は変えず、色の層を強めた：層D（比1.41のFM）−24 → −17 dB、音程のあるノイズ（層B）−26 → −19 dB。Reverse Reverbへの送りをDとBに寄せた（D 45 %、B 30 %、Aは12 %のまま）。DはRandom Walk（0.12 Hz）で左右に漂い、FMのIndexがLFO（0.045 Hz、約22秒）でゆっくり変わる（どちらもMotionマクロ経由）。層単独の音量：A −20.6、D −30.5、B −51.1 dBFS。再ビルドしてから計測：bright_100の定常RMS −19.3 dBFS、ピークは全フィクスチャで −5.1 dBFS以下、相関 0.90〜0.95、モノラル損失 −0.2 dB以内。回帰試験で変わったのはGhost Stationだけ。修正版は未試聴。

**2026-11-29 Ghost Station**：4回目の修正版をユーザーが試聴して「良いです」。人による試聴済みにした。教訓：非整数比のFMを和音の主役に使うと、和音が読めなくなる。非整数比の色は小さな別の層に分ける。

## Phase 7-12：Airy / Sparkle / Lyrical / Warmの20音色（D-065）

`scripts/make_factory_p10.py` で生成。Airy 6（81〜86）、Sparkle 5（87〜91）、Lyrical 5（92〜96）、Warm 4（97〜100）。和音を担う層のFMはすべて整数比（Ghost Stationの教訓）。

自動検証（2026-11-29、再ビルドしてから `sonoveil_render`、全フィクスチャ、wet）：bright_100の定常RMSは全音色 −19.3 dBFS。ピークは全フィクスチャで −4.2 dBFS以下（最大 Open Field）。非有限値なし。L/R相関は0.34〜0.99（最小 Bright Morning）、モノラル損失は最大 −1.7 dB（Diamond Dust、Bright Morning）。レイヤー単独の音量（`--layers`）で、ほとんど聞こえない層を上げた：Cotton Breezeの息 −27 → −21 dB、High Altitudeの風 −29 → −24 dB、Window Lightの息 −30 → −15 dB、Summer RainのFMの雫 −21 → −14 dB（いずれもトリム前の値）。既存の音色の回帰試験の値は変わっていない（基準には追加だけ）。

試聴を依頼するもの（初めて使う作り方か、計測では判断できないもの）：Window Light（狭い音像で使いやすいか）、Breath of Dawn（ノイズの母音が自然か）、Summer Rain（2オクターブ上の雫が耳に痛くないか）、Bright Morning（Exciterと広い音像、前に出すぎないか）、Honey Glow（Tubeの歪みが濁らないか）。残りは計測だけで候補のまま。

| # | 名前 | カテゴリ | 作り | 状態 | 人による試聴 |
|---|---|---|---|---|---|
| 81 | Cotton Breeze | Airy | ハイパスしたSaw、ピンクノイズの息（LFOで出入り） | 候補 | 未実施 |
| 82 | High Altitude | Airy | 少ない倍音のAdditive、高い風のノイズ | 候補 | 未実施 |
| 83 | Feather Drift | Airy | 高めのWT（LFO、Random WalkのPan）、Plate | 候補 | 未実施 |
| 84 | Window Light | Airy | 細いPulse、息のノイズ、**幅60 %の狭い音像** | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 85 | Breath of Dawn | Airy | Sine＋Tri、**ノイズをFormant（レイヤーFX）で母音に** | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 86 | Open Field | Airy | ハイパスしたTri、Additive、Diffusion Delay | 候補 | 未実施 |
| 87 | Sugar Glass | Sparkle | Saw＋FMのベル（比4、減衰） | 候補 | 未実施 |
| 88 | Summer Rain | Sparkle | Glass WT＋2オクターブ上のFMの雫（比2）、Shimmer | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 89 | Diamond Dust | Sparkle | 28倍音のAdditive、FM（比3）、Exciter | 候補 | 未実施 |
| 90 | Bright Morning | Sparkle | Saw＋Pulse（4ボイス）、FM（2:3）、**Exciter**、幅125 %（相関0.34〜0.49） | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 91 | Prism Light | Sparkle | Glass WT、Micro Pitch、Shimmer | 候補 | 未実施 |
| 92 | Old Photograph | Lyrical | Saw（Drift 30）、Tape、Chorus | 候補 | 未実施 |
| 93 | Autumn Letter | Lyrical | エレピ風FM（比1）＋Pulse、幅80 % | 候補 | 未実施 |
| 94 | Quiet Farewell | Lyrical | ストリングス風Saw（遅いアタック）、上のSine | 候補 | 未実施 |
| 95 | Twilight Song | Lyrical | Saw＋Vocal WT（LFO） | 候補 | 未実施 |
| 96 | Far Away Home | Lyrical | Saw＋Tri、Additive、Tape Delay | 候補 | 未実施 |
| 97 | Honey Glow | Warm | Tri＋Saw、Sine、**Tube** | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 98 | Wool Blanket | Warm | 暗いSaw（LP 800 Hz）、Sine＋Triのサブ | 候補 | 未実施 |
| 99 | Candle Hour | Warm | FM（比2）＋Pulse、Tape | 候補 | 未実施 |
| 100 | Sunday Kitchen | Warm | Pulse×2＋オルガン風Additive | 候補 | 未実施 |

**2026-11-29 ユーザーの試聴（5音色）**：Window Light、Breath of Dawn、Summer Rain、Bright Morning、Honey Glow とも「問題なし」。人による試聴済みにした。残りの15音色は計測だけで候補のまま。

## Phase 7-13：101〜128の28音色（D-066）

`scripts/make_factory_p11.py` で生成。これで工場のFull Soundは128（＋Init）、全8カテゴリが16音色。

自動検証（2026-11-29、再ビルドしてから `sonoveil_render`、全フィクスチャ、wet）：bright_100の定常RMSは全音色 −19.3 dBFS。ピークは全フィクスチャで −4.2 dBFS以下（最大 Starlight Choir）。非有限値なし。L/R相関は0.40〜0.97（最小 Silk Air）、モノラル損失は最大 −1.5 dB。リズムの層とパッドの差（`--layers`）は −9〜−21 dB で、承認済みのNight Drive（−10.3）とFireflies（−22.0）の範囲。既存の音色の回帰試験の値は変わっていない（基準には追加だけ）。

計測で直したもの：Cloud Walk（低音と高音を同時に弾くとピーク −1.5 dBFS → ハイパスを400 Hz・キートラック60 % → 220 Hz・0 %にして持ち上げを +8 → +3 dBに。−5.2 dBFS）、Vintage Strings（相関0.2〜0.3 → Ensemble 55 → 40 %、幅122 → 108 %。0.51）、Shifting Sandの砂のノイズ（層単独 −50 → −42 dBFS）、Morse Gardenの裏拍のノイズ（−60 → −50 dBFS）、Evening Trainのゲートの層（−3 dB、パッドとの差 −6.2 → −9.1 dB）。

試聴を依頼するもの（初めて使う作り方か、計測では判断できないもの）：Velvet Pulse（PWMの揺れ）、Vintage Strings（Ensembleの量）、Frozen Moment（離した後に長く残る残響が邪魔にならないか）、Bowed Glass（小さな非整数比の層で和音が濁らないか）、Morse Garden（崩したゲートのパターン）。残りは計測だけで候補のまま。

| # | 名前 | カテゴリ | 作り | 状態 | 人による試聴 |
|---|---|---|---|---|---|
| 101 | Brass Dusk | Analog | Saw、フィルターEnv（+1.5 oct）、Pulseのサブ | 候補 | 未実施 |
| 102 | Velvet Pulse | Analog | **PWM**（LFO 2つで2つのPulse幅）、Sine | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 103 | Vintage Strings | Analog | オクターブのSaw、**Ensemble 40 %**、EQ | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 104 | Drifting Oscillators | Analog | Saw＋Tri、Drift 45 | 候補 | 未実施 |
| 105 | Late Show | Analog | 暗いPulse＋Saw、Pulseのサブ | 候補 | 未実施 |
| 106 | Copper Sky | Analog | Saw（レゾナンス25）、LFO（フィルター） | 候補 | 未実施 |
| 107 | Chapel Warmth | Warm | オルガン風Additive、Saw | 候補 | 未実施 |
| 108 | Soft Leather | Warm | FM（比1、Index低め）、Tri、Tape | 候補 | 未実施 |
| 109 | Late Afternoon | Warm | 低めのWT、Saw、LFO（フィルター） | 候補 | 未実施 |
| 110 | Ice Bells | Sparkle | Sine＋Tri、FMのベル（比5、減衰） | 候補 | 未実施 |
| 111 | Starlight Choir | Sparkle | 高めのVocal WT、Shimmer | 候補 | 未実施 |
| 112 | Crystal River | Sparkle | 26倍音のAdditive（LFOで傾き）、Glass WT | 候補 | 未実施 |
| 113 | Rainy Station | Lyrical | Saw＋Tri、エレピ風FM（比1）、Chorus | 候補 | 未実施 |
| 114 | Lost Summer | Lyrical | Saw（Drift 25）、上のSine、Tape Delay | 候補 | 未実施 |
| 115 | Paper Boats | Lyrical | Pulse＋Tri、Additive | 候補 | 未実施 |
| 116 | Cloud Walk | Airy | Glass WT（ハイパス220 Hz）、息のノイズ、Cloud | 候補 | 未実施 |
| 117 | Silk Air | Airy | ハイパスしたTri＋Sine、ノイズ（LFO） | 候補 | 未実施 |
| 118 | Quiet Sky | Airy | Additive、Sine、風のノイズ | 候補 | 未実施 |
| 119 | Slow Carousel | Motion | Poly LFO×2（音ごとのPanとWT）、Saw | 候補 | 未実施 |
| 120 | Shifting Sand | Motion | Random Organic（フィルター）、ブラウンノイズ（LFO） | 候補 | 未実施 |
| 121 | Frozen Moment | Special | Tri＋Sine、Glass WT、**Freeze Reverb（25秒）** | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 122 | Bowed Glass | Special | Glass WT、**小さな非整数比のAdditive（1オクターブ上）**、Dimension | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 123 | Underwater Cathedral | Special | 暗いSaw、Vocal WT、遅いChorus、Cathedral | 候補 | 未実施 |
| 124 | City Lights | Rhythm | Saw、FMのアルペジオ（上行、16分）、Ping-Pong | 候補 | 未実施 |
| 125 | Morse Garden | Rhythm | Tri、**Pulseのゲート（崩したパターン）**、裏拍のノイズ | 人による試聴済み | 問題なし（ユーザー 2026-11-29） |
| 126 | Slow Waltz | Rhythm | Saw、Additiveのアルペジオ（弾いた順、8分3連） | 候補 | 未実施 |
| 127 | Dripping Light | Rhythm | Glass WT、Additiveのアルペジオ（ランダム、+2 oct） | 候補 | 未実施 |
| 128 | Evening Train | Rhythm | Sine＋Tri、Sawのゲート（8分）、FMのアルペジオ（下行） | 候補 | 未実施 |

**2026-11-29 ユーザーの試聴（5音色）**：Velvet Pulse、Vintage Strings、Frozen Moment、Bowed Glass、Morse Garden とも「問題なし」。人による試聴済みにした。残りの23音色は計測だけで候補のまま。

## Phase 5 / 6の残りの試聴（2026-11-30）

スタンドアロン版（SONOVEIL Dev、f02bac7と同じビルド）、ヘッドフォン。ユーザーの評価は「全て問題なし」。

| 種類 | 項目 | 手順 | 人による試聴 |
|---|---|---|---|
| FX Chain | Freezeの保持 | Warm Linen、MasterにChainのFreeze。和音の残響中にFreezeをOn → 離して20〜30秒 → 保持中に別の和音 → Off → もう一度On → Panic | 問題なし（音量が安定、新しい和音は混ざらない、Offで減衰、Panicで停止） |
| FX | Crystal Garden | Warm Linen、SimpleのFXプリセットで「Sound's own FX」と比較 | 問題なし。状態を「人による試聴済み」に |
| FX | Silent Prayer | 同上 | 問題なし。状態を「人による試聴済み」に |
| FX | Behind the Vocal | 同上 | 問題なし。状態を「人による試聴済み」に |
| 機能 | Chord Smoothing | Distant Memory（リリース3.5秒）、C → F → G → C をレガートで。Off / On（300 ms）、100 ms、1000 ms | 問題なし（濁りが減る、共通音と押したままの音は切れない、切り替えでノイズなし） |

## 工場音色のXY割当（2026-11-30、D-073）

工場のFull Sound 129件（Init含む）に、`scripts/assign_factory_xy.py` で機械的に割り当てた。音色ごとの調整はしていない。

| パッド | 軸 | 名前 | 動くもの | 量（候補値） | 人による試聴 |
|---|---|---|---|---|---|
| XY 1 | X | Brightness | 有効な全レイヤーのカットオフ | +0.25 | 未実施 |
| XY 1 | Y | Blend（1レイヤーの4件はCharacter） | 最初の有効レイヤーの音量を下げ、ほかのレイヤーを上げる | ∓0.12 | 未実施 |
| XY 2 | X | Width | Imagerの幅と、Space Designerの幅 | +0.4 / +0.4 | ユーザー 2026-11-30：+0.25 ではDrifting Oscillatorsで「変化が分からない」。+0.4 に上げた後は未実施 |
| XY 2 | Y | Distance | リバーブへの送り量（増える）とリバーブのトーン（暗くなる）、Space Designerの奥行き | +0.5 / −0.2 / +0.5 | ユーザー 2026-11-30：最初の割当（送り量＋プリディレイ +0.3）は「ピッチがずれて聞こえる」。プリディレイを外してトーンに差し替えた。差し替え後は未実施 |

- パッドの中央（既定値）では音が変わらない（すべてbipolar。Releaseのレンダリング回帰試験が、基準値を変えずに成功）。各音色の状態（人による試聴済みなど）は変えていない。
- XYを動かしたときの音は、どの音色も未試聴。量は候補値。
- 試聴は全件ではなく、型の違う数音色だけを想定している：2レイヤーのパッド、FMのきらめきレイヤーがある音色、アルペジオのレイヤーがある音色、1レイヤーの音色。確認するのは、Blendの向きと量（±0.12）が自然か、端まで動かしても破綻しないか。ヘッドフォン推奨。

**2026-11-30 ユーザーの試聴（XY 2、Space Designerの幅と奥行きを足したあと）**：「良い感じ」。スタンドアロン版（Release、23:44のビルド）。直前まで確認していた音色はDrifting Oscillators。どの音色で聴いたか、ほかの音色でも確かめたかは聞いていない。XY 1（Brightness / Blend / Character）と、FXマクロ Depth（Decayに差し替え後）は未試聴のまま。

**2026-11-30 ユーザーの試聴（XY 1）**：「OK」。スタンドアロン版（Release、23:44のビルド）。どの音色で聴いたか、Blend（2レイヤー以上）とCharacter（1レイヤー）の両方を確かめたかは聞いていない。量は Brightness +0.25、Blend ∓0.12 のまま確定。FXマクロ Depth（Decayに差し替え後）は未試聴のまま。

**2026-12-01 ユーザーの確認**：残っていた2点（FXマクロ Depth の差し替え後の音、Simpleの無効表示の操作＝クリックでMACROSが開く・割当を足すと有効に戻る）を伝えたあとの返答は「問題なさそうです」。どの音色で確かめたか、2点それぞれを個別に確かめたかは聞いていない。

## 0.2.0：129〜144 の 16 音色（D-097）

各カテゴリに 2 音色。`scripts/make_factory_p12.py`。**人による試聴はしていない（全部「候補」）。** 下は計測（48 kHz、ブロック 256、`sonoveil_render`。既定はベロシティ 90、ホイール 0、マクロ 50 %）。

| # | 名前 | カテゴリ | 作り | モジュレーションの使い方 | 状態 | 人による試聴 |
|---|---|---|---|---|---|---|
| 129 | Wheel Sunrise | Analog | 閉じた Saw、1 オクターブ上の Saw（小さく）、Pulse のサブ | Mod Wheel → Cutoff（log）・上の層の音量（S）・Space Width（Smoothing）。Velocity → Cutoff | 候補 | 未実施 |
| 130 | Three Tides | Analog | Saw / Pulse / 高い Tri の 3 層（左右に振る） | 層ごとに別の LFO（0.061・0.043・0.029 Hz）で音量と Cutoff。4 つ目の LFO で PWM | 候補 | 未実施 |
| 131 | Held Breath | Warm | Tri＋Saw、FM（比 2、ごく小さく） | MSEG（8 秒、Note Trigger、Sustain）→ FM の層の音量（S）・Hall の送り・Cutoff。Velocity → Cutoff | 候補 | 未実施 |
| 132 | Ember Touch | Warm | Tri＋Saw（暗く）、Saw の層（小さく）、FM のサブ、Tape | Velocity → Saw の層の音量（exp）・両層の Cutoff・FM Index。Aftertouch → Cutoff（Smoothing） | 候補 | 未実施 |
| 133 | Letter Unsent | Lyrical | Vocal WT、Sine＋Tri、Tape Delay（Send B、初めは 0） | Random Organic → Fine（±数セント、Smoothing）。Mod Wheel → Send B（log）・Cutoff を暗く | 候補 | 未実施 |
| 134 | After the Rain | Lyrical | Saw＋Tri、FM のしずく（比 4、減衰） | Velocity → FM Index（exp）。Note Random → しずくの Pan と Index。Key → しずくの音量。MSEG → パッドの Cutoff が下がる | 候補 | 未実施 |
| 135 | Vapor Trail | Airy | 高い Glass WT、帯域のノイズ、Sine、EQ（低域 −6 dB） | LFO → Space Width・Elevation。Random → ノイズ。Mod Wheel → Space Depth（遠く） | 候補 | 未実施 |
| 136 | Silk Kite | Airy | Additive、高域のノイズ、Tri のサブ、EQ、Cloud（Send B、初めは 0） | Poly LFO（音ごと）→ Pan・音量。Random Walk → Tilt。Mod Wheel → Send B（log） | 候補 | 未実施 |
| 137 | Shimmer Bloom | Sparkle | Glass WT、FM（比 3）、Sine のサブ、Shimmer（Send B） | MSEG（9 秒）→ Send B（S）・WT Position。Velocity → FM Index・音量 | 候補 | 未実施 |
| 138 | Halo Glint | Sparkle | Sine＋Tri、FM のきらめき（比 6）、Additive（小さく） | Note Random → FM Index・Pan。Key → Index（高い音ほど控えめ）。Poly LFO → FM Level。Mod Wheel → Additive の音量 | 候補 | 未実施 |
| 139 | Counter Currents | Motion | Saw、Organ WT、Additive（1 オクターブ上） | 1 つの LFO（0.031 Hz）で 2 層の音量を逆向きに。別の LFO で Cutoff と WT Position。Random で上の層 | 候補 | 未実施 |
| 140 | Long Horizon | Motion | Soft Morph WT、Saw、ノイズ | MSEG（20 秒）→ 2 層の Cutoff・WT Position・ノイズ・Space Size・Width。LFO → Pan を **Via MSEG**（開いてから揺れる） | 候補 | 未実施 |
| 141 | Pulse Lantern | Rhythm | Saw＋Tri、Pulse Sweep WT | テンポ同期の LFO（1/8、Saw、Smoothing）→ WT の層の音量・Cutoff。**Via Mod Wheel** で脈を深く。2 小節の LFO で明るさ | 候補 | 未実施 |
| 142 | Clockwork Rain | Rhythm | Sine＋Tri、Additive のアルペジオ（上下、16 分、2 オクターブ）、Ping-Pong | Step（1 小節ごと、4 段、Glide）→ アルペジオの Cutoff・Tilt。Velocity → アルペジオの音量。Mod Wheel → エコーと Cutoff | 候補 | 未実施 |
| 143 | Drowned Cathedral | Special | 暗い FM（比 2）、小さな非整数比の FM（比 3.53）、ブラウンノイズ、Cathedral（Send B） | MSEG（28 秒のループ）→ ノイズ。LFO → 残響の Tone。Random → 上の層。Mod Wheel → Space Depth・Cutoff | 候補 | 未実施 |
| 144 | Signal From Far | Special | Pulse Sweep WT（バンドパス）、音程のあるノイズ、Sine（弾いた音の高さ。D-099）、Diffusion Delay | Random → WT Position。LFO → ディレイの Feedback。Mod Wheel → Space Depth（近く）・Cutoff・Resonance | 候補 | 未実施 |

**計測の結果**

- 音量とピーク（bright_100、wet）: 定常 RMS は 16 音色とも −19.3〜−19.4 dBFS（Factory の中央値 −19.3）。ピークは −4.8〜−7.6 dBFS。全フィクスチャー（8 種 × 16 音色 = 128 本）で最大ピーク −4.8 dBFS、クリップ 0、非有限値 0、無音なし。
- 異常な発振・雑音: 10 kHz より上のエネルギーの割合は最大 0.62 %（Silk Kite の高い音。空気のノイズの層）、ほかは 0.15 % 未満。サンプル間の跳び（クリックの目安。ピークに対する比）は最大 0.36（低い音と高い音を同時に弾くフィクスチャーの高い倍音）、和音のフィクスチャーでは 0.11 以下。DC は 1e-4 未満。
- 余韻: 最後のノートオフから 1〜2 秒 / 4〜5 秒 / 5.75〜6 秒の大きさが、どれも単調に下がる（いちばん長い Drowned Cathedral で −40 / −67 / −81 dBFS、Shimmer Bloom で −41 / −79 / −96）。途中で切れるものはない。
- テンポ同期（リズムの層だけを書き出して、音量の包絡のいちばん強い周期を測った）: Pulse Lantern の脈（ホイール最大）は 100 BPM で 3.33 Hz（8 分 = 3.33 Hz）、180 BPM で 5.97 Hz（6.00 Hz）。Clockwork Rain のアルペジオは 100 BPM で 6.67 Hz（16 分 = 6.67 Hz）、180 BPM で 12.00 Hz（12.00 Hz）。
- 弾き方への反応（bright_100。ベロシティ 90・ホイール 0 との差）: ベロシティ 40 / 120 で、音量は −4.9〜−8.2 dB / +1.7〜+4.0 dB。明るさも変わるのは Wheel Sunrise（−14 % / +8 %）、Ember Touch（−12 % / +2 %、音量は −8.2 / +4.0 dB）、Clockwork Rain（−10 % / +9 %）、Shimmer Bloom（−8 % / +7 %）、Held Breath（−7 % / +5 %）。ホイール最大では Wheel Sunrise（+2.4 dB、明るさ +130 %）、Halo Glint（+1.2 dB、+68 %）、Letter Unsent（明るさ −28 %、エコー）、Vapor Trail（相関 −0.31、明るさ −18 %）、Silk Kite（相関 −0.19）、Signal From Far（明るさ +29 %）、Clockwork Rain（明るさ +17 %）、Drowned Cathedral（明るさ −7 %）。ホイールを使わない音色は 7 つ（時間かベロシティで変わる）。After the Rain のしずくは減衰が速く、この指標（定常部分の平均）にはベロシティの差が出ない。
- マクロ: 標準の 8 つの Sound マクロと FX マクロを 100 % にしたとき、12 のマクロ（Sound 8、FX の Space・Width・Depth・Movement）のうち、音色ごとに 8〜12 個で指標が動く（音量 0.5 dB、明るさ 5 %、相関 0.05 のどれか以上）。Presence（Macro 5）を 100 % にするとピークが −3 dBFS を超える音色が 11（最大 −1.3 dBFS。Three Tides）。これは標準の割り当て（層の音量を上げる）によるもので、既存の音色と同じ性質。
- 似た音色（bright_100 の帯域 × 時間の形と広がりの差。3 未満は「役割がほぼ同じ」の目安）: 新しい 16 音色の、全 144 音色の中でいちばん近い相手との距離は、最小 1.7（Ember Touch と Amber Room）、中央値 2.8。既存の 128 音色どうしは、最小 1.3、下位 10 % が 2.0、中央値 2.6 なので、既存の並びより近くはない。距離が 2 前後のもの（Ember Touch と Amber Room、Wheel Sunrise と Honey Glow 1.9）は、どちらも「何もしないときの音」が近く、違いは弾き方（ベロシティ、ホイール）で出る。**耳での確認が要る候補: この 2 つ。**
- 計測で直したもの: Vapor Trail・Silk Kite（主の層のハイパスを EQ に替えた。Brightness のマクロ 100 % で −7〜−8 dB 痩せていた）、Signal From Far（相関 0.97 → 0.83。ユニゾンと Ensemble）、Ember Touch（弱い層に Saw を混ぜ、ベロシティで明るさが変わるように）、Three Tides・Counter Currents（揺れの深さを少し下げた。Motion のマクロ 100 % のピーク）。
