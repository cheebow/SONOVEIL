# ホストでの確認手順（Phase 7-7）

SPEC §15の完了条件「Cubase VST3・AU対応ホスト別検証」のための手順書。自動テストでは確かめられない、ホスト上の動作だけを確認する。結果は下の表に記入し、`docs/IMPLEMENTATION_STATUS.md` の7-7に反映する。人が操作していない項目を「確認済み」と書かない。

## 準備
- 開発版（「SONOVEIL Dev」、`Snvd`）は `scripts/build.sh release` で `~/Library/Audio/Plug-Ins` に自動でコピーされる。製品版（「SONOVEIL」、`Snvl`）はインストーラー（`scripts/package.sh`）で入れる。両方入れても別のプラグインとして並ぶ。
- 確認する版のコミットを記録する（`git rev-parse --short HEAD`）。開発版で確認するときは、プラグイン名が「SONOVEIL Dev」になる（中身は製品版と同じコード）。
- 48 kHz、バッファ256 samplesを基準にする（SPEC §14）。

## Cubase（VST3）

| # | 項目 | 手順 | 期待する結果 |
|---|---|---|---|
| C1 | 認識 | プラグインマネージャーで再スキャン | 「CHEEBOW / SONOVEIL」がInstrumentとして見える。ブラックリストに入らない |
| C2 | 発音 | インストゥルメントトラックに挿し、鍵盤で和音を弾く | 音が出る。ノートオフで止まる。サステインペダルが効く |
| C3 | プリセット | Simpleでプリセットを切り替える（Warm Linen → Open Horizon → Distant Signal） | 音が切り替わる。プチッというノイズが出ない |
| C4 | テンポ同期 | テンポ100と140で、Starlit Arp（アルペジオ）とPulse（Motion）を再生 | 刻みがテンポに合う。ループ再生の頭で揃う |
| C5 | オートメーション | マクロ（Presence）とFilter CutoffをWriteで動かし、Readで再生 | 書いた通りに動く。値がDAWの表示と一致する |
| C6 | 保存と再開 | プロジェクトを保存して閉じ、開き直す | 音色・マクロ・FX・Space・Motionが同じ。プリセット名が残る |
| C7 | レイテンシ | Master FXにLimiterを入れる | （D-076以降）Cubaseのレイテンシ表示は0のまま。自動検証（`zerolatency`、PluginLab）で代えられるので、手動の確認は不要 |
| C8 | サイドチェーン | Sidechain DuckerをExternalにし、キックのトラックをサイドチェーンに送る | キックに合わせて下がる |
| C9 | 書き出し | オーディオミックスダウン（リアルタイムでない書き出し） | 再生と同じ音。途切れやノイズがない |
| C10 | 負荷 | 8音の和音を鳴らし、ASIO / オーディオの負荷メーターを見る | 音切れしない。メーターの値を記録する |
| C11 | 画面 | エディタを開閉、リサイズ、Simple / Advanced切り替え | 描画が崩れない。閉じても音は変わらない |
| C12 | 複数インスタンス | SONOVEILを3トラックに挿して同時に鳴らす。重い音色：Northern Lights、Swaying Reeds、Night Drive（書き出し時間でWarm Linenの約3.1 / 2.5 / 1.4倍） | それぞれ独立して動く。負荷を記録する |

## Logic Pro（AU）

| # | 項目 | 手順 | 期待する結果 |
|---|---|---|---|
| L1 | 認識 | プラグインマネージャーで確認（auvalは開発版 `aumu Snvd Chbw` で合格済み。製品版 `Snvl` はインストール後に `auval -v aumu Snvl Chbw`） | 「CHEEBOW / SONOVEIL」がAU Instrumentsに見える |
| L2 | 発音とプリセット | ソフトウェア音源トラックで和音を弾き、プリセットを切り替える | C2・C3と同じ |
| L3 | テンポ同期 | C4と同じ | 同上 |
| L4 | オートメーション | C5と同じ | 同上 |
| L5 | 保存と再開 | C6と同じ | 同上 |
| L6 | バウンス | オフラインのバウンス | 再生と同じ音 |

## 記録

| 日付 | ホスト（版） | プラグイン（版・コミット） | 項目 | 結果 | メモ |
|---|---|---|---|---|---|
| 2026-11-29 | Cubase | SONOVEIL Dev（VST3、3180cf4） | C1 認識 | OK | |
| 2026-11-29 | Cubase | 同上 | C2 発音 | OK | |
| 2026-11-29 | Cubase | 同上 | C3 プリセット | OK（指摘あり） | マクロを動かしても名前に「*」が付かない → 変更の印を追加（D-069）。修正版で再確認してOK |
| 2026-11-29 | Cubase | 同上 | C4 テンポ同期 | OK | |
| 2026-11-29 | Cubase | 同上 | C5 オートメーション | OK | |
| 2026-11-29 | Cubase | 同上 | C6 保存と再開 | NG → OK | 開き直すとプリセットがInitになる → ホストのプログラムを1つにした（D-069）。修正版で再確認してOK |
| 2026-11-29 | Cubase | 同上 | C7 レイテンシ | OK | |
| 2026-11-29 | Cubase | SONOVEIL Dev（VST3、D-069の修正版） | C8 サイドチェーン | OK | |
| 2026-11-29 | Cubase | 同上 | C9 書き出し | OK | |
| 2026-11-29 | Cubase | 同上 | C10 負荷（8音） | OK | 数値の記録なし |
| 2026-11-29 | Cubase | 同上 | C11 画面 | OK | |
| 2026-11-29 | Cubase | 同上 | C12 複数インスタンス | OK | Northern Lights / Swaying Reeds / Night Drive を同時に。オーディオパフォーマンスモニター：Real Time 12.41 %、ASIO Guard 51.84 %、ドロップアウトなし |
| 2026-11-30 | Logic Pro | SONOVEIL Dev（AU、53fd93a） | L1 認識 | OK | |
| 2026-11-30 | Logic Pro | 同上 | L3 テンポ同期 | OK | |
| 2026-11-30 | Logic Pro | 同上 | L5 保存と再開 | OK | |
| — | Logic Pro | — | L2 発音とプリセット、L4 オートメーション、L6 バウンス | Logicでは未確認 | 音の処理とプリセットはVST3と同じコードなのでCubaseのC2・C3・C5・C9で代用。AUのパラメータの受け渡しはauval・pluginval（strictness 10）で自動確認（ユーザーの判断、2026-11-30） |
