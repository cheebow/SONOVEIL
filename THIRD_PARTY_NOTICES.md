# Third-party notices

## JUCE 9.0.6
- https://github.com/juce-framework/JUCE（commit 654bdbc7a9db0dae90849b44abe91f339e9f0768）
- ライセンス：AGPLv3 または JUCE商用ライセンスのデュアル。SONOVEILは当面AGPL-3.0として扱う。商用で配布するには、別途JUCEの商用ライセンスが必要になる。
- JUCE のモジュールに含まれる第三者のコード（VST3 SDK、AudioUnitSDK ほか）は、下の「JUCE に含まれる第三者のソフトウェア」。

## JUCE に含まれる第三者のソフトウェア
JUCE のモジュールには、次の第三者のコードが含まれていて、プラグインと Standalone アプリの一部としてコンパイルされる（SONOVEIL が使わない部分は、リンカーが取り除いていることがある）。一覧は、インストーラーに表示する表記（英語）の行をそのまま写したもの。

- VST3 SDK 3.8.0: MIT. Copyright (c) 2025, Steinberg Media Technologies GmbH
- AudioUnitSDK 1.1.0: Apache License 2.0. Copyright Apple Inc.
- zlib 1.3.2: zlib licence. Copyright (C) 1995-2026 Jean-loup Gailly and Mark Adler
- libpng 1.6.58: PNG Reference Library License version 2. Copyright (c) The PNG Reference Library Authors and others (see the text)
- The Independent JPEG Group's JPEG software, release 10: IJG licence. Copyright (C) 1991-2026, Thomas G. Lane, Guido Vollbeding
- libwebp 1.6.0: BSD 3-Clause. Copyright (c) 2010, Google Inc.
- HarfBuzz 15.0.0: "Old MIT" licence. Copyright Google, Inc. and others (see the text)
- SheenBidi 2.9.0: Apache License 2.0. Copyright (C) 2014-2025 Muhammad Tayyab Akram
- LunaSVG 3.5.0 and PlutoVG 1.3.2: MIT. Copyright (c) 2020-2025 Samuel Ugochukwu
- libFLAC 1.5.0: BSD 3-Clause. Copyright (C) 2000-2009 Josh Coalson, Copyright (C) 2011-2023 Xiph.Org Foundation
- libogg and libvorbis 1.3.7: BSD 3-Clause. Copyright (c) 2002-2020 Xiph.Org Foundation
- libopus 1.6.1, opusfile and libopusenc: BSD 3-Clause. Copyright 2001-2023 Xiph.Org, Skype Limited, Octasic, and others (see the texts)
- PreSonus plug-in extensions (header files): public domain (as stated by JUCE). PreSonus Software Ltd.

This software is based in part on the work of the Independent JPEG Group.

JUCE's code for LV2, ARA, AAX, VST2 and Unity plug-ins is not used.

ライセンスの全文は `licenses/ADDITIONAL_THIRD_PARTY_NOTICES.txt`（JUCE のソースツリーから写したもの）。このファイルは、SONOVEIL 0.2.0 のインストーラーが SONOVEIL のライセンスと第三者の表記の後に表示する部分、リリースのページの `SONOVEIL-0.2.0-LICENSES.txt` の末尾の部分と、一字も違わない。ファイルの中の「the list above」は、この文書を指す。

## CheebowAudioKit-Shared（旧名 CheebowAudioKit-SDK）
- https://github.com/cheebow/CheebowAudioKit-Shared（CHEEBOW のプラグインシリーズの共有ライブラリー。コミットは `CMakeLists.txt` で固定。(c) CHEEBOW、SONOVEIL の作者）
- ライセンス：AGPL-3.0-or-later。パラメーターの記述子と値の変換、保存した状態の検証、JUCE の JSON パーサーへ渡す前の数値の検査、ファイルの安全な保存とフォルダーのロック、シリーズ共通の UI、ホストへの通知の中継に使う。

## CHEEBOW製品からの再利用
POLYBRISK・FMLUME（いずれもAGPL-3.0、(c) CHEEBOW）の一部をコピーしている。詳細は `docs/REUSE_LOG.md`。

## 公開されているアルゴリズム
- ピンクノイズのフィルター係数：Paul Kellet "refined" pink noise filter（music-dsp mailing list、パブリックドメインとして広く公開）。`Source/DSP/Engine.cpp` の `renderNoise` で使用。

外部のDSPライブラリ、サンプル、ウェーブテーブル素材は使っていない。内蔵ウェーブテーブルはコードで生成している（D-022）。
