# プリセット形式（schemaVersion 1、Phase 1時点）

SPEC §12に基づく。Full Soundのみ実装済み。Sound-only / Motion / Space / FX などの独立プリセットはPhase 2以降。

```json
{
  "schemaVersion": 1,
  "uuid": "4c1f…",
  "kind": "fullSound",
  "name": "Frozen Glass",
  "author": "SONOVEIL Factory",
  "status": "candidate",
  "description": "…",
  "tags": { "Cold": 85, "Airy": 80 },
  "familyId": null,
  "variantRole": null,
  "payload": { "parameters": { "layer.a.level": -6, "layer.b.fm.op2.ratio": 4 } }
}
```

| フィールド | 必須 | 内容 |
|---|---|---|
| schemaVersion | ○ | 1。これより新しい版は読み込みを拒否する |
| uuid / name | ○ | Factoryは `uuid5(URL, "sonoveil/factory/<name>")` で生成する |
| kind | ○ | `fullSound` / `soundOnly` / `motion` / `space` / `fx`（D-030、D-031、D-039）。`fx` は `fx.*` と、マクロ / XYから `fx.*` へのルートを持つ。`space` は `space.*` だけを持ち、ルートは持たない。ファクトリーのSpaceプリセットは `Resources/Presets/Space/` にある（`scripts/make_space_presets.py` で生成） |
| status | — | `candidate`（候補）/ `autoChecked`（自動検証済み）/ `listened`（人が試聴済み）/ `approved`（承認済み）。PRESET_DESIGN §6 |
| tags | — | タグ名→重み0〜100（SPEC §5） |
| familyId / variantRole | — | Sound Family（PRESET_DESIGN §3）。Phase 2で使う |
| category | — | 主カテゴリのID（1音色に1つ。`analog` `sparkle` `warm` `lyrical` `airy` `motion` `rhythm` `special`。PRESET_DESIGN §5、D-062）。省略可（古いファイル、Init、部分プリセットにはない）。知らないIDは「カテゴリなし」として扱う |
| payload.parameters | ○ | パラメータID→物理値（`docs/PARAMETER_IDS.md`）。書かれていないIDは既定値になる。未知のID、数値でない値、範囲外の値は読み込みエラー（D-018）。`master.outputGainDb`（OUT）は書かない（D-089）。0.1.2 までの Full Sound に入っているものは、読み込むときに `preset.level` へ足して（−24〜+24 dB に収める）、取り除く。ほかの種類では今までどおり読み込みエラー |

読み込みは、検証してから全パラメータを一度に適用する。Full Soundは他のファイルを参照しない。ホストのstateには、値とともに `presetName` と `presetUuid` を保存する。最後に読み込んだSpaceプリセットの名前は `spaceName` に保存する（Full Soundを読み込むと空になり、音色自身の空間設定を使う）。

## FX（Phase 4A、D-037〜D-039）
- スロットは `fx.<bus>.<n>.type / on / mix / in / out / p1〜p8`。busは `a` `b` `c` `d` `sendA` `sendB` `master`。
- `type` は選択肢の番号（`Core/FxTypes.h` の `Type`。末尾にだけ追加する）。`p1〜p8` は正規化値（0〜1）で、意味はタイプで決まる。
- 順序は `fx.<bus>.order`（Lehmer符号、0 = 番号順）。センドは `fx.sendA.fromA` 等（%）、リターンは `fx.sendA.return`（dB）。
- Phase 3以前のファイルの `proto.*` は、読み込み時に変換する（D-038）。ファクトリーのファイルは変換済み。

## モジュレーション（Phase 4B、D-041〜D-046）
- `payload.modData`：MSEGの点とStepの値。既定値と違うものだけを書く。
  - `{ "msegs": [ { "index", "points": [[t, v, curve, step]...], "loop": "off|loop|pingPong", "loopStart", "loopEnd", "sustain" } ], "seqs": [ { "index", "steps": [[value, length, glide]...] } ] }`
  - 持てるのはFull SoundとMotionのプリセット。
- ルートの `smoothing`（0〜1、省略時は0）。
- 存在しない対象（ソース・行き先）へのルートは、無効にしたまま保持し、警告を出す。
- `kind: "motion"`：`mod.*`、`modData`、モジュレーターからのルートを持つ。ファクトリーは `Resources/Presets/Motion/`（`scripts/make_motion_presets.py`、19個）。
- Phase 2の `mod.seq1.step1..16` は、読み込み時に `modData` へ移す。
