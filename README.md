# SONOVEIL

Evolving Texture Synthesizer（AU / VST3 / Standalone、macOS arm64）。仕様は `SPEC.md`、進捗は `docs/IMPLEMENTATION_STATUS.md`。

**現状：Phase 6まで完了。Phase 6：Sound Explorer（タグから規則で8候補を作る、ブラウザのExplore）、Chord Smoothing。A/B MorphとNote Expressionは作らない。Phase 5：残りのFX（リバーブ / ディレイ / モジュレーション / テクスチャ / ダイナミクス / EQ・空間の各系統。FXは全54タイプ。レイテンシーなし：D-076でSpectral Blurを削除し、Limiterを先読みなしにした）、FX Chain / FX Slotプリセット、テンプレート5種、FXプリセット10個。Phase 4B：モジュレーション（LFO 8 / MSEG 8 / Random 4 / Step 4 / Follower 2 / Math 8、Global / Poly、MODULATIONタブのMatrixと編集、ノブへのドラッグ割り当て、Motionプリセット19個（候補））。Phase 4A：FXシステム（32スロット、センドA/B、Master、Reverb / Delay / Chorus / EQ / Dynamics / Imagerの12タイプ、並べ替え、tail、FXプリセット）。Phase 3：Space Designer（レイヤー別と全体のWidth / Depth / Elevation / Diffusion、4帯域イメージャー、Low Mono、相関メーター、Spaceプリセット10個（候補））。Phase 2までに、ブラウザ、ユーザープリセット、マクロとXY、独立プリセット、ファクトリー40音色。**

```sh
scripts/build.sh debug      # ビルド。~/Library/Audio/Plug-Ins に「SONOVEIL Dev」をコピーする
scripts/test.sh debug       # ユニットテスト
scripts/validate.sh Debug   # auval + pluginval
```
JUCE 9.0.6 は初回の configure で `external/_deps` にダウンロードされる。

ライセンス：AGPL-3.0（当面。`docs/DECISIONS.md` D-002）。
