# SONOVEIL

作曲・編曲でコードを薄く鳴らして、曲の空気と感情を下塗りするための macOS 用パッド・シンセサイザー（AU / VST3 / Standalone）。

4 つのレイヤーと 5 種類の音源方式、Factory 音色 129（8 カテゴリ × 16 音色と Init）、54 種類のエフェクトが入っています。どのエフェクトにも、DAW が補正する必要のある処理の遅れ（プラグインのレイテンシー）がありません（オーディオインターフェースや DAW のバッファーによる遅れは、ほかの音源と同じようにあります）。

音を聞きたい方、画面を見たい方は [紹介ページ](https://cheebow.github.io/SONOVEIL/) をどうぞ。

## インストール

[最新のリリース](https://github.com/cheebow/SONOVEIL/releases/latest) からインストーラー（`.pkg`）をダウンロードして開き、画面の案内に沿って進めてください。VST3、Audio Unit、Standalone アプリの中から、入れたいものを選べます。

最新版は **0.1.1**（2026-12-04。最初の公開版。[リリースノート](https://github.com/cheebow/SONOVEIL/releases/tag/v0.1.1)）。ダウンロードしたファイルは、リリースページの SHA-256 と照らし合わせられます。

- macOS 13 以降
- Universal（Apple Silicon / Intel）。Apple Silicon の Mac で確認しています。Intel 向けの部分は Rosetta 2 で自動検証しましたが、Intel Mac の実機ではまだ試せていません。
- Apple の公証済みです

### アンインストール

次のものを削除します。自分で保存したプリセットと設定も消すなら、最後の 2 つも削除してください。

```text
/Library/Audio/Plug-Ins/VST3/SONOVEIL.vst3
/Library/Audio/Plug-Ins/Components/SONOVEIL.component
/Applications/SONOVEIL.app
~/Library/Application Support/SONOVEIL
~/Library/Application Support/SONOVEIL.settings
```

## 開発者向け

ここから下は、ソースからビルドする人向けの説明です。仕様は `SPEC.md`、進捗は `docs/IMPLEMENTATION_STATUS.md`。

**現在の状態: 0.1.1 を公開しました（2026-12-04）。** VST3 と Audio Unit は、自動検証（製品のテスト、PluginLab、pluginval、auval）で確かめました。個々の DAW での動作と聴感、Intel Mac の実機は未確認です。

開発のフェーズ（`SPEC.md` §15）は Phase 0〜7 で、**すべて完了しました**（進捗の記録は `docs/IMPLEMENTATION_STATUS.md`）。

- Phase 0〜2：基盤、VA / FM ほかの音源とレイヤー、ブラウザー、ユーザープリセット、マクロと XY、独立プリセット。
- Phase 3：Space Designer（レイヤー別と全体の Width / Depth / Elevation / Diffusion、4 帯域イメージャー、Low Mono、相関メーター、Space プリセット）。
- Phase 4A：FX システム（32 スロット、センド A / B、Master、並べ替え、tail、FX プリセット）。
- Phase 4B：モジュレーション（LFO 8 / MSEG 8 / Random 4 / Step 4 / Follower 2 / Math 8、Global / Poly、MODULATION タブ、ノブへのドラッグ割り当て、Motion プリセット）。
- Phase 5：残りの FX（全 54 種類、FX Chain / FX Slot プリセット、テンプレート）。レイテンシーなし（D-076 で Spectral Blur を削除し、Limiter を先読みなしにした）。
- Phase 6：Sound Explorer（タグから規則で 8 候補を作る、ブラウザーの Explore）、Chord Smoothing。A/B Morph と Note Expression は作らない。
- Phase 7：実用プリセットの拡充（Factory 音色 129）、楽曲内試聴、性能、ホスト互換、配布準備（署名・公証）。0.1.1 の公開で完了。

```sh
scripts/build.sh debug      # ビルド。~/Library/Audio/Plug-Ins に「SONOVEIL Dev」をコピーする
scripts/test.sh debug       # ユニットテスト
scripts/validate.sh Debug   # auval + pluginval
```
JUCE 9.0.6 は初回の configure で `external/_deps` にダウンロードされる。
[CheebowAudioKit SDK](https://github.com/cheebow/CheebowAudioKit-SDK)（パラメーターの記述子と値の変換、保存した状態の検証、JSON の数値の検査、シリーズ共通の UI）も、configure のときに `CMakeLists.txt` で固定したコミットを取得し、中身を確かめる（ネットワークが必要。CMake 3.25 以上）。

ライセンス：AGPL-3.0（当面。`docs/DECISIONS.md` D-002）。
