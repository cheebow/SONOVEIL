# JUCE のレイテンシーのスレッド安全性（開発元への報告用の資料）

- 作成日：2026-12-02
- 状況：**未報告。** JUCE Forum にも GitHub にも投稿していません。この文書は、報告するための準備です。
- SONOVEIL での扱い：**L-1** は、2026-12-04 から設計で回避しています（`docs/DECISIONS.md` D-076）。SONOVEIL はレイテンシーを持たず（Spectral Blur を削除し、Limiter を先読みなしにした）、`setLatencySamples` を一度も呼びません。構築後に書き込みがないので、読み取りと競合しません。**JUCE の問題そのものは未解決**で、この文書と JUCE だけの最小再現は、開発元への報告用に残します。JUCE は改変しません（D-075）。
- 以下の §7〜§13 のうち SONOVEIL の再現（X1、X2a、X2b、`--known-issue`）は、D-076 の前（コミット `bddff53` まで）の記録です。いまの手順は §13 の末尾。
- 元になった調査：`docs/PRE_RELEASE_HOST_NOTIFICATION_FINAL_REVIEW.md` §2、§3、§10

## 1. 対象

| | |
|---|---|
| JUCE | 9.0.6 |
| コミット | `654bdbc7a9db0dae90849b44abe91f339e9f0768` |
| 取得元 | `https://github.com/juce-framework/JUCE/archive/654bdbc7….tar.gz`（SHA-256 `152ac7a1…ccc39b9`）。未改変 |
| 確認した環境 | macOS（Darwin 25.6.0）、arm64、AppleClang 21.0.0、`-fsanitize=thread` |

これより新しい JUCE で直っているかどうかは、確認していません。

## 2. 問題の概要

`juce::AudioProcessor` のレイテンシーは、同期されていない素の `int` です。プラグインが `setLatencySamples()` を呼ぶスレッドと、ホストやラッパーが `getLatencySamples()` を呼ぶスレッドが違うと、C++ のデータ競合（未定義動作）になります。

JUCE のラッパーは、メッセージスレッド以外から `setLatencySamples()` が呼ばれることを想定した作りになっています（通知を非同期に回す）。しかし、変数そのものは保護されていません。プラグインの側から `getLatencySamples()` を置き換えることもできません（仮想関数ではないため）。

## 3. 該当するソースと変数

| ファイル（`modules/` 以下） | 行 | 内容 |
|---|---|---|
| `juce_audio_processors_headless/processors/juce_AudioProcessor.h` | 1649 | `int blockSize = 0, latencySamples = 0;` |
| 同 | 846 | `int getLatencySamples() const noexcept { return latencySamples; }`（仮想関数ではない） |
| `juce_audio_processors_headless/processors/juce_AudioProcessor.cpp` | 430-437 | `setLatencySamples`：比較、代入、`updateHostDisplay` でリスナーを同期で呼ぶ |
| `juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp` | 1540 | `audioProcessorChanged` の中で `pluginInstance->getLatencySamples()` を読む |
| 同 | 1553-1556、1677、1723 | `int lastLatencySamples`：`audioProcessorChanged` の中で比較して代入 |
| 同 | 3568-3571 | `IAudioProcessor::getLatencySamples`：ホストが呼ぶ読み取り |
| `juce_audio_plugin_client/juce_audio_plugin_client_AU_1.mm` | 1214-1228 | `GetLatency`：ホストが呼ぶ読み取り |
| 同 | 2012-2044 | `audioProcessorChanged`：atomic のフラグを立てるだけ（ここには問題なし） |

## 4. `getLatencySamples` と `setLatencySamples` の競合

**書き込む側（プラグイン）。** レイテンシーが変わるのは、たとえば状態の復元（`setStateInformation`）や `prepareToPlay` の中です。ホストは、これらをメッセージスレッド以外から呼ぶことがあります（オフライン処理、プロジェクトの読み込み、pluginval）。

**読む側。**

