# SONOVEIL ユーザーガイド

SONOVEIL（ソノヴェール）は、曲の中でコードを薄く鳴らし、場面の空気と感情を「下塗り」するための macOS 用パッド・シンセサイザーです。4 つのレイヤーと 5 種類の音源方式、16 のマクロと 2 つの XY パッド、広がりと奥行きを決める Space Designer、54 種類のエフェクト、ゆっくり形を変えるモジュレーションを備えています。単音で派手に鳴ることよりも、小さな音量で歌や主旋律の後ろに置いても、和音の輪郭と色が残ることを大切にしています。
このガイドは v0.1.2 に対応しています。

> **お読みください**: 製品の自動テストと検証ツール（auval / pluginval）は通っています。DAW での動作は、Cubase（VST3）で読み込み・発音・オートメーション・保存と復元・サイドチェーンなどを確かめ、v0.1.2 では発音・プリセットの切り替え・サイドチェーン・プロジェクトの保存と復元を確かめ直しています。Logic Pro（Audio Unit）では、開発中の版で認識・テンポ同期・保存と復元を確かめました。そのほかの DAW と、Intel Mac の実機では、まだ確かめていません。

## 1. 動作環境とインストール

### 動作環境

| 項目 | 内容 |
|---|---|
| OS | macOS 13 以降 |
| CPU | Apple Silicon。Intel Mac でも動くように作っています（Universal）が、実機ではまだ試せていません |
| 形式 | Audio Unit（Logic Pro など）、VST3（Cubase など）、Standalone アプリ |
| 入出力 | MIDI 入力、ステレオ出力。任意で外部サイドチェーン入力（ステレオ。DAW が対応している場合） |
| サンプルレート | 44.1〜192 kHz（自動テストで確認） |
| レイテンシー | 0（DAW が補正する必要のある処理の遅れはありません） |

出力は通常の 2ch ステレオです。バイノーラルや立体音響の形式には対応しません。Cubase は Audio Unit に対応していないため、Cubase では VST3 を使います。ライセンスは GNU AGPL v3.0 です。

### インストール

