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

**現状：Phase 6まで完了。Phase 6：Sound Explorer（タグから規則で8候補を作る、ブラウザのExplore）、Chord Smoothing。A/B MorphとNote Expressionは作らない。Phase 5：残りのFX（リバーブ / ディレイ / モジュレーション / テクスチャ / ダイナミクス / EQ・空間の各系統。FXは全54タイプ。レイテンシーなし：D-076でSpectral Blurを削除し、Limiterを先読みなしにした）、FX Chain / FX Slotプリセット、テンプレート5種、FXプリセット10個。Phase 4B：モジュレーション（LFO 8 / MSEG 8 / Random 4 / Step 4 / Follower 2 / Math 8、Global / Poly、MODULATIONタブのMatrixと編集、ノブへのドラッグ割り当て、Motionプリセット19個（候補））。Phase 4A：FXシステム（32スロット、センドA/B、Master、Reverb / Delay / Chorus / EQ / Dynamics / Imagerの12タイプ、並べ替え、tail、FXプリセット）。Phase 3：Space Designer（レイヤー別と全体のWidth / Depth / Elevation / Diffusion、4帯域イメージャー、Low Mono、相関メーター、Spaceプリセット10個（候補））。Phase 2までに、ブラウザ、ユーザープリセット、マクロとXY、独立プリセット、ファクトリー40音色。**

```sh
scripts/build.sh debug      # ビルド。~/Library/Audio/Plug-Ins に「SONOVEIL Dev」をコピーする
scripts/test.sh debug       # ユニットテスト
scripts/validate.sh Debug   # auval + pluginval
```
JUCE 9.0.6 は初回の configure で `external/_deps` にダウンロードされる。

ライセンス：AGPL-3.0（当面。`docs/DECISIONS.md` D-002）。