1. ホストが任意の時点で呼ぶ読み取り（VST3 の `getLatencySamples`、AU の `kAudioUnitProperty_Latency`）。
2. ラッパーが、`audioProcessorChanged` を受けたときに行う読み取り（VST3）。
3. 通知を受けたホストが、その場で行う読み取り。

`setLatencySamples()` は、同じスレッドでリスナーを同期で呼びます。したがって、プラグインが 1 つのロックの中でだけ `setLatencySamples()` を呼んでいれば、2 と 3 の読み取りはそのロックの中に入ります。しかし、ロックを持ったままホストを呼ぶと、ホストが通知の中で別スレッドを待つ場合に止まります（SONOVEIL で実際に再現した問題）。通知をロックの外へ出すと、今度は 2 と 3 の読み取りが保護されなくなります。**プラグインの側には、両方を満たす方法がありません。**

## 5. VST3 ラッパーの `lastLatencySamples`

```cpp
auto latencySamples = pluginInstance->getLatencySamples();
...
if (details.latencyChanged && latencySamples != lastLatencySamples)
{
    flags |= Vst::kLatencyChanged;
    lastLatencySamples = latencySamples;
}
```

`audioProcessorChanged` は、`setLatencySamples()` を呼んだスレッドで走ります。2 つのスレッドが同時にレイテンシーを変えると（または、プラグインが通知を別々のスレッドから渡すと）、この関数が同時に走り、`lastLatencySamples` の読み書きが重なります。

**これはソースの読み取りによる指摘です。** 実際のラッパーを組み込んだ実行では確かめていません。

## 6. 最小限の再現条件

JUCE だけで再現できます。`tools/juce_latency_race/main.cpp`（SONOVEIL のコードは使いません）：

```cpp
Plain processor;                       // 何もしない juce::AudioProcessor
std::thread reader ([&] { while (! stop) sum += processor.getLatencySamples(); });
std::thread writer ([&] { for (int i = 0; i < 100000; ++i) processor.setLatencySamples (i % 2 == 0 ? 2048 : 0); });
```

- 1 つのスレッドが `setLatencySamples()` を呼び、別のスレッドが `getLatencySamples()` を呼ぶ。これだけです。
- リスナーも、ラッパーも、ホストも要りません。
- ビルドと実行の方法は `tools/juce_latency_race/CMakeLists.txt` の先頭にあります。

## 7. TSan での検出結果

### 7.1 最小再現（JUCE だけ）

2026-12-02、未改変の JUCE 9.0.6、`scripts/verify_juce_latency_race.sh` から実行。**警告 1 件。**

```
WARNING: ThreadSanitizer: data race
  Write of size 4 at 0x00016dd62044 by thread T2:
    #0 juce::AudioProcessor::setLatencySamples(int) juce_AudioProcessor.cpp:434
  Previous read of size 4 at 0x00016dd62044 by thread T1:
    #0 juce::AudioProcessor::getLatencySamples() const juce_AudioProcessor.h:846
SUMMARY: ThreadSanitizer: data race juce_AudioProcessor.cpp:434 in juce::AudioProcessor::setLatencySamples(int)
```

### 7.2 SONOVEIL での実験（独立最終レビュー、2026-12-02）

| 実験 | 内容 | 基準（中継の導入前） | 導入後 | 導入後 + 実験用パッチ |
|---|---|---|---|---|
| X1 | 2 スレッドが音色を適用し、リスナーが通知の中でレイテンシーを読む（ラッパーと同じ位置） | 警告 0 | 警告 2（両方向） | 警告 0 |
| X2a | リスナーなし。1 スレッドが状態を復元し、別のスレッドが読む | 警告 1 | 警告 1 | 警告 0 |
| X2b | メッセージスレッドが FX の種類を変え、別のスレッドが読む | 警告 1 | 警告 1 | 警告 0 |
| 回帰テストの 19 番で、読み取りを戻す（3 回） | 2 インスタンス、複数スレッド | — | 3 回とも警告 1 | 3 回とも警告 0 |

報告の形（X1 の 1 件）：

