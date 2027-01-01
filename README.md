# SONOVEIL

作曲・編曲でコードを薄く鳴らして、曲の空気と感情を下塗りするための macOS 用パッド・シンセサイザー（AU / VST3 / Standalone）。

4 つのレイヤーと 5 種類の音源方式、Factory 音色 145（8 カテゴリ × 18 音色と Init）、54 種類のエフェクトが入っています。どのエフェクトにも、DAW が補正する必要のある処理の遅れ（プラグインのレイテンシー）がありません（オーディオインターフェースや DAW のバッファーによる遅れは、ほかの音源と同じようにあります）。

0.2.0 で、モジュレーションの割り当てを、ノブの上で見て、その場で直せるようになりました（ノブのリングのつまみ、右クリックのメニュー、ソースの帯、MODULATION の SOURCES と MATRIX の画面）。音色ごとの音量を合わせる Preset Level も加わりました。上部のバーのロゴか製品名をクリックすると、About の画面が開きます。版、動作中の形式（VST3 / AU / Standalone）、ライセンスを確かめられ、**Check for Updates** で新しい版があるかを確かめられます。SONOVEIL がインターネットに接続するのは、このボタンを押したときだけです（自動でダウンロードやインストールはしません）。

音を聞きたい方、画面を見たい方は [紹介ページ](https://cheebow.info/AudioPlugins/sonoveil/) をどうぞ。使い方は [ユーザーガイド](docs/USER_GUIDE.md)（[Web 版](https://cheebow.info/AudioPlugins/sonoveil/guide.html)）にあります。

## インストール

[最新のリリース](https://github.com/cheebow/SONOVEIL/releases/latest) からインストーラー（`.pkg`）をダウンロードして開き、画面の案内に沿って進めてください。VST3、Audio Unit、Standalone アプリの中から、入れたいものを選べます。

最新版は **0.2.1**（2026-12-29。不具合の修正のアップデート: アルペジエーターの Rate を変えたときの発音、MIDI と外部サイドチェーンの修正、インストーラーの安全。変更点は [リリースノート](https://github.com/cheebow/SONOVEIL/releases/tag/v0.2.1)）。前の版の上からそのままインストールできます。0.1.2 までに保存したプロジェクトとプリセットは、そのまま開けます（上部の OUT の扱いだけが変わりました。リリースノートの「知っておいてほしいこと」を見てください）。

- macOS 13 以降
- Apple Silicon / Intel（Universal）
- Apple の公証済みです

リリースページには、次のファイルがあります。

| ファイル | 内容 |
|---|---|
| `SONOVEIL-0.2.1-macOS.pkg` | インストーラー（Developer ID で署名し、Apple の公証を受けています） |
| `SONOVEIL-0.2.1-source-with-dependencies.tar.gz` | 依存するソフトウェアを含むソース一式 |
| `SONOVEIL-0.2.1-LICENSES.txt` | ライセンスと、第三者のソフトウェアの表記とライセンスの全文（インストーラーに表示されるものと同じ） |
| `SONOVEIL-0.2.1-SHA256SUMS.txt` | 上の 3 つのファイルの SHA-256 |

ダウンロードしたファイルが元のままであることは、`SONOVEIL-0.2.1-SHA256SUMS.txt` を同じフォルダーに置いて、ターミナルで確かめられます（ダウンロードしていないファイルは飛ばします）。

```sh
shasum -a 256 --ignore-missing -c SONOVEIL-0.2.1-SHA256SUMS.txt
```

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

**現在の状態: 0.2.1 を公開しました（2026-12-29）。** 動作確認済みの DAW は Cubase です。

開発のフェーズ（`SPEC.md` §15）は Phase 0〜7 で、**すべて完了しました**（進捗の記録は `docs/IMPLEMENTATION_STATUS.md`）。

- Phase 0〜2：基盤、VA / FM ほかの音源とレイヤー、ブラウザー、ユーザープリセット、マクロと XY、独立プリセット。
- Phase 3：Space Designer（レイヤー別と全体の Width / Depth / Elevation / Diffusion、4 帯域イメージャー、Low Mono、相関メーター、Space プリセット）。
- Phase 4A：FX システム（32 スロット、センド A / B、Master、並べ替え、tail、FX プリセット）。
- Phase 4B：モジュレーション（LFO 8 / MSEG 8 / Random 4 / Step 4 / Follower 2 / Math 8、Global / Poly、MODULATION タブ、ノブへのドラッグ割り当て、Motion プリセット）。
- Phase 5：残りの FX（全 54 種類、FX Chain / FX Slot プリセット、テンプレート）。レイテンシーなし（D-076 で Spectral Blur を削除し、Limiter を先読みなしにした）。
- Phase 6：Sound Explorer（タグから規則で 8 候補を作る、ブラウザーの Explore）、Chord Smoothing。A/B Morph と Note Expression は作らない。
- Phase 7：実用プリセットの拡充（Factory 音色 129）、楽曲内試聴、性能、ホスト互換、配布準備（署名・公証）。0.1.1 の公開で完了。

Phase の完了の後の 0.2.0 では、モジュレーションの割り当ての画面（ノブの上のつまみ、ソースの帯、SOURCES / MATRIX、Via、MSEG のひな形）、Preset Level、About とアップデートの確認を足し、Factory 音色を 16 増やしました（合わせて 144 と Init）。

### ソースからビルドする

公開されているリポジトリーだけでビルドできます。作者の非公開のリポジトリーや、手元の環境は要りません。

**必要なもの**: macOS と Xcode（Command Line Tools を含む。できるプラグインは macOS 13 以降が対象です）、CMake 3.25 以降、Git、ネットワーク接続（最初の構成で依存を取得します）。確かめた環境は、macOS 26.7.3・Xcode 27.2・CMake 4.4.5（Apple Silicon）と、GitHub Actions の `macos-latest` です。

```sh
git clone https://github.com/cheebow/SONOVEIL.git
cd SONOVEIL
cmake -S . -B build/out -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DSONOVEIL_COPY_PLUGIN=OFF
cmake --build build/out --parallel
ctest --test-dir build/out --output-on-failure
```

- `-DSONOVEIL_COPY_PLUGIN=OFF` は、ビルドしたプラグインを `~/Library/Audio/Plug-Ins` へ自動でコピーしないための指定です（付けなくてもコピーしません。既定は OFF です。明示しておくと、前の構成が残ったビルドフォルダーでも OFF になります）。オプションは 1 つずつ別の引数で渡してください。
- できるもの（`build/out/SONOVEIL_artefacts/Release/` の下）: `VST3/SONOVEIL Dev.vst3`、`AU/SONOVEIL Dev.component`、`Standalone/SONOVEIL Dev.app`。DAW で使うときは、VST3 と AU を自分で `~/Library/Audio/Plug-Ins/VST3`・`~/Library/Audio/Plug-Ins/Components` へコピーします。
- 既定では、開発用の「SONOVEIL Dev」になります。製品版（インストーラーで入れるもの）とは名前も識別子も別で、DAW には別のプラグインとして並びます。

**依存**（構成のときに自動で取得します。このリポジトリーには入っていません）

| 依存 | 固定している版 | ライセンス |
|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) | 9.0.6（コミット `654bdbc7a9db0dae90849b44abe91f339e9f0768`。`external/_deps/` へ取得） | AGPLv3（JUCE のデュアルライセンスのうち） |
| [CheebowAudioKit-Shared](https://github.com/cheebow/CheebowAudioKit-Shared) | `CMakeLists.txt` の `SONOVEIL_KIT_SDK_COMMIT` の完全なコミット SHA（版は `SONOVEIL_KIT_SDK_VERSION`）。取得した中身を、同梱の `SDK-MANIFEST.json` と照合します | AGPL-3.0-or-later |

CheebowAudioKit-Shared は、CHEEBOW のプラグインシリーズの共有ライブラリーです（旧名 CheebowAudioKit-SDK。前の URL は新しい URL へ転送されます）。ライセンスは [`LICENSE`](LICENSE)、使っているソフトウェアの表記は [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) にあります。

### Windows でのビルド（開発者向け。試験段階）

**Windows 版は公開していません。** ここは、ソースから Windows（x64）の VST3 をビルドして試す開発者のための手順です。確かめた環境は、Windows 11、Visual Studio Build Tools 2022（MSVC）、CMake 4、Ninja、PowerShell 7、Git for Windows です。

```powershell
pwsh -NoProfile -File scripts\build-win.ps1 -Tests
```

```powershell
pwsh -NoProfile -File scripts\verify-win.ps1 -Strict
```

- 1 つ目は、開発版（`SONOVEIL Dev`）の VST3 とテストを `build\w` に作ります。プラグインのフォルダーへはコピーしません。Windows のパスの長さの制限を避けるため、リポジトリーは短いパスに置いてください。
- 2 つ目は、識別子、テスト、音の回帰（macOS で作った基準との比較）、pluginval を実行します。[pluginval](https://github.com/Tracktion/pluginval) は別に用意し、`-PluginvalPath` で場所を渡します。
- 自分で保存したプリセットは `%APPDATA%\CHEEBOW\SONOVEIL` に入ります。macOS 版のプリセットのファイル（`.json`）は、ブラウザーの Import で読み込めます。

### 開発用のスクリプト

```sh
scripts/build.sh debug      # ビルド (コピーしない)。SONOVEIL_COPY_PLUGIN=ON scripts/build.sh debug は ~/Library/Audio/Plug-Ins に「SONOVEIL Dev」をコピーする
scripts/test.sh debug       # ユニットテスト
scripts/validate.sh Debug   # auval + pluginval
```

`scripts/build.sh` は、既定ではプラグインをどこへもコピーしません。`SONOVEIL_COPY_PLUGIN=ON` を付けたときだけ、ビルドの後に「SONOVEIL Dev」をコピーします（`scripts/validate.sh` の auval は、コピーした AU を使います）。

ライセンス：AGPL-3.0（[`LICENSE`](LICENSE)。当面。`docs/DECISIONS.md` D-002）。使っているソフトウェアの表記は [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)。

0.2.1 のインストーラーに対応するソースコードは、このリポジトリーのタグ `v0.2.1` のコミットです。0.2.1 のリリースのページには、依存するソフトウェアを含むソース一式（`SONOVEIL-0.2.1-source-with-dependencies.tar.gz`）と、ライセンスと第三者のソフトウェアの表記・ライセンスの全文（`SONOVEIL-0.2.1-LICENSES.txt`。インストーラーに表示されるものと同じ）も置いています。JUCE に含まれる第三者のソフトウェアの一覧は [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)、そのライセンスの全文は [`licenses/ADDITIONAL_THIRD_PARTY_NOTICES.txt`](licenses/ADDITIONAL_THIRD_PARTY_NOTICES.txt) にあります。