[GitHub のリリースページ](https://github.com/cheebow/SONOVEIL/releases/latest)からインストーラー（`.pkg`）をダウンロードして開き、画面の案内に沿って進めてください。VST3、Audio Unit、Standalone アプリの中から、入れたいものを選べます。インストーラーは Apple の公証を受けています。0.1.1 の上からそのままインストールできます。

| 形式 | 場所 |
|---|---|
| VST3 | `/Library/Audio/Plug-Ins/VST3/SONOVEIL.vst3` |
| Audio Unit | `/Library/Audio/Plug-Ins/Components/SONOVEIL.component` |
| Standalone | `/Applications/SONOVEIL.app` |

インストール後、DAW でプラグインを再スキャンしてください。メーカー名は **CHEEBOW**、種類はインストゥルメントです。

### アンインストールとデータの保存場所

アンインストールは、上の 3 つを削除します。自分で保存したプリセットと設定も消すときは、次の 2 つも削除します。

| 場所 | 中身 |
|---|---|
| `~/Library/Application Support/SONOVEIL/Presets/User/` | 自分で保存したプリセット（`.json`） |
| `~/Library/Application Support/SONOVEIL/settings.json` | お気に入り |
| `~/Library/Application Support/SONOVEIL.settings` | Standalone アプリのオーディオ / MIDI の設定 |

User プリセットのフォルダーは、プリセットブラウザーの **Show Folder** で Finder に開けます。

## 2. クイックスタート

1. DAW でインストゥルメントトラックを作り、SONOVEIL を挿します（Standalone ならアプリを起動し、Options からオーディオ / MIDI デバイスを選びます）。
2. 画面上部のプリセット名をクリックしてブラウザーを開き、音色を選びます。`<` `>` で前後の音色に移れます。
3. 4〜6 音の和音を、ゆっくり押さえてみます。パッドは立ち上がりが穏やかなので、短く弾くより、1 小節ほど伸ばすと性格がわかります。Standalone では画面下の鍵盤（88 鍵）をクリックしても鳴ります。
4. Simple 表示の大きな 4 つのノブ（**Brightness**、**Attack**、**Release**、**Character**）を回して、曲に合わせます。中央（50 %）がその音色の基準の状態です。
5. 広がりや残響を変えたいときは、左下の **SPACE** と FX パネルの選択欄から、Space や FX のプリセットを選びます。音色そのものは変わりません。

最初の 1 曲では、ほかの楽器より 12〜18 dB ほど小さく鳴らすつもりで音量を決めると、下塗りの役割がつかみやすくなります（8 章）。

## 3. 画面全体の構成

上部のバーは常に表示されます。

| 部品 | 働き |
|---|---|
| `<` `>` | 前 / 次の Factory プリセット（端まで行くと反対の端へ戻ります）。編集中の音から移ったときも、ブラウザーの Undo で戻せます |
| プリセット名 | クリックでブラウザーを開く / 閉じる。編集すると名前の後ろに `*` が付く |
| Save | いまの音を User プリセットとして保存（名前を入れるダイアログが開きます） |
| SIMPLE / ADVANCED | 表示の切り替え。**切り替えても音は変わりません**（同じ設定を 2 通りに見せているだけです） |
| OUT | 全体の出力音量（−60〜+12 dB、既定 0 dB）。スライダーの下の 2 本の細い線は出力メーター（上が左、下が右）で、ピークが 0 dB 近くに達すると `LIMIT` と表示されます。OUT はオートメーションでき、DAW のプロジェクトに保存されます |

画面下端の行（ステータス行）には、操作の結果やエラーが短く表示されます（エラーは赤で、`!` が付きます）。何もないときは「Ready. Hover over any control for help.」と表示され、部品にマウスを置くと説明（ツールチップ）が出ます。

ウインドウの右下をドラッグすると、大きさを変えられます（1000×650 〜 2400×1600、標準は 1200×800）。Standalone では、下に鍵盤と **BEND**（ピッチベンド。上下にドラッグし、離すと中央へ戻ります）・**MOD**（モジュレーションホイール。離した位置に残り、ダブルクリックで 0）が加わります。

画面は 3 つあります。

- **Simple**: 普段使う画面。音色の印象、レイヤーの状態、Motion / Space / FX の選択、16 のマクロ、2 つの XY パッド（6 章）。
- **Advanced**: 作り込む画面。LAYERS、MODULATION、MOTION、SPACE、FX、MACROS の 6 つのタブ（6 章）。
- **プリセットブラウザー**: 音色を探す・保存する画面（5 章）。どちらの表示からも開けます。

## 4. 基本操作

### ノブの操作

- 上下にドラッグで変更、**Shift を押しながら**で微調整
- **Option を押しながらクリック**で初期値に戻す
- **ダブルクリック**で数値を直接入力（単位は付けても付けなくてもかまいません）
- **右クリック**で「Reset to default」（初期値に戻す）と「Type a value...」（数値入力）のメニュー

OUT スライダーだけは、ダブルクリックで 0 dB に戻ります。モジュレーションが掛かっているノブには、外周のリングに動く範囲が表示され、ツールチップに割り当ての一覧が出ます。

### XY パッド

点をドラッグすると、2 つのパラメーターを同時に動かせます。ダブルクリックで中央に戻ります。パッドの X と Y はそれぞれ DAW からオートメーションできます。

### マクロの考え方

マクロは、1 つのノブで複数の設定をまとめて動かす仕組みです。SONOVEIL のマクロは、**中央（50 %）がその音色の基準の状態**で、左に回すとその方向へ控えめに、右に回すと反対へ動きます。プリセットを読み込むと、マクロはすべて 50 % に戻ります。

何も割り当てられていないマクロや XY パッドは、薄く表示されます。薄いノブをクリックすると、Advanced の MACROS タブが開き、割り当てを追加できます。

### 取り消し（Undo / Redo）

プリセットブラウザーの右上にある **Undo** / **Redo** で、プリセット・Motion・Space・FX の読み込み、ヘッダーの `<` `>`、モジュレーションの割り当て、FX スロットの追加や並べ替えなどを取り消せます（最大 64 回）。**ノブを回しただけの変更は、取り消しの対象になりません**。大きく変える前に保存しておくと安心です。

## 5. プリセットの選択・保存・管理

### 収録プリセット

収録している Factory プリセットは 129 音色です。8 つのカテゴリに 16 音色ずつの 128 音色と、何もないところから作り始めるための **Init**（Saw 1 本のレイヤー、フィルター全開）です。音量・ピーク・左右の広がりは測ってそろえてあるので、切り替えても大きさが極端に変わりません。

| カテゴリ | 数 | 性格 | 例 |
|---|---|---|---|
| Analog | 16 | ずらした Saw や Pulse、アンサンブル。定番のアナログ・パッド | Open Horizon、Winter Sun、Velvet Pulse、Soft Clouds |
| Warm | 16 | 丸く柔らかい、温かい音 | Warm Linen、Tender Light、Wool Blanket、Honey Glow |
| Sparkle | 16 | 透明感、きらめく倍音 | Frozen Glass、Morning Dew、Silver Lining、Ice Bells |
| Lyrical | 16 | 切ない、懐かしい、叙情的な音 | Distant Memory、Evening Haze、Old Photograph、Quiet Farewell |
| Airy | 16 | 薄く、空気のような音。隙間を空けておきたいときに | Paper Moon、Thin Air、Silent Snow、Window Light |
| Motion | 16 | ゆっくり自然に形を変える音 | Turning Tide、Quiet Bloom、Gentle Tide、Slow Kaleidoscope |
| Rhythm | 16 | アルペジオや刻みを持つパッド | Starlit Arp、Pulse Garden、Night Drive、Music Box Dream |
| Special | 16 | 少し不思議な、映画的・実験的な音 | Ghost Station、Deep Space、Frozen Moment、Blue Veil |

音色のほかに、差し替え用の部分プリセットがあります（5 章「Motion・Space・FX の差し替え」）。Motion 20、Space 10、FX 20、FX Chain のテンプレート 5 です。

### プリセットブラウザー

![プリセットブラウザー。Brightness のタグのグループを表示し、Cold を含める条件で絞り込んだところ](../site/assets/screens/sonoveil_browser.png)

上部のプリセット名をクリックすると開きます。左が一覧、右がいまの音色の情報と操作のボタンです。一覧の行をクリックすると、その音色を読み込みます。行の左端の ★ でお気に入りに入れる / 外す（音色は切り替わりません）。見出しの横に、Factory と User の数が出ます。

| 操作 | 内容 |
|---|---|
| 検索欄 | 名前・タグ・ファミリー・説明から探す |
| All categories | カテゴリで絞り込む |
| Favorites | お気に入りだけを表示 |
| タグのグループとボタン | 左のメニューでグループ（Brightness、Temperature、Texture、Emotion、Section、Presence、Space など 12 種類）を選び、タグのボタンで絞り込む。1 回押すと含める（`+`）、もう 1 回で除く（`-`）、もう 1 回で解除 |
| AND / OR | AND: 選んだタグをすべて持つ音色。OR: どれかを持つ音色 |
| Clear | タグの選択を解除 |
| 一覧の右端の % | 選んだタグへの当てはまり具合。全部に当てはまる音色がないときは近い音色を表示し、そのことを知らせます |
| Similar Sounds | いまの音色に、タグの傾向が近い音色を近い順に並べる |
| Undo / Redo | 4 章 |
| Revert | ブラウザーを開く前の音に戻す |
| Close | ブラウザーを閉じる |

タグは、聴いた印象を 0〜100 の重みで付けたものです（物理的な量ではありません）。曲の場面で探すときは、Section グループの **Verse**（A メロ）、**Pre-Chorus**（B メロ）、**Chorus**（サビ）、**Bridge**（C メロ・落ちサビ）と、Presence グループの **Background**（背景）、**Support**（支え）、**Featured**（前に出る）が便利です。

### Explore（新しい候補を作る）

![Explore。Warm と Dreamy を含めて 8 つの候補を作ったところ](../site/assets/screens/sonoveil_explore.png)

**Explore** を押すと、選んだタグから、規則に沿って新しい音色の候補を 8 つ組み立てます。

1. タグのボタンで、目指す印象を含めます（`+`）。例: Warm と Dreamy。
2. **Generate 8** を押すと、候補が 8 つ並びます。候補の行には、レイヤーの構成と、組み合わせた Motion・Space・FX の名前が出ます。
3. 行をクリックすると、その候補を読み込みます。気に入ったら **Save As...** で保存します。

- **Practical (Background / Support)**: ON（既定）にすると、曲の下で使いやすい範囲に収めます（柔らかいアタック、明るさを抑えたフィルター、控えめなきらめきと空気、頼まないかぎりリズムのエフェクトを使わない）。もっと明るく前に出る候補がほしいときは OFF にするか、Featured を含めます。
- **Lock A〜D / Lock Motion / Lock Space / Lock FX**: ON にした部分は、いまの音色のまま候補に引き継ぎます。
- Generate を押すたびに新しい組み合わせになります。候補の音量はそろえてありますが、人が試聴した音色ではありません。

### 保存する

- 上部の **Save**: 名前を入れて、いまの音を丸ごと（Full Sound）User プリセットとして保存します。
- ブラウザーの **Save As...**: 名前と、保存する範囲（**Save as**）を選べます。

| Save as | 保存するもの |
|---|---|
| Full Sound (everything) | すべて |
| Sound only (layers, no motion) | レイヤーの音（動きは含まない） |
| Motion (LFO, sequencer, arp / gate, LFO routes) | 動き。モジュレーター、レイヤーのアルペジエーターとゲート、その割り当て |
| Space (Space Designer only) | Space Designer の設定だけ |
| FX (slots, sends, FX macro assignments) | エフェクト全体（スロット、センド、FX マクロの割り当て） |

同じ名前の User プリセットがあるときは、置き換えてよいか確認します。Factory プリセットが上書きされることはありません。保存した Motion・Space・FX は、Simple の選択欄の「User」の下に並びます。

### そのほかの管理

| 操作 | 内容 |
|---|---|
| Init... | Init の音色を読み込み、まっさらな状態から作り始める |
| Delete | 選んでいる User プリセットを削除（Factory は削除できません）。確認なしで消え、取り消せません |
| Edit Tags... | いまの音色のタグ（例: `Cold=80, Airy=65`）、Sound Family、カテゴリを編集する。残すには保存します |
| Import... / Export... | プリセットファイル（`.json`）の読み込み / 書き出し |
| Show Folder / Rescan | User プリセットのフォルダーを Finder で開く / フォルダーを読み直す |
| Sound Family の `<` `>` | 同じ Sound Family（Edit Tags で付ける、自分の音色のまとまり）の前後の音色へ移る。Factory の音色には付いていません |

> **Delete は確認なしで実行されます**: ボタンを押すと、確認の画面は出ずに、選んでいる User プリセットのファイルがすぐに消えます。Undo でも元に戻せません。押す前に、ブラウザーで選んでいる音色が消したいものかを確かめてください。残しておきたい音色は、先に **Export...** でファイルに書き出しておくと安心です（DAW のプロジェクトに保存した音は、プリセットを消しても変わりません）。

DAW のプロジェクトには、プリセット名だけでなく**すべての設定**が保存されます。プリセットファイルを消しても、プロジェクトの音色は変わりません。

### Motion・Space・FX の差し替え

SONOVEIL では、音色を選んだあとで、**動き（Motion）**、**広がり（Space）**、**エフェクト（FX）**だけを別のプリセットに差し替えられます。Simple 表示の左下の **MOTION** と **SPACE**、FX パネルの右上の選択欄から選びます。「この音で、もっと遠くに」「この音で、動きは止めて」が 1 回の選択でできます。

- いちばん上の「Sound's own ...」を選ぶと、その音色本来の設定に戻ります。
- 音色（Full Sound）を読み込み直すと、3 つとも「Sound's own」に戻ります。
- **Motion** は、モジュレーター（LFO、MSEG、Random、Step など）とその割り当てに加えて、**レイヤーのアルペジエーターとゲートも置き換えます**。Rhythm カテゴリの音色で Motion プリセットを選ぶと、アルペジオや刻みが止まります（収録の Motion プリセットはアルペジオを持たないため）。戻すときは「Sound's own motion」を選びます。
- **Space** は、Space Designer（全体の広がり・奥行き・帯域ごとの幅）だけを置き換えます。
- **FX** は、エフェクト全体（レイヤーのインサート、Send A / B、Master、センド量）を置き換えます。横の **+ Mod** が ON（既定）なら、そのプリセットの FX マクロの割り当てと、エフェクト専用のモジュレーションも一緒に入ります。音色側のマクロ（Air など）がエフェクトを動かしていた割り当ては残りますが、行き先のエフェクトが別の種類に変わったものは止まり、ステータス行で知らせます。

| Space プリセット | 印象 |
|---|---|
| Intimate | 近く、狭く、少し乾いた音。歌のすぐ後ろに |
| Wide | 広く、低域はモノラル。中心を保ったままサビを開く |
| Horizon | 広く、少し遠い。遠くの景色のように |
| Floating | 低域を軽く、空気と高域の幅を増やす。浮遊感（実際の高さの定位ではありません） |
| Grounded | 重さを足し、空気を減らす。中心が安定 |
| Cloud | 拡散して輪郭が柔らかく、ゆっくり動く |
| Deep | ミックスの奥へ。暗く、初期反射と Hall が増える |
| Surrounding | ステレオでできる限り広く、低域はモノラルに保つ |
| Dreamscape | 空気感、拡散、漂い。ブリッジやイントロに |
| Mix Ready | 低域をモノラルに、中低域と高域を少し控える。歌とベースの場所を空ける |

収録の Motion プリセットは 20 種類です。動かない **Still**、ゆっくりふくらむ **Breathe**・**Bloom**・**Ascend**、左右や音程が漂う **Drift**・**Ocean**・**Orbit**・**Dissolve**、小さくきらめく **Stardust**・**Glimmer**、音色の色合いが移る **Aurora**・**Morph**、落ち着きなく揺れる **Storm**・**Chaos**、軽いビブラートの **Flutter**、明るさが重さへ沈む **Gravity**、テンポに合わせて動く **Pulse**・**Tide**・**Rise**、32 小節の長い周期で明暗が巡る **Seasons** があります。MOTION タブで選ぶと、名前の横に説明が出ます。

| FX プリセット | 印象 | + Mod で使えるようになるマクロ |
|---|---|---|
| Frozen Air | 冷たく澄んだ空気。遠くのオクターブのシマー | Shimmer |
| Velvet Cloud | 柔らかく温かい、濃く暗い残響の雲 | Warmth |
| Endless Sky | 長い大聖堂の残響と、続いていくエコー | Echo |
| Neon Dream | 明るいコーラス、短いプレート、8 分のピンポン・エコー | Echo |
| Old Memories | 古いテープ。揺れ、ヒス、温かいテープ・エコー | Texture、Echo |
| Ocean Floor | 高域が落ち、低く長い残響へ | Warmth |
| Crystal Garden | 明るい輪郭、軽いシマー、左右に散るエコー | Shimmer、Echo |
| Silent Prayer | 動きのない、静かな石造りの空間 | |
| Pulsing Stars | 16 分の柔らかな脈動と、8 分のエコー | Echo |
| Behind the Vocal | 中央の 2.5 kHz 付近を空け、低域をモノラルに | |
| Morning Light | 短く明るいプレートと、かすかなエコー | Echo |
| Soft Focus | 高域を和らげ、ゆっくりした揺れとぼかし | Warmth |
| Small Room | 音のすぐ周りの小さな部屋。少し狭く | |
| Golden Hour | 柔らかな真空管の色、アンサンブル、木の響き | Warmth |
| Distant Hills | 長く柔らかい残響の向こうへ下がる | |
| Glass Hall | 冷たく澄んだ、明るく長いプレート | |
| Slow Swirl | とてもゆっくりしたフェイザーと左右の漂い | |
| Echo Valley | 付点 8 分のピンポン・エコーが Hall に浮かぶ | Echo |
| Wide Chorus | サビ向けの広がり。低域はモノラル | |
| Cinematic Air | 長い大聖堂と、かすかなオクターブのシマー | Shimmer |

## 6. 各セクションの機能

### Simple 表示

普段はここだけで足ります。

![Simple 表示（音色は Deep Meadow）](../site/assets/screens/sonoveil_simple.png)

**SOUND**（左上）

- 上の 2 行に、音色のタグと説明が出ます。
- 中央の図は、いま鳴っている音の姿です。左右の広がりがステレオの幅（モノラルなら縦の線）、光の大きさが音量を表します。音が出ていないときは「play a chord」と表示されます。
- 下の **A〜D** はレイヤーの状態です。音源の名前（VA / FM / WT / Noise / Add）、音量のバー、オフなら `off`、アルペジエーターやゲートが ON なら `ARP` / `GATE` が出ます。クリックすると、Advanced の LAYERS でそのレイヤーを開きます。
- **MOTION** / **SPACE**: 動きと広がりのプリセットを選びます（5 章）。

**MACROS**（右上）: 音色のマクロ 8 つ。上の大きな 4 つが **Brightness**、**Attack**、**Release**、**Character**、下の 4 つが **Presence**、**Sparkle**、**Motion**、**Air** です。名前と割り当ては音色ごとに変えられます。収録音色での効き方は 7 章の表を見てください。

**FX**（左下）: エフェクトのマクロ 8 つ（**Space**、**Shimmer**、**Width**、**Depth**、**Movement**、**Texture**、**Warmth**、**Echo**）と、FX プリセットの選択欄、**+ Mod** スイッチ。収録音色では Space・Width・Depth・Movement が働き、残りの 4 つは FX プリセットを選ぶと働くようになります。

**XY**（右下）: 2 つの XY パッド。収録音色では次のように割り当ててあります。

| パッド | 横（X） | 縦（Y） |
|---|---|---|
| XY 1 | Brightness: 右へ動かすと明るく（全レイヤーのフィルターが開く） | Blend: レイヤーの音量バランスが変わる。多くの音色で、上へ動かすと上に重ねたレイヤー（FM の輝きなど）が増え、本体が少し引く（4 音色は Character） |
| XY 2 | Width: 右へ動かすと広く（Stereo Imager と Space Designer の幅） | Distance: 上へ動かすと遠く（残響が増え、奥行きが深く、残響が暗くなる） |

### LAYERS（Advanced）

![LAYERS タブ。レイヤー B の FM 音源を選んだところ](../site/assets/screens/sonoveil_layers_fm.png)

左の列が 4 つのレイヤー、右がいま選んでいるレイヤーの編集画面です。

- レイヤーのカード: 名前の横のスイッチで ON/OFF、波形の図、音量のスライダー。カードをクリックすると、そのレイヤーを選びます。
- **ALL LAYERS**: **Voices**（同時に鳴らせる音の数。16 / 32 / 64、既定 32。足りなくなると、古くて小さい音から置き換えます）と **Chord Smoothing**（6 章の最後）。
- 右上の **Engine**: このレイヤーの音源方式。切り替えても、ほかの方式の設定は残っています。
- 4 つの表示切り替え: **OSC**（音源）、**FILTER / ENV**（フィルターとエンベロープ）、**RHYTHM**（アルペジエーターとゲート）、**LAYER**（音程・ステレオ・鍵域・このレイヤーの空間）。

レイヤーは、1 つの鍵盤で ON のレイヤーが全部同時に鳴る「重ね合わせ」です。初期の並びは A = VA、B = FM、C = Wavetable、D = Noise ですが、どのレイヤーにもどの方式でも選べます。収録音色の多くは、A に体（VA など）、B に輝き（FM など）を置き、C・D は必要なときだけ足しています。

**5 つの音源方式**

| 方式 | どんな音か | 主な設定 |
|---|---|---|
| VA | アナログ・シンセ風。パッドの「体」 | OSC 1 / OSC 2 の Wave（Sine / Triangle / Saw / Pulse）と Pulse Width、OSC 2 の Semi / Fine、Osc Mix、Unison（1〜8）、Detune、Spread、Drift |
| FM | 澄んだ倍音、ガラスや鐘のきらめき | アルゴリズム（2>1 / 3>2>1 / 4>3>2>1 / 2>1 + 4>3 / 2+3>1。図から選ぶ）、Feedback、Unison、Detune、Spread。オペレーターごとに Ratio、Detune、Level、Index、Attack / Decay / Sustain / Release |
| Wavetable | ゆっくり形を変える響き | Table（Soft Morph / Glass / Vocal / Organ / Pulse Sweep）、Position、Frames（Smooth / Stepped）、Warp（None / Bend / Mirror）と Warp Amount、Unison、Detune、Spread |
| Noise | 息づかい、空気、風 | Type（White / Pink / Brown）、Color、Resonance、Stereo、Variation（ゆっくりした音量の揺らぎ）と Var. Rate |
| Additive | 倍音を足して作る、オルガンや笛のような澄んだ音 | Partials（16〜32）、Tilt（高い倍音の減り方）、Odd / Even、Inharmonic（倍音のずれ。鐘のような響き）、Octaves、Unison、Detune、Spread |

FM の図では、下の箱（キャリア）が聞こえる音、上の箱（モジュレーター）がつないだ先の音色を変える役目です。モジュレーターの **Index** を上げるほど、倍音が増えて明るく、金属的になります。**Ratio** は整数（1、2、3、4）なら澄んだ和音的な響き、半端な値なら鐘のような不協和な響きになります。

**FILTER / ENV**

- **Filter**: Type（LP 12 / LP 24 / HP 12 / HP 24 / BP 12 / Notch 12 / Notch 24）、Cutoff、Resonance、Drive、Keytrack（高い音ほど明るく）、Env Amount（Filter Envelope でカットオフを動かす量。マイナスにもできる）。
- **Filter Envelope** と **Amp Envelope**: Attack、Curve（立ち上がりのカーブ）、Decay、Sustain、Release。Amp には **Velocity**（弾く強さで音量が変わる度合い）もあります。図の点をドラッグしても変えられます。

**RHYTHM**

- **Arpeggiator**: Arp（ON/OFF）、Mode（Up / Down / Up-Down / Random / As Played / Chord）、Rate（1/4 〜 1/32、3 連を含む）、Octaves（1〜4）、Gate（1 音の長さ）、Swing。ON にしたレイヤーは、押さえた和音をアルペジオだけで鳴らし、ほかのレイヤーはそのまま和音を伸ばします。Chord は、押さえた和音を毎ステップまとめて鳴らします。
- **Gate**: 音量を 16 ステップのパターンで刻みます。Gate（ON/OFF）、Rate（1/8 / 1/16 / 1/32）、Steps（パターンの長さ 1〜16）、Depth、Smooth。グリッドのステップをクリックで開閉、ドラッグで描けます。

アルペジエーターとゲートはレイヤーごとに持てるので、「下のパッドは伸ばしたまま、上のレイヤーだけ刻む」ができます。どちらも DAW のテンポに合います。

**LAYER**

- **Pitch & Stereo**: Pan、Width、Transpose（±24 半音）、Fine（±100 セント）。
- **Key & Velocity Range**: このレイヤーが鳴る鍵域と強さの範囲。強く弾いたときだけ上のレイヤーを足す、真ん中の C より上だけ別の音を重ねる、といった音色に使います。
- **Space (this layer)**: Depth、Elevation、Diffusion（SPACE タブの同名の設定と同じ働きを、このレイヤーだけに）。

### MODULATION（Advanced）

![MODULATION タブ。LFO 1 と、行き先の一覧（Matrix）](../site/assets/screens/sonoveil_modulation.png)

音を時間とともに動かす「モジュレーター」を編集し、何をどれだけ動かすかを決めます。

- 左上のボタンで種類を選びます: **LFO**（8。周期的な揺れ）、**MSEG**（8。点をつないで描く形）、**Random**（4。ランダムな動き）、**Step**（4。ステップシーケンサー）、**Follower**（2。音量の変化を追う。サイドチェーン入力も使えます）、**Math**（8。ほかのモジュレーターを組み合わせる）。ボタンの数字は使っている数です。
- 左の列でモジュレーターを選ぶと、右に図と設定が出ます。LFO なら Rate、Sync と Division（テンポに合わせた長さ）、Shape、Phase、Offset、Smooth、Voice Phase、Scope（Global: 全部の音で共通 / Poly: 音ごとに別々）、Mode（Free / Note Trigger / Transport / One Shot）、Delay、Fade In です。
- 下の **MATRIX** が割り当ての一覧です（最大 128）。On、Source、Destination、Amount（行き先の範囲に対する割合。マイナスで逆向き）、Polarity（Bi: ノブの値を中心に両側へ / Uni: 片側へ）、Curve、Smoothing、複製（`+`）、削除（`x`）。検索欄と **Selected only**（選んだモジュレーターの割り当てだけ表示）、**Add...**（割り当てを追加）があります。

**ドラッグで割り当てる**: Advanced のどのタブでも、右上の **Modulate:** でソースを選び、その横のつまみをノブへドラッグすると、そのノブに 25 % で割り当てます。量は Matrix で直します。

### MOTION（Advanced）

![MOTION タブ。Motion プリセット Storm を読み込んだところ](../site/assets/screens/sonoveil_motion.png)

いま何が音を動かしているかを、一目で見る画面です。

- 左上で Motion プリセットを選べます（Simple の MOTION と同じ）。
- **WHAT MOVES**: 動いているモジュレーターごとに 1 行。動かしている先と、いまの出力の線が出ます。行をクリックすると、MODULATION タブでそのモジュレーターを開きます。
- **Speed**（25〜400 %、既定 100 %）: テンポに合わせていないモジュレーターの速さをまとめて変えます。50 % で半分の速さ（ゆっくり）、200 % で倍の速さです。テンポに同期したものは変わりません。
- **Motion**: 動きの深さ（音色のマクロ Motion と同じノブ）。

### SPACE（Advanced）

![SPACE タブ。Space プリセット Wide を読み込んだところ](../site/assets/screens/sonoveil_space.png)

最終段で、全体の広がりと奥行きを決めます。出力は通常のステレオで、Elevation は「軽さ・浮遊感の印象」を操作するもので、上下の定位を作るものではありません。

- 上の **SPACE** で Space プリセットを選べます。**MONO** を押している間は、L+R のモノラルで聴けます（確認用。保存されず、DAW には出力されません。エディターを閉じると切れます）。
- **STAGE**: 扇形の図で、音のかたまりをドラッグすると Pan（左右）と Depth（上へ動かすと遠く）、両端の点で Width を変えます。レイヤーの点（A〜D）をドラッグすると、そのレイヤーの Pan と Depth を変えます。
- 図の下のノブ: **Width**（0 % でモノラル、100 % が元の幅、200 % が最大）、**Depth**（奥行き。遠くするほど高域が落ち、直接音が減り、初期反射と Send A の残響が増える）、**Pan**、**Elevation**（プラスで低域が軽く空気が増える Floating、マイナスで重く落ち着く Grounded）、**Diffusion**（輪郭をぼかして広げる。モノラルにしたときの音量は変わらない）、**Size**（初期反射の間隔）、**Motion**（幅と位置がゆっくり揺れる）、**Low Mono**（低域の左右の広がりを抑える）。
- **METERS**: 左がベクトルスコープ（モノラルなら縦の線、広いほど横に広がる）、**CORRELATION** は左右の相関（+1 でモノラル、0 付近は無関係、マイナスは逆相でモノラルにすると音量が減る）、右が L / R のピーク。メーターの警告は目安で、モノラルでの聞こえ方を保証するものではありません。
- **BANDS**: 4 つの帯域（Low / Low-Mid / High-Mid / High。境目の初期値は 120 Hz / 600 Hz / 3 kHz）ごとの広がり。帯域をクリックして選び、上下にドラッグで幅、境目の線をドラッグで周波数を変えます。右側で選んだ帯域の Width、Gain、Mono、Solo を設定します。

### FX（Advanced）

![FX タブ。Master のチェーン（Ensemble と Stereo Imager）](../site/assets/screens/sonoveil_fx.png)

エフェクトは 32 のスロットに入ります。

| バス | スロット | 使い方 |
|---|---|---|
| Layer A〜D | 各 4 | そのレイヤーだけに掛ける（インサート）。**Send A** / **Send B** のノブで、センドへの送り量を決める |
| Send A / Send B | 各 4 | 各レイヤーから送った音に掛ける（100 % ウェット）。**Return** と **From A〜D** のノブ。Send A は Space Designer の Depth でも量が変わる |
| Master | 8 | 全体に掛ける |

- 上の列でバスを選ぶと、左の **CHAIN** にスロットが並びます。信号は上から下へ流れます。行のスイッチで ON/OFF、行をドラッグで並べ替え（一瞬音を小さくして切り替えるので、ノイズは出ません）。右クリックで複製・消去・移動、スロットのプリセットの保存と読み込み。
- **Chain**: テンプレート（Bloom / Dissolve / Halo / Drift / Freeze）や自分のチェーンを読み込む、このチェーンを保存する、FX 全体を FX プリセットとして保存する。**Bypass** はこのバスだけを通さない。
- 右の **SLOT**: 種類の選択欄（Off で空に）、エフェクトの動きの図、設定のノブ、**Mix**、**Input**、**Output**。
- 右上: **Panic**（すべての音と残響をすぐ止め、Freeze を解除）、**Bypass All**（全スロットを通さない）、**Tail Spillover**（ON なら、残響やディレイを切ったときも余韻を鳴らし切る。既定 ON）。

収録音色（Init を除く）は、Send A に Hall、Master に Ensemble と Stereo Imager を入れた構成が基本で、音色によってそこへ数種類を足しています。

| 分類 | エフェクト |
|---|---|
| 残響（10） | Hall、Room、Plate、Chamber、Cathedral、Dark Reverb、Shimmer（残響に音程を上げた響きを重ねる）、Cloud（とても濃く柔らかい）、Reverse Reverb、Freeze（残響を止めて保つ） |
| ディレイ（7） | Stereo Delay、Ping Pong Delay、Tape Delay、Diffusion Delay、Reverse Delay、Modulated Delay、Multi Tap Delay |
| 揺れ・変調（11） | Chorus、Ensemble、Dimension、Flanger、Phaser、Tremolo、Auto Pan、Vibrato、Rotary、Micro Pitch、Frequency Shifter |
| 質感（10） | Tube Saturation、Tape Saturation、Soft Clip、Exciter、Bit Crusher、Lo-Fi、Wave Shaper、Resonator、Comb Filter、Formant Filter |
| ダイナミクス・リズム（7） | Compressor、Limiter、Transient Shaper、Trance Gate、Volume Shaper、Sidechain Ducker（サイドチェーン入力、または内部のテンポで音量を下げる）、Envelope Filter |
| EQ・空間（9） | Parametric EQ、Tilt EQ、Mid/Side EQ、Vocal Space（歌の帯域を空ける）、Stereo Imager、Multiband Stereo Imager、Bass Mono、Stereo Decorrelator、Depth Designer |

どのエフェクトにもレイテンシーはありません（Limiter も先読みなしです）。

### MACROS（Advanced）

![MACROS タブ。Presence の割り当てを表示したところ](../site/assets/screens/sonoveil_macros.png)

マクロと XY パッドが何を動かすかを編集します。

- 上の **SOUND MACROS** / **FX MACROS** のノブ、または下のソースのボタン（XY 1 X〜XY 2 Y、Mod Wheel、Aftertouch、Velocity、Key、Note Random、Amp A〜D、Filter A〜D）をクリックして、編集するソースを選びます。数字の印は、割り当てている数です。
- **TARGETS**: 選んだソースが動かす設定の一覧。Amount（動かす量）、Curve（Linear / Exp / Log / S-Curve）、Polarity（Uni / Bi）、On、`x`（外す）。
- **Display name**: マクロの表示名。Simple 表示のノブに出ます（DAW には「Sound Macro 5」などの名前のまま出ます）。
- **Add Target...**: 動かす設定を追加します。

### Chord Smoothing

LAYERS の ALL LAYERS にあります（既定は OFF）。コードを持ち替えたとき、すでに離した音のうち、新しい和音にない音の余韻だけを、下の時間（30〜2000 ms、既定 300 ms）で消します。リリースの長いパッドで、前の和音の残り香が次のコードと濁るのを防ぎます。押さえている音、サステインペダルで伸ばしている音、新しい和音と共通の音（オクターブ違いを含む）、エフェクトの残響は切りません。新しい和音の発音が遅れることもありません。

## 7. パラメーターリファレンス

### マクロ（収録音色での効き方）

マクロの名前と割り当ては音色ごとに変えられます。下の表は、収録音色に共通の割り当てです。どれも 50 % が基準で、右に回すと「動き」の列の方向へ変わります。

| マクロ | 動き（右に回したとき） |
|---|---|
| Brightness | 各レイヤーのフィルターが開き、明るくなる |
| Attack | 各レイヤーの立ち上がりが遅くなる |
| Release | 各レイヤーの余韻が長くなる |
| Character | 音源ごとの色が濃くなる（VA は Detune、FM は Index、Wavetable は Position、Noise は Color、Additive は Tilt） |
| Presence | 音量が少し上がり、アタックが速まり、FM の倍音が増え、Send A の残響が減る。左に回すと、薄く、柔らかく、奥へ下がる |
| Sparkle | FM などの輝きのレイヤーの音量と倍音が増える（一部の音色はフィルター） |
| Motion | Rhythm カテゴリの 15 音色だけ: アルペジオや刻みのレイヤーの音量。ほかの音色は割り当てなし |
| Air | Send A（Hall）への送りと、Master の Stereo Imager の幅が増える |
| Space（FX） | Send A（Hall）への送りが増える |
| Shimmer（FX） | 割り当てなし（FX プリセットで使う） |
| Width（FX） | Master の Stereo Imager の幅が広がる |
| Depth（FX） | Hall の残響が長く、暗くなる |
| Movement（FX） | Master の Ensemble が濃くなり、揺れと厚みが増す |
| Texture / Warmth / Echo（FX） | 割り当てなし（FX プリセットで使う） |

### レイヤー（主な設定）

| 設定 | 範囲 | 既定 |
|---|---|---|
| Layer（ON/OFF） | Off / On | A だけ On |
| Engine | VA / FM / Wavetable / Noise / Additive | A: VA、B: FM、C: Wavetable、D: Noise |
| Level | −60〜+6 dB | 0 dB |
| Pan | −100〜+100 % | 0 % |
| Width | 0〜200 % | 100 % |
| Transpose / Fine | ±24 半音 / ±100 セント | 0 |
| Key Low / Key High | 0〜127 | 0 / 127 |
| Velocity Low / High | 1〜127 | 1 / 127 |
| Filter Type | LP 12 / LP 24 / HP 12 / HP 24 / BP 12 / Notch 12 / Notch 24 | LP 12 |
| Cutoff | 20 Hz〜20 kHz | 20 kHz |
| Resonance / Drive / Keytrack | 0〜100 % | 0 % |
| Env Amount | −5〜+5 オクターブ | 0 |
| Attack / Decay / Release | 0.001〜120 秒 | 0.01 / 1 / 0.5 秒 |
| Curve | −100〜+100 % | 0 % |
| Sustain | 0〜100 % | 100 % |
| Amp Velocity | 0〜100 % | 50 % |
| FM Ratio / Index | 0.125〜16 / 0〜8 rad | 1 / 0 |
| Arp Rate | 1/4、1/8、1/8T、1/16、1/16T、1/32 | 1/16 |
| Arp Octaves / Gate / Swing | 1〜4 / 5〜100 % / 0〜75 % | 1 / 50 % / 0 % |
| Gate Rate / Steps | 1/8、1/16、1/32 / 1〜16 | 1/16 / 16 |
| Gate Depth / Smooth | 0〜100 % | 100 % / 20 % |
| Depth / Diffusion（レイヤー） | 0〜100 % | 0 % |
| Elevation（レイヤー） | −100〜+100 % | 0 % |

### 全体の設定

| 設定 | 範囲 | 既定 |
|---|---|---|
| OUT（Output Gain） | −60〜+12 dB | 0 dB |
| Voices（Polyphony） | 16 / 32 / 64 | 32 |
| Chord Smoothing / 時間 | Off / On、30〜2000 ms | Off、300 ms |
| Space Width | 0〜200 % | 100 % |
| Space Depth / Elevation / Pan | −100〜+100 % | 0 % |
| Space Diffusion / Motion / Low Mono | 0〜100 % | 0 % |
| Space Size | 0〜100 % | 50 % |
| 帯域の境目 | 40〜500 Hz / 150〜4000 Hz / 800〜16000 Hz | 120 Hz / 600 Hz / 3 kHz |
| 帯域の Width / Gain | 0〜200 % / −24〜+12 dB | 100 % / 0 dB |
| Send A / B（各レイヤーから） | 0〜100 % | 0 % |
| Return（Send A / B） | −60〜+6 dB | 0 dB |
| Motion Speed | 25〜400 % | 100 % |
| マクロ、XY | 0〜100 % | 50 % |

## 8. 音作りの考え方

### パッドは「下塗り」

絵の下塗りのように、パッドは曲の色と空気を決めますが、前に出て主張する役ではありません。SONOVEIL の音色は、ピアノやギター、ベース、ドラム、歌が後から加わっても自然になじむように作ってあります。単体で聴いて「少し地味」くらいが、曲の中ではちょうどよいことが多いです。

- **音量**: ほかの楽器より 12〜18 dB ほど下げて鳴らしてみて、パッドを消したときに「何か寂しくなる」くらいが目安です。
- **低域**: ベースとキックの場所を空けます。左手でルートを弾かず、真ん中の C 付近から上の 4〜6 音で和音を組むと、濁りにくくなります。
- **歌の帯域**: 歌と重なる中域（1〜4 kHz あたり）が混んでいたら、**Presence** を下げるか、FX プリセット **Behind the Vocal**、Space プリセット **Mix Ready** を試します。
- **リリース**: コードが変わるたびに前の和音が濁るなら、**Release** を下げるか、**Chord Smoothing** を ON にします。

### 明るさと温度感

- **明暗**は主に **Brightness**（フィルター）で決まります。暗いほど遠く、落ち着いて、歌の邪魔をしません。明るいほど近く、華やかになります。
- **温度感**は、明るさと倍音の質で決まります。VA の Saw を少し暗くした音は温かく、FM の整数比の倍音や Additive の澄んだ倍音は冷たく透明に聞こえます。**Sparkle** を上げると冷たい輝きが、**Brightness** を下げて **Character** を控えると温かく丸い音になります。
- ブラウザーの Temperature（Warm / Cold）と Brightness（Bright / Dark）のタグで、出発点を選ぶのが近道です。

### ステレオの広がりと奥行き

- **Width** を上げると広がりますが、広げすぎるとモノラルで聴いたときに音がやせたり、中央の歌と離れて浮いたりします。SPACE タブの **MONO** と **CORRELATION** で確かめながら決めます。相関が 0 より上なら、モノラルでも大きく消えません。
- 低域は **Low Mono** や Space プリセット **Wide**・**Surrounding** のように、中央に寄せたまま上の帯域だけ広げると、広さとまとまりを両立できます。
- **奥行き**（Depth、XY 2 の Distance）を上げると、音が後ろへ下がります。A メロは近く小さく、サビは広く、落ちサビは遠く、と場面で距離を変えると、同じ音色でも景色が変わります。

### 動きは控えめに

ゆっくりした動きはパッドを生き生きさせますが、目立つ動きは曲の展開を勝手に支配します。まず **Still** や「Sound's own motion」で静かな状態を聴き、必要なら **Drift**、**Breathe**、**Glimmer** のような小さな動きから足します。MOTION タブの **Speed** を下げると、同じ動きがもっとゆったりします。

## 9. 実践的な音作りのレシピ

どのレシピも、プリセットを読み込んでから、マクロや XY を少しずつ動かして耳で決めます。数値は出発点の目安です。

### レシピ 1: A メロの、ささやくような薄い下塗り

**目指す音**: 歌のすぐ後ろで、ほとんど聞こえないくらいに和音を支える、薄く柔らかいパッド。

**出発点**: Paper Moon（Airy）。三角波とサイン波の繊細な音に、2 オクターブ上のかすかなきらめきが付いた、A メロ向けの音色です。

1. **Presence** を 30 % 前後に下げる → 音量が少し下がり、アタックが柔らかくなり、残響に溶けて後ろへ下がります。
2. **Brightness** を 40 % 前後に下げる → 高域が落ち、歌の帯域とぶつかりにくくなります。
3. SPACE で **Intimate** を選ぶ → 近く狭い、少し乾いた鳴り方になり、歌と同じ場所に寄り添います。

**使う場面**: A メロ、弾き語り風のイントロ、静かなバラードの 1 番。

### レシピ 2: サビで一気に開ける、明るく広いパッド

**目指す音**: サビの頭で視界が開けるような、明るく広いパッド。

**出発点**: Open Horizon（Analog）。7 本の Saw を開いた、明るく広い音色です。

1. **Brightness** を 60〜70 % に上げる → フィルターが開き、華やかになります。
2. XY 2 の点を右へ動かす（Width） → Stereo Imager と Space Designer の幅が広がります。
3. SPACE で **Wide** か **Surrounding** を選ぶ → 低域を中央に残したまま、上の帯域が左右へ広がります。
4. SPACE タブの **MONO** で聴き、和音が大きく消えないことを確かめます。

**使う場面**: サビ、ラストのサビ。A メロでは XY 2 を左に、Brightness を下げておき、サビで戻すオートメーションにすると、同じトラックのまま場面を変えられます。

### レシピ 3: 冷たく澄んだ、冬の朝のパッド

**目指す音**: ガラスのように透明で、冷たい空気を感じるパッド。

**出発点**: Frozen Glass（Sparkle）。冷たく空気を含んだ Saw に、1 オクターブ上のガラスのような FM が重なる音色です。

1. **Sparkle** を 65 % 前後に上げる → FM のレイヤーが大きくなり、倍音が増えて、きらめきが前に出ます。
2. **Brightness** を 45 % 前後に下げる → 下の Saw の体が暗くなり、上の輝きとの対比で冷たさが際立ちます。
3. FX の選択欄で **Frozen Air** を選ぶ（**+ Mod** は ON のまま） → 遠くにオクターブのシマーが掛かり、薄く表示されていた **Shimmer** マクロが働くようになります。Shimmer を上げると、上へ昇る響きが濃くなります。

**使う場面**: 冬の歌、透明感のあるサビ、イントロのきらめき。

### レシピ 4: 毛布のように温かく包むパッド

**目指す音**: 角がなく、低めの中域がふくよかな、温かいパッド。

**出発点**: Warm Linen（Warm）。柔らかい Saw とサブのパルス、静かな FM の芯の音色です。

1. **Brightness** を 35〜40 % に下げる → 高域が丸くなり、温かさが増します。
2. **Character** を 40 % 前後に下げる → Detune が減り、揺れの少ない落ち着いた音になります。
3. FX の選択欄で **Golden Hour** を選ぶ → 柔らかな真空管の色とアンサンブルが加わり、**Warmth** マクロが働くようになります。Warmth を上げると、全体が暗く温かい方向へ傾きます。

**使う場面**: ミディアムテンポの温かい曲、アコースティック・ギター中心の編曲、エンディング。

### レシピ 5: 落ちサビ・C メロの、遠く切ない響き

**目指す音**: 思い出のように遠く、少しかすんだ、切ないパッド。

**出発点**: Distant Memory（Lyrical）。揺れる Saw とサブのパルスが、暗く遠い Hall の向こうでゆっくりふくらむ音色です。

1. FX の **Depth** を 65〜75 % に上げる → Hall の残響が長く、暗くなります。
2. XY 2 の点を上へ動かす（Distance） → 残響への送りと奥行きが増え、音がさらに後ろへ下がります。
3. **Release** を 60 % 前後に上げる → 和音を離したあとの余韻が長くなり、言葉の切れ目を埋めます。
4. コードの変わり目で濁るときは、LAYERS の **Chord Smoothing** を ON にします。

**使う場面**: 落ちサビ、C メロ、間奏。音数の少ないピアノとの組み合わせにもよく合います。

### レシピ 6: ゆっくり夜が明けるイントロ

**目指す音**: 押さえている間に、暗いところから少しずつ開けていくパッド。

**出発点**: Turning Tide（Motion）。押さえている間に約 7 秒かけて暗い音が開き、FM の倍音と 2 つ目の Wavetable が一緒に立ち上がる音色です。この動きは音色自身の MSEG で作られているので、MOTION は「Sound's own motion」のままにします。

1. MOTION タブの **Speed** を 50 % に下げる → 開いていく時間が約 2 倍（約 14 秒）になります。速くしたいときは 150〜200 % に。
2. **Attack** を 60〜70 % に上げる → 音の入りがさらに柔らかくなり、どこから鳴り始めたかわからないくらいに溶け込みます。
3. FX の **Space** を少し上げる → 残響が増え、空間の中から音が浮かび上がるようになります。

**使う場面**: イントロ、曲の頭の 4〜8 小節、場面転換の前。テンポに合わせて 1 コードを長く伸ばすと効果的です。

### レシピ 7: B メロできらめく、控えめなアルペジオ

**目指す音**: パッドの上で、小さな星のように和音がきらめく、期待感のある B メロ。

**出発点**: Starlit Arp（Rhythm）。温かいパッドの上で、FM のレイヤーだけが 2 オクターブにわたる 16 分のアルペジオを鳴らす音色です。

1. **Motion** マクロを 35〜40 % に下げる → アルペジオのレイヤーの音量が下がり、パッドの後ろでささやくようになります。サビで 60 % 以上に戻すと、きらめきが前に出ます。
2. LAYERS でレイヤー B を選び、RHYTHM の **Rate** を 1/8 にする → 刻みがゆったりし、歌の言葉を邪魔しにくくなります。**Octaves** を 1 にすると、動きの幅が狭く落ち着きます。
3. **Mode** を Up-Down にする → 上がって下がる、波のような動きになります。

**使う場面**: B メロ、サビ前の盛り上げ、ダンス寄りの曲の間奏。Motion プリセットを選ぶとアルペジオが止まるので注意してください（5 章）。

### レシピ 8: 歌の後ろに隠れる、ミックス向けのパッド

**目指す音**: ボーカルの帯域を空け、ベースとも干渉しない、ミックスにそのまま置けるパッド。

**出発点**: Soft Clouds（Analog）。パルスと三角波の柔らかなパッドで、ゆっくりふくらみ、A メロの下で静かに鳴る音色です。

1. FX の選択欄で **Behind the Vocal** を選ぶ → 中央の 2.5 kHz 付近が空き、低域がモノラルに、残響は控えめになります。
2. SPACE で **Mix Ready** を選ぶ → 低域がモノラルに、中低域と高域が少し控えめになり、歌とベースの場所がさらに空きます。
3. **Presence** を 40 % 前後に下げる → 薄く後ろに下がり、歌を押しのけません。

**使う場面**: 歌ものの全編、ボーカルが細い・小さいと感じるミックス。

### レシピ 9: 古い写真のような、懐かしいローファイ・パッド

**目指す音**: テープが少し揺れ、色あせたような、懐かしいパッド。

**出発点**: Old Photograph（Lyrical）。テープで柔らかくすり減った温かい Saw が、少し揺れる音色です。

1. FX の選択欄で **Old Memories** を選ぶ → 柔らかな揺れ、かすかなヒス、温かいテープ・エコー、小さく暗い部屋の響きが加わり、**Texture** と **Echo** のマクロが働くようになります。
2. **Texture** を上げる → テープの揺れ（Lo-Fi の Wobble）が強くなります。
3. **Echo** を少し上げる → テープ・エコーへの送りが増え、余韻が繰り返します。
4. **Brightness** を 40 % 前後に下げる → 色あせた、こもった質感になります。

**使う場面**: ノスタルジックなバラード、ローファイ系のトラック、回想の場面の劇伴。

## 10. 楽曲制作での活用例

### セクションごとの使い分け

| セクション | ねらい | 選び方 | 調整の例 |
|---|---|---|---|
| A メロ（Verse） | 薄い下塗り。歌の言葉を立てる | Verse、Soft、Thin、Intimate のタグ。Airy や Warm のカテゴリ | Presence を下げる、Space は Intimate、Brightness を少し下げる |
| B メロ（Pre-Chorus） | 期待感。少しずつ持ち上げる | Pre-Chorus、Hopeful、Evolving のタグ。Motion や Rhythm のカテゴリ | Attack を遅めに、Motion プリセット Ascend や Bloom、Brightness をオートメーションで少しずつ上げる |
| サビ（Chorus） | 広がりと透明感 | Chorus、Wide、Bright、Sparkling のタグ。Analog や Sparkle のカテゴリ | XY 2 を右へ、Space は Wide、Sparkle を上げる |
| C メロ・落ちサビ（Bridge） | 切なさ、静けさ | Bridge、Tender、Bittersweet、Nostalgic のタグ。Lyrical のカテゴリ | XY 2 を上へ（遠く）、FX の Depth を上げる、Release を長く |

### 1 つのトラックで展開を作る

マクロと XY は DAW からオートメーションできます。音色を切り替えなくても、XY 1 の X（明るさ）と XY 2（広さ・距離）を曲の展開に沿って動かすだけで、A メロの小さく近い音から、サビの明るく広い音へ連続して変えられます。2 つの XY パッドで 4 つの軸を同時に動かせるので、オートメーションのレーンを少なく保てます。

### セクションで音色を変える

音色そのものを変えたいときは、セクションごとに別のトラックに SONOVEIL を挿すのが確実です（プリセットの切り替えを DAW から送る機能はありません）。同じ音色で Space や FX だけを変えたトラックを作るのも、景色を変える手早い方法です。

### ほかの楽器との組み合わせ

- **ピアノ・ギター中心**: Warm や Airy の音色を、ピアノより 1 オクターブ上の 3〜4 音で薄く重ねると、和音の伸びを補えます。
- **ストリングスと一緒に**: Silk Strings や Vintage Strings のような音色は、本物の弦の後ろで厚みを足す役に。Presence を下げて輪郭を譲ります。
- **ダンス系・ビートの強い曲**: Rhythm カテゴリの音色や、FX の Pulsing Stars を使うと、パッドがビートと一緒に呼吸します。キックに合わせて下げたいときは、Master に Sidechain Ducker を入れ、DAW からキックをサイドチェーン入力に送ります（Source が Auto のときは、入力がなければ内部のテンポで拍ごとに下がります）。

### 自分の定番を作る

気に入った調整は、**Save** で音色ごと保存できます。ほかの音色にも使いたい広がりやエフェクトは、ブラウザーの **Save As...** で Space や FX として保存しておくと、どの音色にも 1 回の選択で適用できます。

## 11. MIDI と DAW

| MIDI | 働き |
|---|---|
| ノート | Voices の数まで（既定 32）。足りなくなると、古くて小さい音から置き換えます |
| ベロシティ | 各レイヤーの Amp Velocity の量だけ音量が変わる。ベロシティの範囲を分けた音色では、強く弾くと別のレイヤーが加わる。MACROS のソース Velocity にもなる |
| ピッチベンド | 上下 2 半音 |
| CC1（モジュレーションホイール） | ソース Mod Wheel。割り当てた先だけが動く（収録音色では割り当てていません） |
| アフタータッチ | ソース Aftertouch（チャンネルプレッシャー。ポリフォニック・アフタータッチは、いちばん強く押している鍵の値になる）。収録音色では割り当てていません |
| CC64（サステイン） | 音を伸ばす。アルペジエーターは、ペダルで伸ばした音も含めて鳴らし続ける |
| All Notes Off / All Sound Off | すべての音をリリース / すぐに消音 |

ほかの CC とプログラムチェンジには反応しません。MPE には対応していません。MIDI チャンネルは区別しません。

- アルペジエーター、ゲート、テンポ同期の LFO などは DAW のテンポに合います。テンポが得られない場合は 120 BPM で動きます。DAW を止めている間も、最初の鍵盤からパターンが始まります。
- マクロ（DAW では「Sound Macro 1〜8」「FX Macro 1〜8」）、XY、OUT をはじめ、連続的に変わる設定の多くをオートメーションできます。音源方式、フィルターの種類、Voices、アルペジエーターの ON/OFF などの構造の設定は、オートメーションの対象ではありません。
- SONOVEIL は DAW にレイテンシーを報告しません（常に 0）。残響の長さは DAW に知らせているので、書き出しで余韻が切れにくくなっています。
- サイドチェーン入力は、Follower（Input: Sidechain）と Sidechain Ducker が使います。

## 12. よくある質問

**Q. モジュレーションホイールを動かしても、音が変わりません。**

収録音色は、モジュレーションホイールとアフタータッチを割り当てていません。MACROS タブで **Mod Wheel** のボタンを選び、**Add Target...** で動かしたい設定（例: レイヤーの Filter Cutoff）を追加してください。

**Q. ピッチベンドの幅を変えられますか。**

画面からは変えられません。上下 2 半音です。

**Q. 薄く表示されているマクロがあります。**

その音色で何も割り当てられていないマクロです。収録音色では、Motion（Rhythm カテゴリ以外）と FX の Shimmer・Texture・Warmth・Echo が該当します。クリックすると MACROS が開いて割り当てられます。FX の 4 つは、FX プリセットを **+ Mod** ON で選ぶと働くものがあります（5 章の表）。

**Q. Simple と Advanced で音が変わりますか。**

変わりません。同じ設定を 2 通りに見せているだけです。

**Q. Motion プリセットを選んだら、アルペジオが止まりました。**

Motion プリセットは、レイヤーのアルペジエーターとゲートも置き換えます。MOTION の選択欄で「Sound's own motion」を選ぶと戻ります。

**Q. プリセットを切り替えても音量がそろっているのはなぜですか。**

収録音色は、音量・ピーク・左右の広がりを測ってそろえてあります。自分の音色の音量は、各レイヤーの Level か、FX の Output で合わせてください。上部の OUT は音色に含まれず、全体の音量です。

**Q. CPU の負荷を下げたい。**

使っていないレイヤーを OFF にする、Unison を減らす、Voices を 16 にする、重いエフェクト（濃い残響など）を減らす、が効きます。

**Q. 古いプロジェクトは開けますか。**

開けます。新しい版で増えた設定は、元の値のまま補って読み込みます。

## 13. 困ったとき

| 症状 | 確認すること |
|---|---|
| 音が出ない | OUT の値。少なくとも 1 つのレイヤーが ON か、その Level。Cutoff が極端に低くないか。アルペジエーターだけのレイヤーではないか。Key / Velocity の範囲 |
| プラグインが一覧に出ない | DAW の再スキャン。Cubase では VST3 のフォルダー、Logic では Audio Unit の検証結果を確認 |
| 鍵盤を離しても音が長く残る | Release の長さ、残響（FX の Depth、Space、XY 2 の Distance）、サステインペダル。止めたいときは FX タブの **Panic** |
| コードを変えると濁る | Release を下げる、**Chord Smoothing** を ON、低い音を減らす |
| 音がこもる | Brightness、XY 1 の X、Space の Depth と XY 2 の Distance（遠くするほど高域が落ちる） |
| モノラルで聴くと音がやせる | SPACE の **MONO** と CORRELATION で確認。Width や Diffusion を下げる、Low Mono を上げる、Space プリセット Mix Ready |
| 音が歪む、`LIMIT` が出る | OUT を下げる。和音の数や Unison を減らす。Drive や Resonance、歪み系のエフェクトを下げる |
| アルペジオやゲートが止まらない / 鳴らない | 鍵盤やペダルを離す。Motion プリセットを選んでいないか（「Sound's own motion」に戻す） |
| DAW のキー操作が効かない | 文字の入力欄にカーソルがあると、キーは SONOVEIL に入ります。Esc か Return で入力を終えるか、入力欄の外をクリックします |
| プロジェクトを開いたら音色が違う | ステータス行に理由が表示されます（読めなかったデータがあった場合、いまの設定のまま残します） |

## 14. 現在の制限

- Windows、AAX、CLAP、AUv3、MPE には対応していません。Intel Mac は実機で確かめていません。
- 出力は通常の 2ch ステレオです。Elevation は印象を変えるもので、上下の定位は作りません。
- ノブを回しただけの変更は、Undo の対象になりません。
- ピッチベンドの幅は 2 半音で、画面からは変えられません。
- アフタータッチは、すべての音に 1 つの値として効きます（音ごとには効きません）。
- アルペジエーターに、鍵盤を離しても鳴り続ける Latch はありません。アルペジオの音を MIDI として外へ出すこともできません。
- プログラムチェンジによる音色の切り替えはありません。
- Explore の候補は規則で組み立てたもので、人が試聴した音色ではありません。