```
WARNING: ThreadSanitizer: data race
  Write of size 4 by main thread (mutexes: write M0):
    #0 juce::AudioProcessor::setLatencySamples(int) juce_AudioProcessor.cpp:434
  Previous read of size 4 by thread T4:
    #0 juce::AudioProcessor::getLatencySamples() const juce_AudioProcessor.h:846
    #1 ...::audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&)
```

完了時の再実行の結果は、`docs/PRE_RELEASE_HOST_NOTIFICATION_COMPLETION_REPORT.md` §8 にあります。

## 8. 基準コミットと HostNotifier 導入後の違い

| 読み取り | 基準 `70907e6` | HostNotifier 導入後 |
|---|---|---|
| プラグイン自身 | 状態のロックの中 | 同じ |
| ラッパーが通知を受けたときの読み取り | ロックの中（通知がロックの中から同期で届く） | **ロックの外** |
| 通知の中でホストが行う読み取り | メッセージスレッドの通知ではロックの中 | **ロックの外** |
| ホストが任意の時点で行う読み取り | ロックの外 | 同じ |

- ホストが任意の時点で読む経路の競合は、**JUCE を使うプラグインに共通**で、SONOVEIL の基準コミットにもありました（X2a、X2b）。
- 通知時の読み取りの競合は、**SONOVEIL が通知をロックの外へ出したことで生じました**（X1）。通知をロックの外へ出したのは、ロックを持ったままホストを呼ぶとデッドロックし得るためです（`docs/PRE_RELEASE_HOST_NOTIFICATION_REVIEW.md`）。

## 9. 実験用の atomic 化パッチによる検証

**製品には採用していません。** 原因と、解決できることを示すための検証です。JUCE の写しにだけ当てました。

```diff
--- modules/juce_audio_processors_headless/processors/juce_AudioProcessor.h
-    int blockSize = 0, latencySamples = 0;
+    int blockSize = 0;
+    std::atomic<int> latencySamples { 0 };
--- modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp
-    int lastLatencySamples = 0;
+    std::atomic<int> lastLatencySamples { 0 };
```

| 確認 | 結果 |
|---|---|
| コンパイル | 使う側のコードは無変更で通る（AU / VST3 / Standalone、Release） |
| `sizeof (juce::AudioProcessor)` | 前後とも 400（arm64） |
| TSan | X1、X2a、X2b、読み取りを戻した 19 番のすべてで警告 0 |
| pluginval strictness 10（VST3） | SUCCESS |

## 10. atomic 化だけでは解消しない点

`lastLatencySamples` の「比較してから代入」は、atomic にしても 1 つの操作ではありません。

1. スレッド A が `getLatencySamples()` で La を読む。
2. スレッド B がレイテンシーを Lb にして、自分の通知で `lastLatencySamples = Lb` とする。
3. スレッド A が `La != lastLatencySamples` を見て、`lastLatencySamples = La` とする。

この結果、ラッパーの記憶は La、実際のレイテンシーは Lb になります。次にレイテンシーが La へ戻ったとき、ラッパーは「変わっていない」と判断し、`kLatencyChanged` を出しません。ホストは Lb のままです。

- データ競合ではなく、論理的な競合です。
- 窓は数命令で、次に別の値へ変わったときに解消します。
- **ソースの読み取りによる推測で、再現はしていません。**
- 直すなら、`details.latencyChanged` のときは記憶との比較によらずフラグを立てる、または比較と代入を 1 つの `exchange` にする、などが考えられます（JUCE の側の設計の判断です）。

`setLatencySamples()` の「比較してから代入」も同じ形ですが、2 つのスレッドが同時に `setLatencySamples()` を呼ぶのは、プラグインの側で直列化すべきことです（SONOVEIL は直列化しています）。

## 11. AU / VST3 のスレッド契約

