# Third-party notices

## JUCE 9.0.6
- https://github.com/juce-framework/JUCE（commit 654bdbc7a9db0dae90849b44abe91f339e9f0768）
- ライセンス：AGPLv3 または JUCE商用ライセンスのデュアル。SONOVEILは当面AGPL-3.0として扱う。商用で配布するには、別途JUCEの商用ライセンスが必要になる。
- JUCEに同梱のVST3 SDK（Steinberg）はMITライセンス。AU SDKはApple。

## CheebowAudioKit-Shared（旧名 CheebowAudioKit-SDK）
- https://github.com/cheebow/CheebowAudioKit-Shared（CHEEBOW のプラグインシリーズの共有ライブラリー。コミットは `CMakeLists.txt` で固定。(c) CHEEBOW、SONOVEIL の作者）
- ライセンス：AGPL-3.0-or-later。パラメーターの記述子と値の変換、保存した状態の検証、JUCE の JSON パーサーへ渡す前の数値の検査、ファイルの安全な保存とフォルダーのロック、シリーズ共通の UI、ホストへの通知の中継に使う。

## CHEEBOW製品からの再利用
POLYBRISK・FMLUME（いずれもAGPL-3.0、(c) CHEEBOW）の一部をコピーしている。詳細は `docs/REUSE_LOG.md`。

## 公開されているアルゴリズム
- ピンクノイズのフィルター係数：Paul Kellet "refined" pink noise filter（music-dsp mailing list、パブリックドメインとして広く公開）。`Source/DSP/Engine.cpp` の `renderNoise` で使用。

外部のDSPライブラリ、サンプル、ウェーブテーブル素材は使っていない。内蔵ウェーブテーブルはコードで生成している（D-022）。
