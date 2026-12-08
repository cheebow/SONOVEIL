# SONOVEIL リリース前品質改善 コードレビュー

2026-11-30。比較対象は `d2838e37a7d3700a94f8476a1a8c37f06dd00d8f` と現在の作業ツリー。未追跡の品質改善報告書、追加テスト、`../CheebowAudioKit/evidence/SONOVEIL/build/qa-evidence/` の証跡も確認した。

**判定は正式リリース保留。** 状態の適用順序と不正な数値の処理、プリセットのデータ保護、Explore の終了管理を先に修正する。工場音色の既存回帰とパラメーター互換性は、確認した範囲で良好。同名保存の確認ダイアログは採用する。修正後に下記の回帰テストとホスト検証を通せば、今回のレビューで挙げた次回対応項目を残しても配布準備へ進める。

## 1. F-01〜F-11の判定

| ID | 判定 | 実装と回帰テスト |
| --- | --- | --- |
| F-01 | 採用可 | `SeqLocked` の非 atomic な値を同時に読み書きする競合は解消。1読者・複数書き手の所有権移転は成立する。公開順とメモリ上限の説明を訂正する。テストは1読者で値の破損と最終配送を検査するが、複数書き手の厳密な交換順までは検査していない。詳細は §3。 [LatestValue.h:35](../Source/Core/LatestValue.h#L35) · [ConcurrencyTests.cpp:43](../Tests/ConcurrencyTests.cpp#L43) |
| F-02 | 採用可 | continuous の刻みを JUCE と揃え、Choice と Bool は従来どおり。全レジストリーの刻み・中間値・スキューをホストと比較するテストは適切。ユーザー作成の中間値や、DSP変調で中間値を通る音は意図された1刻みの差があり得る。工場プリセットと今回のレンダリング条件で差は出ていない。 [ParameterRegistry.cpp:24](../Source/Core/ParameterRegistry.cpp#L24) · [ValueTextTests.cpp:54](../Tests/ValueTextTests.cpp#L54) |
| F-03 | 採用可 | float とルート量の入力を文字列全体で判定。不正入力で UI の値・ジェスチャー・通知が変わらないテスト、FX全タイプの表示テキストを再入力するテストは適切。固定 JUCE の VST3 ラッパーは float 値を受け取り、失敗を返す経路をパラメーターに公開していない。ホストの不正文字列には現在値を返す。実キーボードとホスト側入力は手動確認。 [ValueText.cpp:73](../Source/Core/ValueText.cpp#L73) · [CheckedParameter.h:29](../Source/Plugin/CheckedParameter.h#L29) · [ValueTextTests.cpp:223](../Tests/ValueTextTests.cpp#L223) · [JUCE VST3 wrapper:994](../external/_deps/juce-src/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp#L994) |
| F-04 | 一部解消。要修正 | 必須 `PARAMS`、重複する主要要素、誤った子要素名、数値の構文、配列型の形状を検査。UUIDなしのメタデータ復元も改善。通常の不正例を網羅するテストは有効だが、巨大な指数と空の `MODDATA` を捕捉できない。R-02。 [StateIO.cpp:74](../Source/Plugin/StateIO.cpp#L74) · [StateSafetyTests.cpp:176](../Tests/StateSafetyTests.cpp#L176) |
| F-05 | 要修正 | 不変の `StateModel` をホストから読む方式は有効。音を先行反映してから UI モデルを確定する経路の順序と寿命は未解決。既存テストは「読み直せる」「有限値」を確認するため、別々の音色の混在や初回の音の差を検知しない。R-01、R-03。 [PluginProcessor.cpp:1251](../Source/PluginProcessor.cpp#L1251) · [StateSafetyTests.cpp:317](../Tests/StateSafetyTests.cpp#L317) |
| F-06 | 一部解消。要修正 | macOS の対応ボリュームで、同じロックファイルを使うインスタンスとプロセスを排他できる。取り忘れ、削除済みの版、Import の無条件置換が残る。競合テストは全ファイルが読めることを示す。先行更新の保持には版付き競合テストが必要。R-05、R-06。 [PresetLibrary.cpp:440](../Source/Presets/PresetLibrary.cpp#L440) · [PresetSafetyTests.cpp:381](../Tests/PresetSafetyTests.cpp#L381) |
| F-07 | ダイアログ採用。版の照合は要修正 | Header、Browser、FX 3経路に確認が入る。既存テストは表示すべき文言と版違いの拒否を確認。保存対象が削除済みの場合と、復元したプロジェクトの自分の音色の基準版に穴がある。R-06。 [SavePrompt.cpp:11](../Source/UI/SavePrompt.cpp#L11) · [PresetSafetyTests.cpp:175](../Tests/PresetSafetyTests.cpp#L175) |
| F-08 | 要修正 | 書き出した JSON の事前パースと、他形式ファイルのファイル名保護は有効。一時ファイルの排他作成、全バイトの書き込み確認、8 MiB 上限の保存側適用が欠ける。フォルダー書き込み禁止テストは、途中から失敗する書き込みを検査していない。R-04。 [PresetLibrary.cpp:408](../Source/Presets/PresetLibrary.cpp#L408) · [PresetSafetyTests.cpp:258](../Tests/PresetSafetyTests.cpp#L258) |
| F-09 | プロセッサー内は採用可 | 短い MIDI の処理を保ち、長い SysEx を `MidiMessage` 化する前に読み飛ばす。出力比較と heap フックの陽性対照は有効。配布バイナリーの入口には JUCE ラッパーの処理が残る。§5。 [PluginProcessor.cpp:1093](../Source/PluginProcessor.cpp#L1093) · [RealtimeTests.cpp:111](../Tests/RealtimeTests.cpp#L111) |
| F-10 | 採用可。配布で再確認 | 製品版IDで自動コピーが強制OFFになり、既定の ID とコードは維持。JUCE アーカイブ SHA-256 は手元のものと一致。`package.sh` のローカル JUCE 判定は構成後で、取得済みの展開木の変更までは検出しない。出荷時はクリーンなキャッシュと固定版で検証する。 [CMakeLists.txt:15](../CMakeLists.txt#L15) · [package.sh:33](../scripts/package.sh#L33) |
| F-11 | 採用可 | 24,064・48,128サンプルは256の倍数。元の長さに戻して比較するため、テストの対象サンプルを維持。修正後の既存 ASan バイナリーで両テストを含む全体が通った。 [FxTests.cpp:352](../Tests/FxTests.cpp#L352) · [Mod4BTests.cpp:305](../Tests/Mod4BTests.cpp#L305) |

## 2. リリース前に必ず修正する問題

### R-01 高 | 古い状態復元が新しい音色を部分的に上書きする（F-05）

デコードしたホスト状態は、パラメーター・グラフ・形・パターン・FX 要求を個別に適用してから、最後に `pendingState` に入る。`stateLock` が保護するのは保留スロットと公開済みモデルのポインター。復元全体やプリセット変更の順序は保護されない。`commitPendingState()` は保留を取り出した後、同じ構造をもう一度公開する。`loadFactoryPreset()` や Browser の試聴が使う `withUndo=false` でプリセットを変更すると、先行したホスト復元が後からグラフ・形・パターン・名前を戻せる。ホストが2回の有効な復元を並行実行すると、各パラメーターや公開スロットの順と、最後に保留スロットへ入る順も食い違い得る。Undo用の読み出しで保留を先に処理する一部の操作だけでは全経路を保護できない。 [PluginProcessor.cpp:275](../Source/PluginProcessor.cpp#L275) · [PluginProcessor.cpp:393](../Source/PluginProcessor.cpp#L393) · [PluginProcessor.cpp:538](../Source/PluginProcessor.cpp#L538) · [PluginProcessor.cpp:1307](../Source/PluginProcessor.cpp#L1307) · [PluginProcessor.cpp:1352](../Source/PluginProcessor.cpp#L1352)

無効な復元でも保留を消す。別スレッドから有効なAを復元し、メッセージ処理前に無効なBを復元すると、Bを拒否した後、パラメーターとDSP構造はAになり、保存用モデルは旧状態のまま残る。次の保存で両者が混在する。Bがホストスレッドでもメッセージスレッドでも再現した。またホストの取得は保留中に入力 blob をそのまま返すため、復元後のオートメーションを失い、補正や無効化前の値を返す。保留の取り出しからモデル公開までの間も、並行の取得は新パラメーターと古いモデルを組み合わせ得る。`getProgramName()` も保留を参照せず旧名を返す。 [PluginProcessor.cpp:1245](../Source/PluginProcessor.cpp#L1245) · [PluginProcessor.cpp:1285](../Source/PluginProcessor.cpp#L1285)

- **最小修正**　正しくデコードされた復元とプリセット適用に、非RT側の共通の適用順を設ける。復元同士およびプリセットとの値・構造・FX要求の公開を直列化し、保留モデルにもその世代を持たせる。メッセージ側では同世代のモデルだけを確定し、古い構造をDSPへ再公開しない。拒否通知は有効な保留状態と独立させる。取得とプログラム名は最新の有効なモデルを参照し、状態の出力には取得時のパラメーターを使う。ロックは音声コールバックから取得せず、同期的なホスト通知の再入とロック順を点検する。通常のオートメーションを1サンプル単位の状態取引に拡張する必要はない。
- **回帰テスト**　メッセージを止めて「有効A → Browserの試聴相当B → 保留確定」「有効A → 無効B」を実行し、パラメーター、ルート、形、パターン、名前、保存 blob が同じ音色を指すことを確認する。2つのホスト復元をバリアで交差させて最終世代を照合し、保留中にパラメーターを変更して直後に取得する。今回の試験では、Bの Frozen Glass が Aの名前・形へ戻り、マクロだけがBの50に残った。保留中のマクロを80へ変更した例では保存値が10だった。

### R-02 高 | 状態の数値検証を通過する整数オーバーフロー（F-04）

XMLのパラメーター、ルートの量・Smoothingは、字句検査後に JUCE の `getDoubleValue()` へ渡る。固定版の `readDoubleValue` は指数を `int` に蓄積するため、構文上正しい `1e4294967296` でオーバーフローする。Release の小規模試験で値1として受理し、別の UBSan 試験で signed integer overflow を再現した。元からある JUCE 変換経路で、今回の字句チェックでも防げない。また、明示された空の `<MODDATA/>` は、JUCE が空の文字列を成功かつ空の値として返し、`modDataFromVar` が欠落値として扱うため、既定形に置き換わる。欠落と明示の不正な型は XML の入口で区別できる。 [StateIO.cpp:124](../Source/Plugin/StateIO.cpp#L124) · [StateIO.cpp:150](../Source/Plugin/StateIO.cpp#L150) · [ModDataJson.cpp:62](../Source/Presets/ModDataJson.cpp#L62) · [JUCE JSON:97](../external/_deps/juce-src/modules/juce_core/json/juce_JSON.cpp#L97) · [JUCE CharacterFunctions:368](../external/_deps/juce-src/modules/juce_core/text/juce_CharacterFunctions.h#L368)

- **最小修正**　状態の小数をロケール非依存で範囲エラーも返す変換に統一する。既存の `parseDecimalNumber` を流用する場合は既存のビット往復を再検証する。明示された形状要素にはオブジェクトを求める。既存方針どおり、パラメーターの異常は復元全体を拒否し、不正なルート数値は正規化したうえで無効にして通知する。
- **回帰テスト**　整数域を超える正負の指数、有限範囲外、空または空白だけの `MODDATA` を追加する。パラメーター異常で復元前の全モデルと音が維持されること、ルートの警告と無効化、符号付きゼロ・float の正規化数と非正規化数の往復を確認する。

### R-03 高 | 状態直後の FX とレイテンシの切り替え（F-05）

`syncFx()` は `requestFx()` で FX を準備する。型の採用は、旧 FX のフェードが終わり回収待ちスロットが空になった時点。ホストが準備済みのインスタンスに状態を設定して、UIを動かさずレンダリングすると、最初のブロックに旧 FX やドライ区間が入り得る。新しいレイテンシの通知は採用前にも起きる。初回256サンプルを、同じ状態を準備前に復元した場合と準備後に復元した場合で比較したところ、どちらも有限値のまま、Music Box Dream で最大サンプル差が約0.00635だった。この比較は状態・準備の順で出力が変わることを示し、差の全成分をFXに分離したものではない。 [PluginProcessor.cpp:210](../Source/PluginProcessor.cpp#L210) · [PluginProcessor.cpp:1007](../Source/PluginProcessor.cpp#L1007) · [FxRack.cpp:144](../Source/DSP/FX/FxRack.cpp#L144) · [FxRack.cpp:284](../Source/DSP/FX/FxRack.cpp#L284) · [StateSafetyTests.cpp:344](../Tests/StateSafetyTests.cpp#L344)

`FxRack` の構築側 mutex は FX の要求を保護する。`syncFx()` のレイテンシ処理はそのロック外で、メッセージ側のタイマーとホスト復元側が JUCE の普通の `int latencySamples` を読んで更新する。並行する非同期のライフサイクルでは、サンプルレートの普通の `double` の読み書きにも同様の前提がある。ホスト側から `setValueNotifyingHost()` や `setLatencySamples()` を呼ぶと同期リスナー通知も起こるため、atomic パラメーターの更新だけを根拠に任意スレッドで安全とは言えない。レイテンシを交互に切り替える追加 TSan 試験では警告が出なかった。排他されていないアクセスはコード上で確認した。 [PluginProcessor.cpp:210](../Source/PluginProcessor.cpp#L210) · [PluginProcessor.cpp:253](../Source/PluginProcessor.cpp#L253) · [PluginProcessor.cpp:870](../Source/PluginProcessor.cpp#L870) · [JUCE AudioProcessor:430](../external/_deps/juce-src/modules/juce_audio_processors_headless/processors/juce_AudioProcessor.cpp#L430) · [JUCE AudioProcessor:1648](../external/_deps/juce-src/modules/juce_audio_processors_headless/processors/juce_AudioProcessor.h#L1648)

- **最小修正**　R-01の適用順にFX要求を含め、レイテンシの更新とホスト通知をラッパーの契約に沿って一元化する。状態復元後の最初のレンダーに必要な FX を非RTで準備し、音声停止が保証される準備経路か、次のブロックで安全に受け取る経路に載せる。稼働中のプレイバックで `buildNow()` を直に呼ぶと音声所有のユニットと競合する。通常の演奏中のプリセット切り替えでは既存のフェードを維持する。
- **回帰テスト**　メッセージを止めたまま準備後に状態を復元し、モジュレーション・カスタムパターン・レイテンシ付きFXを持つ音色について、最初の発音とインパルス遅延を準備前復元の基準と比較する。1、64、256、1024サンプルで、連続A/B復元と最終レイテンシも照合する。意図されたフェードがある経路は別に試験する。

### R-04 高 | 保存エラーの前に既存プリセットを破壊する（F-08）

`writeAtomically()` の乱数名は衝突確率を下げる。実際のファイルの確保に `O_EXCL` が無く、さらに JUCE の `replaceWithText()` は内部一時ファイルへの `appendText()` の結果を捨ててから置換する。POSIX 側の `replaceFileIn()` は失敗した `rename` の後にコピーへ進む経路を持つ。フォルダーが書ける状態でファイルサイズ制限を32 KiBにした追加試験では、上書きがエラーを返した時点で元のファイルは32,768バイトの壊れた JSON に置き換わり、一覧から消えた。`settings.json` と Export も同じヘルパーを使う。 [PresetLibrary.cpp:408](../Source/Presets/PresetLibrary.cpp#L408) · [PresetLibrary.cpp:591](../Source/Presets/PresetLibrary.cpp#L591) · [Browser.cpp:502](../Source/UI/Browser.cpp#L502) · [JUCE File:812](../external/_deps/juce-src/modules/juce_core/files/juce_File.cpp#L812) · [JUCE POSIX files:414](../external/_deps/juce-src/modules/juce_core/native/juce_SharedCode_posix.h#L414)

保存側は構文だけを先に検証し、一覧の8 MiB 上限を適用していない。約8 MiBの説明で281バイトの有効なプリセットを上書きしたところ、8,388,889バイトのファイルに置換され、一覧から消えた。Import の入口もこの上限を確認せずに読み込む。 [PresetLibrary.cpp:483](../Source/Presets/PresetLibrary.cpp#L483) · [PresetLibrary.cpp:519](../Source/Presets/PresetLibrary.cpp#L519) · [Browser.cpp:513](../Source/UI/Browser.cpp#L513)

- **最小修正**　保存する UTF-8 バイト列を一度組み立て、パースとバイト上限を置換前に検査。Import も読み込み上限を適用する。同じディレクトリー内で `mkstemp` または `O_CREAT|O_EXCL` により一時ファイルを確保し、部分書き込み、フラッシュ・クローズエラーを確認してから、macOS ではコピーへフォールバックしない `rename` で置換する。失敗時は自分が確保した一時ファイルだけを消す。短い一時名なら長い日本語名にも余裕を持てる。停電時の永続化まで保証する場合は別途同期方針を定める。
- **回帰テスト**　上書き・設定保存で短い書き込みと置換失敗を注入し、旧ファイルのバイト列の一致、エラー、他の一時ファイルの保持を確認する。UTF-8で上限ちょうど、1バイト超過、Import過大、既存一時名との衝突も確認する。

### R-05 高 | `flock` が失敗しても書き込みを続ける（F-06）

同じ inode の `.lock` を別々に `open` するため、対応する macOS ボリュームでは同一プロセス内・複数プロセスとも排他される。保存はディスクの再読込、版確認、置換、結果の再読込までロックを保持する。削除の版確認と削除、お気に入りの読込・変更・保存、Import の `save` も同じロックに入る。`ENOTSUP` / `EOPNOTSUPP` / `ENOLCK` では取得できなかったのに `held=true` にしており、これらの保護がすべて外れる。対応ボリュームでの異常終了では FD が閉じ、残る空ファイルが次回の取得先になる。`O_CLOEXEC` は exec 後への持ち越しを避ける。運用中にロックファイルを削除・交換すると別 inode で同時にロックが成立するため、空ファイルは維持する。外部アプリや旧バージョンなど、同じ規則を使わない書き手は助言ロックの対象外。 [PresetLibrary.cpp:440](../Source/Presets/PresetLibrary.cpp#L440) · [PresetLibrary.cpp:529](../Source/Presets/PresetLibrary.cpp#L529) · [PresetLibrary.cpp:566](../Source/Presets/PresetLibrary.cpp#L566) · [PresetLibrary.cpp:600](../Source/Presets/PresetLibrary.cpp#L600) · [Apple flock(2)](https://developer.apple.com/library/archive/documentation/System/Conceptual/ManPages_iPhoneOS/man2/flock.2.html)

- **最小修正**　取得した場合だけ変更を許可する。未対応、取得の資源不足、タイムアウトを区別し、読み出しは許可したまま、変更の失敗理由を返す。既存のディスクデータに手を加えない方針を適用する。
- **回帰テスト**　ロック失敗を注入して Save、Remove、Import、Favourite の既存データが不変であること、ロックを保持する子プロセスの終了後に同じ `.lock` から取得できることを確認する。実際のネットワークボリュームでは対応状況も確認する。

### R-06 高 | 上書き・削除・Import の版照合に穴がある（F-06、F-07）

`save()` はレコードが見つかるときだけ期待版を比較する。このため、Aの確認中にBが削除し、Aが確認を確定すると削除済みプリセットが再作成される。独立試験でも「同じ版を削除 → その版で確認済みの上書き」が両方成功した。逆順なら内容の変わった版をBが削除しようとして拒否される。2つの版付き上書きは、対応ボリューム上で先行する保存が内容を変えれば、後続は通常拒否される。現行の並行上書きテストは版指定なしで全成功を求めるため、この性質を確認しない。さらに、DAW状態の復元時はそのプロジェクトが保存時に見ていたプリセットの版を持っておらず、`applyState()` が現在のライブラリー版を `soundOwnRevision` に採用する。以前の音色を保持したプロジェクトから、後で更新した同じUUIDのファイルを自分の現行版として無確認で上書きできる。 [PresetLibrary.cpp:519](../Source/Presets/PresetLibrary.cpp#L519) · [PluginProcessor.cpp:674](../Source/PluginProcessor.cpp#L674) · [PluginProcessor.cpp:1413](../Source/PluginProcessor.cpp#L1413) · [PresetSafetyTests.cpp:381](../Tests/PresetSafetyTests.cpp#L381)

Import は同じ UUID・kind に対して無条件の `save(p)` を呼び、ファイル保護のロックを取っても最新のユーザー版を上書きする。他の kind と同じ UUID も取り込める。検索や削除の一部は UUID だけをキーに使うため、曖昧な対象が生まれる。工場版 UUID と衝突したコピーも、Browserや状態復元で工場版と混同され得る。 [Browser.cpp:147](../Source/UI/Browser.cpp#L147) · [Browser.cpp:513](../Source/UI/Browser.cpp#L513) · [PresetLibrary.h:127](../Source/Presets/PresetLibrary.h#L127) · [PresetLibrary.cpp:566](../Source/Presets/PresetLibrary.cpp#L566)

- **最小修正**　確認で得た対象の UUID・kind・版を渡し、「対象なしを確認」「この対象のこの版を確認」を区別する。対象が消失・変更した場合は両方ともエラーで、再作成は新規保存として明示的に行う。プロジェクトからの復元を、現在のディスク版を明示的にロード済みとは見なさない。状態フォーマットを増やさず、保存には確認を出せる。Import の既定は衝突時に拒否または新規UUIDで別保存とする。置換を提供する場合は、対象の UUID・kind・版を確認し、実行時にロック下で再照合する。異なる kind や工場版との UUID 衝突には、新規UUIDを割り当てる選択肢が適する。
- **回帰テスト**　別々の `UserLibrary` と子プロセスを使い、同じ版からの上書き対上書き、上書き対削除を開始障壁で揃える。順番を固定した試験でも勝った操作の結果を確認する。Import の同UUID、kind違い、工場版衝突、確認キャンセル、確認中の更新・削除、旧プロジェクト復元からの保存を追加する。お気に入りは異なるUUIDの並行更新で両方残ることを確認する。

### R-07 高 | Explore のワーカーとメッセージがアンロードを越え得る（既存）

`Thread::launch()` は自分で終了・破棄するスレッドを返す。Browser はこれを停止・合流できず、生成にはプラグイン内の `exploreCandidate()` とDSPコード、共有される工場プリセットが必要。通常のエディター破棄後、ワーカーはコピーした入力だけから生成し、完了ラムダはメッセージスレッドで `SafePointer` と ticket を確認する。これで破棄済み UI やプロセッサーを通常の経路で参照する問題は避けられる。最後のインスタンスを消してモジュールがアンロードされる場合、ワーカーのコード、静的データ、キュー上のラムダの実行・破棄コード自体の寿命は延長されない。終了やコールバックの破棄を待つ処理も無い。実際のアンロードクラッシュは未再現だが、解放順の保証が欠けている。 [Browser.cpp:228](../Source/UI/Browser.cpp#L228) · [Browser.h:81](../Source/UI/Browser.h#L81) · [Explorer.cpp:351](../Source/Presets/Explorer.cpp#L351) · [PluginEditor.cpp:86](../Source/PluginEditor.cpp#L86) · [JUCE Thread:412](../external/_deps/juce-src/modules/juce_core/threads/juce_Thread.cpp#L412)

ボタン無効化で通常の連打を防ぐ。モードを閉じても既存結果を取り消さず、`generateNow()` は ticket を更新しないため、既に走っている非同期生成が後から結果を入れ替え得る。スレッド起動失敗やメッセージの投稿失敗を無視するので、ボタンが無効のままになる。 [Browser.cpp:202](../Source/UI/Browser.cpp#L202) · [Browser.cpp:228](../Source/UI/Browser.cpp#L228) · [Browser.cpp:247](../Source/UI/Browser.cpp#L247)

- **最小修正**　Browserが停止・joinできるワーカーを1本だけ所有する。終了を候補間とレベル計測のブロック間で確認し、Browser破棄で停止・joinする。ワーカーはUIへ投稿せずに結果を公開し、所有者に紐づくメッセージ側タイマー等が結果を回収する構成なら、完了ラムダがキューに残らない。join中にワーカーが UI や MessageManagerLock を待つ経路は作らない。世代管理は同期生成を含めて一本化し、起動失敗時は再操作を可能にする。
- **回帰テスト**　生成途中を障壁で止めて Browser とエディターを破棄し、プロセッサーの破棄前までにワーカーが終了し、破棄後の完了通知が無いことを確認する。生成中のモード切替、再生成、起動失敗、最後のインスタンスを削除した後のホストによるアンロードを確認する。

## 3. LatestValue とスレッド契約

- **データ競合と所有権**　書き手の構築は `publish` の release exchange より前。音声側の acquire exchange が取得したオブジェクトの初期化を観測し、同時にスロットから取り除く。読み手は現在のコピーが終わったオブジェクトを次の成功した `take` の release exchange で返す。回収する書き手の acquire exchange によって読み手の最後のアクセスと解放の間に happens-before がある。交換で受け取るポインターは一つの操作だけが獲得するので、複数書き手でも二重解放は発生しない。鮮度を見た load から交換までに他の書き手がスロットを変更しても、書き手は必ず fresh を入れる。旧実装の競合を解消した根拠はこの所有権と順序である。 [LatestValue.h:43](../Source/Core/LatestValue.h#L43)
- **最新値と読み手**　最新は、`slot` の modification order で `take` の交換直前にある公開。呼び出し開始順、終了順、状態の世代順は表さない。fresh を観測しない `take` は何も受け取らず、公開と重なれば現ブロックを逃す。スレッド間の観測時刻に「必ず次のブロック」の期限保証を置く説明は強すぎる。3個の別スロットの組み合わせにも一括の順序保証は無い。読み手は各インスタンスの非並行な `processBlock` だけ。通常のホスト契約で、音声スレッドが別のスレッドへ移る際はホスト側が呼び出し終了と次回呼び出しを同期する。複数の同時読み手は `kept` で競合する。 [LatestValue.h:59](../Source/Core/LatestValue.h#L59) · [PluginProcessor.cpp:1050](../Source/PluginProcessor.cpp#L1050)
- **アラインメントとロックフリー**　`alignof(T) >= 2` をコンパイル時に検査し、Darwin arm64/x86_64のポインター整数表現で下位ビットを使える。実際の3型のサイズ/アラインメントは arm64 で graph 3,048/4、mod 19,616/4、FX 8,320/4バイト。Apple clang／macOS 13ターゲットで両アーキテクチャの `std::atomic<std::uintptr_t>::is_always_lock_free` をコンパイル時に確認。Graph の `take` のアセンブリーは arm64 が `swpal`、x86_64 が `xchgq` とコピーで、補助ロック呼び出しは無い。arm64 での実行時確認も成功。クラス自身にロックフリーの表明が無く、整数タグやゼロを null とする前提は他ABIへの移植時に確認が必要。 [LatestValue.h:38](../Source/Core/LatestValue.h#L38) · [LatestValue.h:69](../Source/Core/LatestValue.h#L69)
- **コピーとメモリ量**　現行の3型は固定長の値と配列で、音声側の代入に確保・解放が無い。確保・回収は書き手、残りの解放は破棄側で行う。`LatestValue<T>` 内部で同時に所有される値は、スロット内の最大1個、読み手の最大1個、進行中の書き手1呼び出し当たり最大1個で、書き手が W 本なら最大 **W+2個**。3個は1書き手の場合。交換を終えた書き手が返された値を解放する前に別の書き手が進めるため、多書き手では報告書とヘッダーの「最大3つ」は誤り。呼び出し元の構造体、DSP内コピー、アロケーターの保持領域はこの上限に含めない。 [LatestValue.h:23](../Source/Core/LatestValue.h#L23) · [PluginProcessor.h:232](../Source/PluginProcessor.h#L232)
- **破棄の前提**　`LatestValue` の破棄は全ての `take` と `publish` が終了してから行う。ホストから進行中のメソッドへの呼び出しと処理の停止はホスト／ラッパーの寿命契約に依存する。プロセッサーは `stopTimer()` と `cancelPendingUpdate()` を呼ぶ。この2つは既に開始したコールバックを非メッセージスレッドから待つAPIではない。エディターとプロセッサーをメッセージ側で破棄するか、ラッパーが並行コールバックを確実に排除する条件が必要。VST3のコンポーネントは共有インスタンスを解放する経路で `MessageManagerLock` を使う。AUのデストラクターには同様の明示ロックが無く、ホストの終了スレッドの確認が要る。終了経路を保証できないラッパーでは、開始済みコールバックまで待つ手段を取る。`AsyncUpdater` を入れたことでホスト復元の保留処理もこの契約に入った。R-01修正時に、実際にコールバックを開始してから破棄する場合と、未配送のまま破棄する場合を検証する。 [PluginProcessor.cpp:196](../Source/PluginProcessor.cpp#L196) · [JUCE VST3 wrapper:3938](../external/_deps/juce-src/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp#L3938) · [JUCE AU wrapper:205](../external/_deps/juce-src/modules/juce_audio_plugin_client/juce_audio_plugin_client_AU_1.mm#L205) · [JUCE Timer:113](../external/_deps/juce-src/modules/juce_events/timers/juce_Timer.h#L113) · [JUCE AsyncUpdater:78](../external/_deps/juce-src/modules/juce_events/broadcasters/juce_AsyncUpdater.h#L78)

## 4. ホストの状態契約と互換性

- VST3の `IComponent` ヘッダーは状態取得・設定を UI-thread と注記する。Steinberg の FAQ はオフラインで処理と同じスレッドから呼ぶ例外を明記する。AU の固定 JUCE ラッパーも `SaveState` / `RestoreState` からその呼び出しスレッドでプロセッサーに到達する。状態 I/O を `processBlock` 外の非RT処理として設計しながら、UIスレッド以外で実行できる必要がある。「どのスレッドからでも安全」という記述には、寿命、並行適用、同期ホスト通知の制約を付ける。 [Steinberg IComponent](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/classSteinberg_1_1Vst_1_1IComponent.html) · [Steinberg Processing FAQ](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Processing.html) · [JUCE AU wrapper:838](../external/_deps/juce-src/modules/juce_audio_plugin_client/juce_audio_plugin_client_AU_1.mm#L838)
- 状態は `SONOVEIL_STATE`／version 1、プリセットは schemaVersion 1 のまま。既存の FX／Step Seq 移行、古い状態で欠けたパラメーターの既定値補完（D-067）、未知パラメーターの警告、および実行不能なルートのスキップ・無効化は維持される。空の `PARAMS` は全既定値として明示的にテストされており維持でよい。壊れた `SOUND` は音の復元を継続し、タグ等のメタデータを除いて警告する。新しく拒否される入力には、主要要素の重複と JSON の不正な型も含まれる。報告書 §6 の「次の3種類だけ」は範囲を狭く記載している。任意の旧DAWプロジェクトの互換性は手動で確認する。 [StateIO.cpp:13](../Source/Plugin/StateIO.cpp#L13) · [StateIO.cpp:74](../Source/Plugin/StateIO.cpp#L74) · [StateIO.cpp:199](../Source/Plugin/StateIO.cpp#L199) · [PluginProcessor.cpp:1383](../Source/PluginProcessor.cpp#L1383) · [DECISIONS.md](DECISIONS.md)
- 工場プリセットファイル、開発版／製品版の ID 選択、登録された ID・順序・範囲・既定値・刻み・スキュー・versionHint に変更を認めなかった。各1,175行の Core とホスト定義の出力および既存工場音の証跡は一致した。F-02 の中間値とF-03の不正文字列・`-inf` の受け付けは意図した動作変更に当たる。オフラインの状態復元直後、ユーザー音色、任意のオートメーションの音まで工場音の比較で保証することはできない。 [CMakeLists.txt:117](../CMakeLists.txt#L117) · [Tests/TestMain.cpp:368](../Tests/TestMain.cpp#L368) · [品質改善報告 §6–8](PRE_RELEASE_QUALITY_REPORT.md)

## 5. リアルタイム安全性

- **製品プロセッサー**　MIDIを2〜3バイトのチャンネル系に制限するため、長い SysEx をコピーしない。先頭と末尾でのイベント配置やノートオフが維持されることを既存出力テストが確認する。固定長 MIDI 配列、ゼロ長ブロックの持ち越し、内部上限を超えるブロックの分割は確保を避ける。外部サイドチェーンは準備時のバッファ容量を超えると、そのブロックでは無効になる。上限4,096を超えたイベントや持ち越しでは Note Off も落ち得る。後者2点は既存の制約。FXの構築・回収のmutexは非RT側で、音声側は atomic で取得して退役分を返す。プリセット切り替え後の最初のブロックの正しい音は R-03 で扱う。 [PluginProcessor.cpp:1049](../Source/PluginProcessor.cpp#L1049) · [PluginProcessor.cpp:1069](../Source/PluginProcessor.cpp#L1069) · [PluginProcessor.cpp:1127](../Source/PluginProcessor.cpp#L1127) · [FxRack.cpp:144](../Source/DSP/FX/FxRack.cpp#L144)
- **配布バイナリーの入口**　VST3の JUCE ラッパーは音声コールバック中に SysEx の `MidiMessage` を構築し、準備時に2,048バイトを事前確保した `MidiBuffer` へ積む。長い SysEx の確保・解放とバッファ拡張が `processBlock` より前に起き得る。AU の `HandleSysEx` も MIDI を蓄積し、両ラッパーが `getCallbackLock()` を使う。ホストオートメーション時は JUCE のパラメーターリスナー同期や Editor の `triggerAsyncUpdate()` も残る。F-09 は製品プロセッサー内の確保を除去したものとして承認する。ラッパーの制約は修正前からあり、ホストで実負荷を確認し、再現するドロップアウトがあれば出荷前に対処する。 [JUCE VST3 wrapper:3707](../external/_deps/juce-src/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp#L3707) · [JUCE VST3Common:1487](../external/_deps/juce-src/modules/juce_audio_processors_headless/format_types/juce_VST3Common.h#L1487) · [JUCE AU wrapper:1587](../external/_deps/juce-src/modules/juce_audio_plugin_client/juce_audio_plugin_client_AU_1.mm#L1587) · [FxPage.cpp:43](../Source/UI/FxPage.cpp#L43)
- **malloc_logger**　直接の `malloc/free` と `new/delete` の陽性対照を実行し、テストスレッドの対象区間を測る。129音色×32ブロック＝4,128ブロックで、0、可変長、準備256に対する1024、プリセット変更後を通る。メッセージと出力バッファは事前作成。旧 MIDI 経路を戻した際の検出は報告と証跡で確認した。対象スレッドの範囲外、JUCEラッパー、ホストプレイヘッド、ロック、カーネル呼び出し、直接のVM確保、全てのアロケーターを網羅する測定ではない。フックはプロセス全体に差し替えているので隔離したテストバイナリーで使うのが適切。ASan・TSanはフック不作動を明示し、該当箇所をスキップした。通常の macOS Release でフック不作動なら、将来は成功に数えず明示的な失敗または環境上の未実施として集計するとよい。 [RealtimeTests.cpp:17](../Tests/RealtimeTests.cpp#L17) · [RealtimeTests.cpp:151](../Tests/RealtimeTests.cpp#L151)

## 6. 検証結果

既存の `build/qa*` は自動コピーOFFをキャッシュで確認し、成果物を再利用した。追加の確認用バイナリーと一時プリセットは `/tmp/sonoveil-review.miywyHeR/` のみ。レビュー報告書以外の作業ツリーのファイル、ユーザープリセット、DAWプロジェクトは変更していない。コミット、push、インストール、署名、公証、他製品・Kitの変更も行っていない。

| 検証 | 独立レビューでの結果 |
| --- | --- |
| Release 全テスト | 1,094,041 assertions 成功、0失敗。macOS の heap フック対象テストも実行。 |
| ASan／UBSan 全テスト | 1,094,040 assertions 成功、通常のスイートで検出0。既存の手順と同様にスタック約64 MiB、`detect_leaks=0`。別途不正な指数で UBSan 検出を再現したため、通常のスイートの成功と区別する。 |
| TSan | `concurrency` 77、`statesafety` 445、`presetsafety` 147、`realtime` 5、`processor` 62 assertions、失敗と警告0。追加のレイテンシ切替試験も警告0。適用順序、ホストの非並行契約、寿命の証明には使っていない。 |
| 音声回帰 | 既存の `sonoveil_render --regress` を再実行し、442ケース、0失敗。516本の WAV は前後の保存済み SHA-256 一覧が一致。WAV全本の再レンダリングは今回未実施。 |
| パラメーター・画面 | Core・ホストの出力を現行バイナリーで再生成し、各1,175行が基準とバイト一致。既存の前後のPNG 62枚はファイル比較で一致。 |
| ビルド・フォーマット | 既存の AU・VST3・Standalone arm64 のビルドログと、VST3 pluginval strictness 10 の成功ログを確認。今回のレビューでプラグインを再ビルドしたり pluginval を再実行したりしていない。 |
| 配布設定と差分 | 開発／製品×自動コピーの既存4構成の証跡を確認。取得済みJUCEアーカイブのハッシュ一致、`bash -n scripts/package.sh` 成功、`git diff --check d2838e3` 成功。 |
| 追加試験 | 有効／無効復元とプリセット変更の順序、復元中の取得、準備前後の初回音、指数のオーバーフロー、削除後の上書き、8 MiB超過と短い書き込み時の元ファイル消失を再現。`LatestValue` の両アーキテクチャのコンパイル・命令確認と arm64 の実行確認を実施。 |

## 7. コミット分割案

報告書 §12 の分類は読みやすい。提示されたファイルの全差分を表どおり遅いコミットまで留保すると、中間コミットが壊れる。現行ツリーからの依存性を以下の通り確認した。分割した実物の中間ビルドは未実施。

- **#1 F-01**　`LatestValue`、旧ヘッダーの削除、プロセッサーの置換、`ConcurrencyTests.cpp` とその CMake 登録を同時に入れる。`publishStateModel()`、`AsyncUpdater` は状態コミットに残す。
- **#2〜3 F-02／F-03**　`ValueTextTests.cpp` は `CheckedFloatParameter`、入力UIの新規公開ヘルパーと、丸め試験を同じ翻訳単位に持つ。丸めのみ先に出すならテストと CMake 登録を段階的に入れる。手数を減らす案は両者をまとめ、`ValueText.cpp` の Core 追加と `ValueTextTests.cpp` の登録も同じコミットに入れる。`--dump-host-params` はここで追加できる。
- **#4 F-04／F-05**　`StateIO.cpp` が使う `ValueText` の後に置く。`StateSafetyTests.cpp` とその登録、`PluginProcessor` のモデル公開と復元の変更を一緒に入れ、R-01〜R-03を含める。プリセットの保存経路への `publishStateModel()` は旧保存実装にも適用し、#5の差分で引き継ぐ。
- **#5 F-06〜F-08**　ライブラリー・プロセッサー・UI と R-04〜R-06 をまとめる。`SavePrompt.cpp` と `PresetSafetyTests.cpp` の CMake 登録をここに置く。`TestMain.cpp` の `--preset-worker` は `PresetSafetyTests.cpp` が定義するため同じコミットが必要。
- **#6 F-09／#7 F-10**　F-09では MIDI ガード、Realtimeテスト、対応する CMake 登録を同時に置く。F-10の CMake のコピーガード・ハッシュと配布スクリプトは独立できる。全ての新規テスト登録を #7 に一括すると、それ以前のコミットの実装変更が当該テストを実行しない。
- **#8 F-11と文書**　F-11のテスト範囲外書き込み修正は独立しており、サニタイザー付きの中間検証を可能にするため先頭へ移せる。Exploreのライフサイクル修正と試験は独立のコミットとする。文書は実装・試験の完了後に置く。各コミットで自動コピーOFFのビルドと該当カテゴリを通す。

## 8. 残作業と優先度

| 分類 | 内容 |
| --- | --- |
| **正式リリース前に修正** | R-01〜R-07と対応する回帰テスト。プロセッサーの破棄スレッド／メッセージ排他の前提をラッパーで確認し、成立しない終了経路があれば修正する。報告書の LatestValue 上限、状態の保証、保存方針、F-09の対象範囲を実態に合わせる。 |
| **リリース前の手動検証** | Logic/AU・Cubase/VST3・Standaloneで旧プロジェクトの復元直後の冒頭を比較する。レイテンシ付きFX、可変・極小ブロック、UI開閉とオートメーション、長いSysEx、Explore中の最後のインスタンスの終了、プリセットのSave/Remove/Import競合、F-07の確認とキャンセル、数値入力経路を確認する。クリーンな製品IDのUniversalビルドを作り、両アーキテクチャ、macOS 13、配布版 pluginval／auval を検証する。今回の制約内でこれらの DAW・配布・アンロード試験、対応外ボリューム実機、Intel実行、LeakSanitizer は未実施。 |
| **次回アップデート** | VST3／AUラッパーとオートメーション経路のRT改善は実測を基に進める。過密MIDIでのノートオフ保護と大ブロックのサイドチェーン、未変更の −59.9 dB 表示、JSON重複キーと重複形状インデックス、過大値の追加精査（例としてプリセットの `schemaVersion` を64ビットで比較してから扱い、intへの縮小で版が戻るのを防ぐ）、ロック待ちのUI応答性を扱う。Browserの「Similar」で `rows.clear()` 後に `showingSimilar` が残ると一覧が空になり得るため、再スキャン時に一覧を作り直す。 |
| **CheebowAudioKit への将来の移行** | `LatestValue` は今回の固定長値用途から還元できる候補。単一の非並行読者、複数の非RT書き手、世代と交換順の違い、W+2の上限、停止・join後の破棄を公開契約にする。RT対応の対象でロックフリーを静的に検査し、コピー代入の自明性を明示する。現状の `is_trivially_copyable` は汎用型で代入式の選択や後述の所有権を十分に制約しないため、コピー元をconstにし、trivialなコピー代入、外部を変更可能な参照・ポインターを含まない値という条件を整える。ユニットテストは1読者・複数書き手で管理された交換順と未取得・取得済み両方の破棄を確認する。ValueTextの厳密な入力と、版付きの保存補助も、各製品の互換規則の差を把握したうえで還元候補とする。 |

R-01〜R-07の修正と手動検証を通した時点で正式リリース準備へ進める。