| 形式 | 調査結果 |
|---|---|
| VST3 | JUCE に同梱の SDK の注記では、`IComponent::setActive`、`IComponent::setState`、`IAudioProcessor::getLatencySamples` はどれも UI スレッド（`pluginterfaces/vst/ivstcomponent.h:190-200`、`ivstaudioprocessor.h:325`）。契約を守るホストでは、読み書きは同じスレッドになる |
| AU | スレッドの保証は見つからない。プロパティの取得と設定は、ホストのどのスレッドからも来得る |
| JUCE | `setLatencySamples()` のスレッドについての記述はない（`juce_AudioProcessor.h:848-853`）。ラッパーは、メッセージスレッド以外からの通知を非同期に回す（VST3 の `ComponentRestarter`、AU の `AudioProcessorChangedUpdater`）ので、別スレッドからの呼び出しを想定している |
| 実際のホスト | 状態の設定や準備を UI スレッド以外から行うホストがあることは、JUCE のソースのコメントにも、pluginval の動作にも表れている。**どの DAW がどの条件で行うかは、確認していません** |

## 12. 実際に再現したものと、ソースから推測したもの

| 項目 | 区別 |
|---|---|
| `getLatencySamples` と `setLatencySamples` のデータ競合（JUCE だけの最小再現） | **再現**（TSan。§7.1） |
| ホストの位置からの読み取りと、プラグインの書き込みの競合（X2a、X2b） | **再現**（TSan、模擬の読み手） |
| ラッパーの位置からの読み取りと、別スレッドの書き込みの競合（X1） | **再現**（TSan、ラッパーと同じ位置で読む模擬のリスナー） |
| 実際の VST3 / AU ラッパーを組み込んだ実行での競合 | 未検証（ソースの読み取り） |
| `lastLatencySamples` のデータ競合 | **推測**（ソースの読み取り） |
| `lastLatencySamples` の論理的な競合（§10） | **推測**（ソースの読み取り） |
| 実際の DAW での発生、頻度、影響 | **未確認** |
| 生成されたコードでの実害 | 調べていません。未定義動作なので、実害がないことは前提にしていません |

## 13. JUCE の公式修正を確認するための再検証手順

JUCE を更新したとき（または、修正が入ったと分かったとき）に行います。

1. JUCE が未改変であることを確かめる（アーカイブの SHA-256、またはコミット）。
2. 該当箇所を読む：`latencySamples` と `lastLatencySamples` の宣言、`getLatencySamples`、`setLatencySamples`、VST3 ラッパーの `audioProcessorChanged`。
3. 再現を実行する。
   ```
   scripts/verify_juce_latency_race.sh            # 既定のフォルダー build/juce-latency-race
   JUCE_SOURCE_DIR=<新しい JUCE> scripts/verify_juce_latency_race.sh <新しいフォルダー>
   ```
   TSan のビルドを専用のフォルダーに作り、次の 5 種類を実行して、警告の数を表示します。インストールやコピーは行いません（`SONOVEIL_COPY_PLUGIN=OFF`）。一時的な `HOME` を使います。

   | 実行 | 内容 | JUCE 9.0.6 での結果（2026-12-02） |
   |---|---|---|
   | `--known-issue wrapper-read` | X1 | 毎回、警告 1 件 |
   | `--known-issue host-read-restore` | X2a | 毎回、警告 1 件 |
   | `--known-issue host-read-message` | X2b | 毎回、警告 1 件 |
   | `--known-issue latency-race-hostnotify`（3 回） | `hostnotify` 全体。19 番でレイテンシーを読む | **タイミングによる。** 完了時の 8 回の実行のうち、警告が出たのは 2 回（独立レビューのときは 3 回中 3 回）。19 番は 1.5 秒だけ動くので、2 つのスレッドが重なるかどうかは実行ごとに変わる |
   | `minimal` | JUCE だけの最小再現 | 警告 1 件 |

   警告が出なかった実行は、競合がないことの証拠にはなりません。判断は、上の 3 つと最小再現（毎回再現する）で行ってください。
4. **すべての実行で警告が 0 になり、該当箇所のソースも保護されていることを確かめたら**、`Tests/HostNotificationTests.cpp` の 19 番の読み取りを常に有効にし（`sonoveilHostNotifyStressReadsLatency` をなくす）、通常の TSan の実行に含める。そのうえで、L-1 を解消済みにする。
5. `lastLatencySamples` の比較と代入（§10）が直っているかは、TSan では分かりません。ソースを読んで確かめる。
6. 実際のラッパーを組み込んだ検証（将来の PluginLab）ができるようになったら、VST3 と AU のバイナリーで同じ条件を試す。

**D-076 の後（2026-12-04 から）。** `--known-issue` の入口と `Tests/KnownIssueLatencyRace.cpp` はなくなりました（コミット `bddff53` に残っています）。同じスレッドの組み立て（X1、X2a、X2b）は、`Tests/ZeroLatencyTests.cpp` の通常のテスト（カテゴリ `zerolatency`）になり、レイテンシーを常に読み、0 であることを確かめます。`hostnotify` の 19 番も、模擬のホストが常にレイテンシーを読みます。`scripts/verify_juce_latency_race.sh` は、TSan のビルドで `zerolatency` と `hostnotify` を 3 回ずつ実行し（警告 0 を要求）、JUCE だけの最小再現も実行します（JUCE に問題がある間は警告が出る。検出できる状態であることの確認）。結果は `CheebowAudioKit/docs/SONOVEIL_ZERO_LATENCY_IMPLEMENTATION_REPORT.md`。

**通常の回帰テストとの区別（D-076 の前）。** 上の実行は、`sonoveil_tests`（引数なし）にも、カテゴリを指定した実行にも、`scripts/test.sh` にも含まれません。既知の問題を検出するためのもので、成功を要求するテストではありません。通常の TSan の実行では、`hostnotify` の 19 番だけ、模擬のホストがレイテンシーを読みません。その状態での成功は、L-1 が解消された証拠にはなりません。

## 14. 不具合報告の文章案（英語）

**Title:** `AudioProcessor::latencySamples` is a plain `int`: `setLatencySamples()` / `getLatencySamples()` race across threads (TSan), also `lastLatencySamples` in the VST3 wrapper

**Body:**

> **JUCE version:** 9.0.6 (commit `654bdbc7a9db0dae90849b44abe91f339e9f0768`), unmodified. macOS, arm64, AppleClang 21, `-fsanitize=thread`.
>
> **Summary**
>
> `AudioProcessor::latencySamples` is declared as a plain `int` (`juce_AudioProcessor.h`, `int blockSize = 0, latencySamples = 0;`). `getLatencySamples()` returns it and `setLatencySamples()` compares and assigns it; neither is synchronised, and `getLatencySamples()` is not virtual, so a plug-in cannot protect the read itself.
>
> A plug-in whose latency depends on its state has to call `setLatencySamples()` from `setStateInformation()` or `prepareToPlay()`. Hosts call these from threads other than the message thread (offline rendering, project loading, pluginval), while the host or the wrapper may read the latency from another thread:
>
> - the host, at a time of its own choosing (`IAudioProcessor::getLatencySamples`, `kAudioUnitProperty_Latency`);
> - the VST3 wrapper, in `JuceVST3EditController::audioProcessorChanged` (`pluginInstance->getLatencySamples()`).
>
> The wrappers already expect `setLatencySamples()` off the message thread (the VST3 `ComponentRestarter` and the AU `AudioProcessorChangedUpdater` defer the host call), but the variable itself is unprotected. This is a data race in the C++ sense, i.e. undefined behaviour.
>
> **Minimal reproduction** (JUCE only, console app, built with `-fsanitize=thread`)
>
> ```cpp
> struct Plain final : juce::AudioProcessor { /* the pure virtuals, all empty */ };
>
> int main()
> {
>     juce::ScopedJuceInitialiser_GUI initialiser;
>     Plain processor;
>     std::atomic<bool> stop { false };
>     std::atomic<long> sum { 0 };
>     std::thread reader ([&] { while (! stop.load()) sum += processor.getLatencySamples(); });
>     std::thread writer ([&] { for (int i = 0; i < 100000; ++i) processor.setLatencySamples (i % 2 == 0 ? 2048 : 0); });
>     writer.join();
>     stop = true;
>     reader.join();
> }
> ```
>
> ThreadSanitizer reports:
>
> ```
> WARNING: ThreadSanitizer: data race
>   Write of size 4 ... juce::AudioProcessor::setLatencySamples(int) juce_AudioProcessor.cpp:434
>   Previous read of size 4 ... juce::AudioProcessor::getLatencySamples() const juce_AudioProcessor.h:846
> ```
>
> **Why a plug-in cannot work around it**
>
> `setLatencySamples()` calls the listeners synchronously. If the plug-in serialises its state changes with a lock and calls `setLatencySamples()` inside it, the wrapper's read in `audioProcessorChanged` is covered by that lock, but the host is then called (`restartComponent`, AU `PropertyChanged`) with the plug-in's lock held, which can deadlock with a host that waits inside that call for another of its threads that is in `setStateInformation()` or `prepareToPlay()`. If the plug-in delivers the notification after releasing its lock, the wrapper's read is no longer covered. The read and the host call happen in the same wrapper function, so there is no way to have one inside the lock and the other outside using the public API.
>
> **A second, related spot (from reading the source; not reproduced)**
>
> `JuceVST3EditController::lastLatencySamples` is a plain `int`, compared and assigned in `audioProcessorChanged`:
>
> ```cpp
> if (details.latencyChanged && latencySamples != lastLatencySamples)
> {
>     flags |= Vst::kLatencyChanged;
>     lastLatencySamples = latencySamples;
> }
> ```
>
> `audioProcessorChanged` runs on whichever thread called `setLatencySamples()`, so two threads can be in it at once. Besides the data race, the compare-then-assign can leave `lastLatencySamples` at an older value than the processor's latency; a later change back to that value is then not announced with `kLatencyChanged`.
>
> **What we tried**
>
> As an experiment only (we do not ship a modified JUCE), we changed the two declarations to `std::atomic<int>`. Everything compiled unchanged (AU, VST3, Standalone), `sizeof (AudioProcessor)` stayed the same, and ThreadSanitizer no longer reported the race in any of our cases. This does not address the compare-then-assign on `lastLatencySamples`.
>
> **Question / request**
>
> Could `latencySamples` (and `lastLatencySamples`) be made thread-safe in JUCE? If there is an intended threading contract for `setLatencySamples()` / `getLatencySamples()` (for example "message thread only"), could it be documented? We ask because the VST3 and AU wrappers appear to support calls from other threads.
>
> **Notes on threading contracts**
>
> The VST3 SDK marks `setActive`, `setState` and `getLatencySamples` as UI-thread calls, so a conforming VST3 host would not hit this through the host-side read. Audio Unit hosts give no such guarantee, and in practice state and prepare calls do arrive on other threads. We have not observed a failure in a DAW; the finding comes from ThreadSanitizer and from reading the source.

投稿するときは、JUCE の最新版で同じ箇所を確かめ、最小再現をその版で実行し直してください。

## 15. SONOVEIL での扱い（まとめ）

**2026-12-04 から（D-076）：** SONOVEIL はレイテンシーを持たないので、L-1 は SONOVEIL では起きません（書き込みがない）。下の 2026-12-02 の記述は、そのときの判断の記録として残します。JUCE の問題は未解決で、レイテンシーを持つ FX を足すと L-1 が戻ります。

2026-12-02 の時点（D-075）：

- JUCE は改変しません。実験用のパッチは、検証資料としてだけ扱います。
- L-1 は未解決です。正式リリース前の判断事項として残っています。
- 実際の DAW で問題が再現しなくても、データ競合がないことの証明にはなりません。
- 競合を避けるための次の方式は採りません：通知中の `applyLock` の再取得、別スレッドからの状態復元の禁止、メッセージスレッドを待つ復元、レイテンシーの更新時期の変更（R-02、R-03 の再発）、TSan の警告の抑制。
