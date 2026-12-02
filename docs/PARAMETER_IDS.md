# SONOVEIL — パラメータID一覧

`Source/Core/ParameterRegistry.cpp` が正本。この表はテスト（`Tests/ParameterRegistryTests.cpp`）でコードと順序まで照合する。

## 規則（docs/DECISIONS.md D-005）
- IDは公開後に変更・再利用しない。リネームは新IDの追加＋移行で行う。
- Choiceの選択肢は末尾にのみ追加する。
- 値はstate・プリセットとも物理値で保存する（正規化値ではない）。
- `juce::ParameterID` の versionHint は追加したリリースの番号（Phase 0 では全て1）。
- 登録順＝ホストへの公開順。末尾以外への挿入は避ける。

## 一覧
`scripts/update_param_doc.py`（`sonoveil_tests --dump-params`）で生成する。手で編集しない。Auto = ホストのオートメーション可、Mod = Mod Matrixの変調先にできる（SPEC §9.1、Phase 1後半以降）。

| ID | 名前（ホスト） | 範囲 | 既定 | 単位 | Auto | Mod |
|---|---|---|---|---|---|---|
| `master.outputGainDb` | Output Gain | -60 .. 12 (centre 0) | 0 | dB | o | - |
| `macro.sound.1` | Sound Macro 1 | 0 .. 100 | 50 | % | o | o |
| `macro.sound.2` | Sound Macro 2 | 0 .. 100 | 50 | % | o | o |
| `macro.sound.3` | Sound Macro 3 | 0 .. 100 | 50 | % | o | o |
| `macro.sound.4` | Sound Macro 4 | 0 .. 100 | 50 | % | o | o |
| `macro.sound.5` | Sound Macro 5 | 0 .. 100 | 50 | % | o | o |
| `macro.sound.6` | Sound Macro 6 | 0 .. 100 | 50 | % | o | o |
| `macro.sound.7` | Sound Macro 7 | 0 .. 100 | 50 | % | o | o |
| `macro.sound.8` | Sound Macro 8 | 0 .. 100 | 50 | % | o | o |
| `macro.fx.1` | FX Macro 1 | 0 .. 100 | 50 | % | o | o |
| `macro.fx.2` | FX Macro 2 | 0 .. 100 | 50 | % | o | o |
| `macro.fx.3` | FX Macro 3 | 0 .. 100 | 50 | % | o | o |
| `macro.fx.4` | FX Macro 4 | 0 .. 100 | 50 | % | o | o |
| `macro.fx.5` | FX Macro 5 | 0 .. 100 | 50 | % | o | o |
| `macro.fx.6` | FX Macro 6 | 0 .. 100 | 50 | % | o | o |
| `macro.fx.7` | FX Macro 7 | 0 .. 100 | 50 | % | o | o |
| `macro.fx.8` | FX Macro 8 | 0 .. 100 | 50 | % | o | o |
| `voice.polyphony` | Polyphony | 16 / 32 / 64 | 32 |  | - | - |
| `voice.bendRange` | Pitch Bend Range | 0 .. 24 | 2 | st | - | - |
| `layer.a.enabled` | Layer A Enabled | Off / On | On |  | - | - |
| `layer.a.engine` | Layer A Engine | VA / FM / Wavetable / Noise / Additive | VA |  | - | - |
| `layer.a.level` | Layer A Level | -60 .. 6 (centre -12) | 0 | dB | o | o |
| `layer.a.pan` | Layer A Pan | -100 .. 100 | 0 | % | o | o |
| `layer.a.width` | Layer A Width | 0 .. 200 | 100 | % | o | o |
| `layer.a.transpose` | Layer A Transpose | -24 .. 24 | 0 | st | o | - |
| `layer.a.fine` | Layer A Fine | -100 .. 100 | 0 | ct | o | o |
| `layer.a.keyLow` | Layer A Key Low | 0 .. 127 | 0 |  | - | - |
| `layer.a.keyHigh` | Layer A Key High | 0 .. 127 | 127 |  | - | - |
| `layer.a.velLow` | Layer A Velocity Low | 1 .. 127 | 1 |  | - | - |
| `layer.a.velHigh` | Layer A Velocity High | 1 .. 127 | 127 |  | - | - |
| `layer.a.amp.attack` | Layer A Amp Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.a.amp.attackCurve` | Layer A Amp Attack Curve | -100 .. 100 | 0 | % | o | o |
| `layer.a.amp.decay` | Layer A Amp Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.a.amp.sustain` | Layer A Amp Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.a.amp.release` | Layer A Amp Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.a.amp.velocity` | Layer A Amp Velocity | 0 .. 100 | 50 | % | o | o |
| `layer.a.filter.type` | Layer A Filter Type | LP 12 / LP 24 / HP 12 / HP 24 / BP 12 / Notch 12 / Notch 24 | LP 12 |  | - | - |
| `layer.a.filter.cutoff` | Layer A Filter Cutoff | 20 .. 20000 (centre 1000) | 20000 | Hz | o | o |
| `layer.a.filter.resonance` | Layer A Filter Resonance | 0 .. 100 | 0 | % | o | o |
| `layer.a.filter.drive` | Layer A Filter Drive | 0 .. 100 | 0 | % | o | o |
| `layer.a.filter.keytrack` | Layer A Filter Keytrack | 0 .. 100 | 0 | % | o | o |
| `layer.a.filter.envAmount` | Layer A Filter Env Amount | -5 .. 5 | 0 | oct | o | o |
| `layer.a.fenv.attack` | Layer A Filter Env Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.a.fenv.attackCurve` | Layer A Filter Env Attack Curve | -100 .. 100 | 0 | % | o | o |
| `layer.a.fenv.decay` | Layer A Filter Env Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.a.fenv.sustain` | Layer A Filter Env Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.a.fenv.release` | Layer A Filter Env Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.a.va.osc1.wave` | Layer A VA Osc1 Wave | Sine / Triangle / Saw / Pulse | Saw |  | - | - |
| `layer.a.va.osc1.pw` | Layer A VA Osc1 Pulse Width | 5 .. 95 | 50 | % | o | o |
| `layer.a.va.osc2.wave` | Layer A VA Osc2 Wave | Sine / Triangle / Saw / Pulse | Saw |  | - | - |
| `layer.a.va.osc2.pw` | Layer A VA Osc2 Pulse Width | 5 .. 95 | 50 | % | o | o |
| `layer.a.va.osc2.semi` | Layer A VA Osc2 Semi | -24 .. 24 | 0 | st | o | - |
| `layer.a.va.osc2.fine` | Layer A VA Osc2 Fine | -100 .. 100 | 0 | ct | o | o |
| `layer.a.va.mix` | Layer A VA Osc Mix | 0 .. 100 | 0 | % | o | o |
| `layer.a.va.unison` | Layer A VA Unison | 1 .. 8 | 1 |  | o | - |
| `layer.a.va.detune` | Layer A VA Detune | 0 .. 100 | 10 | ct | o | o |
| `layer.a.va.spread` | Layer A VA Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.a.va.drift` | Layer A VA Drift | 0 .. 100 | 10 | % | o | o |
| `layer.a.fm.algorithm` | Layer A FM Algorithm | 2>1 / 3>2>1 / 4>3>2>1 / 2>1 + 4>3 / 2+3>1 | 2>1 |  | - | - |
| `layer.a.fm.feedback` | Layer A FM Feedback | 0 .. 100 | 0 | % | o | o |
| `layer.a.fm.unison` | Layer A FM Unison | 1 .. 8 | 1 |  | o | - |
| `layer.a.fm.detune` | Layer A FM Detune | 0 .. 50 | 5 | ct | o | o |
| `layer.a.fm.spread` | Layer A FM Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.a.fm.op1.ratio` | Layer A FM Op1 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.a.fm.op1.detune` | Layer A FM Op1 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.a.fm.op1.level` | Layer A FM Op1 Level | 0 .. 100 | 100 | % | o | o |
| `layer.a.fm.op1.index` | Layer A FM Op1 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.a.fm.op1.attack` | Layer A FM Op1 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.a.fm.op1.decay` | Layer A FM Op1 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.a.fm.op1.sustain` | Layer A FM Op1 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.a.fm.op1.release` | Layer A FM Op1 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.a.fm.op2.ratio` | Layer A FM Op2 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.a.fm.op2.detune` | Layer A FM Op2 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.a.fm.op2.level` | Layer A FM Op2 Level | 0 .. 100 | 100 | % | o | o |
| `layer.a.fm.op2.index` | Layer A FM Op2 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.a.fm.op2.attack` | Layer A FM Op2 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.a.fm.op2.decay` | Layer A FM Op2 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.a.fm.op2.sustain` | Layer A FM Op2 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.a.fm.op2.release` | Layer A FM Op2 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.a.fm.op3.ratio` | Layer A FM Op3 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.a.fm.op3.detune` | Layer A FM Op3 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.a.fm.op3.level` | Layer A FM Op3 Level | 0 .. 100 | 100 | % | o | o |
| `layer.a.fm.op3.index` | Layer A FM Op3 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.a.fm.op3.attack` | Layer A FM Op3 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.a.fm.op3.decay` | Layer A FM Op3 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.a.fm.op3.sustain` | Layer A FM Op3 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.a.fm.op3.release` | Layer A FM Op3 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.a.fm.op4.ratio` | Layer A FM Op4 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.a.fm.op4.detune` | Layer A FM Op4 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.a.fm.op4.level` | Layer A FM Op4 Level | 0 .. 100 | 100 | % | o | o |
| `layer.a.fm.op4.index` | Layer A FM Op4 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.a.fm.op4.attack` | Layer A FM Op4 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.a.fm.op4.decay` | Layer A FM Op4 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.a.fm.op4.sustain` | Layer A FM Op4 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.a.fm.op4.release` | Layer A FM Op4 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.a.wt.table` | Layer A WT Table | Soft Morph / Glass / Vocal / Organ / Pulse Sweep | Soft Morph |  | - | - |
| `layer.a.wt.position` | Layer A WT Position | 0 .. 100 | 0 | % | o | o |
| `layer.a.wt.interpolation` | Layer A WT Interpolation | Smooth / Stepped | Smooth |  | - | - |
| `layer.a.wt.warp` | Layer A WT Warp | None / Bend / Mirror | None |  | - | - |
| `layer.a.wt.warpAmount` | Layer A WT Warp Amount | 0 .. 100 | 0 | % | o | o |
| `layer.a.wt.unison` | Layer A WT Unison | 1 .. 8 | 1 |  | o | - |
| `layer.a.wt.detune` | Layer A WT Detune | 0 .. 100 | 10 | ct | o | o |
| `layer.a.wt.spread` | Layer A WT Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.a.noise.type` | Layer A Noise Type | White / Pink / Brown | Pink |  | - | - |
| `layer.a.noise.color` | Layer A Noise Color | -100 .. 100 | 0 | % | o | o |
| `layer.a.noise.resonance` | Layer A Noise Resonance | 0 .. 100 | 0 | % | o | o |
| `layer.a.noise.decorrelation` | Layer A Noise Stereo | 0 .. 100 | 100 | % | o | o |
| `layer.a.noise.variation` | Layer A Noise Variation | 0 .. 100 | 0 | % | o | o |
| `layer.a.noise.variationRate` | Layer A Noise Variation Rate | 0.020 .. 4 (centre 0.3) | 0.3 | Hz | o | o |
| `layer.a.add.partials` | Layer A Additive Partials | 16 .. 32 | 24 |  | o | - |
| `layer.a.add.tilt` | Layer A Additive Tilt | -12 .. 6 | -6 | dB/oct | o | o |
| `layer.a.add.oddEven` | Layer A Additive Odd/Even | -100 .. 100 | 0 | % | o | o |
| `layer.a.add.inharmonicity` | Layer A Additive Inharmonicity | 0 .. 100 | 0 | % | o | o |
| `layer.a.add.octaveMix` | Layer A Additive Octave Mix | 0 .. 100 | 0 | % | o | o |
| `layer.a.add.unison` | Layer A Additive Unison | 1 .. 4 | 1 |  | o | - |
| `layer.a.add.detune` | Layer A Additive Detune | 0 .. 50 | 6 | ct | o | o |
| `layer.a.add.spread` | Layer A Additive Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.a.arp.enabled` | Layer A Arp On | Off / On | Off |  | - | - |
| `layer.a.arp.mode` | Layer A Arp Mode | Up / Down / Up-Down / Random / As Played / Chord | Up |  | - | - |
| `layer.a.arp.rate` | Layer A Arp Rate | 1/4 / 1/8 / 1/8T / 1/16 / 1/16T / 1/32 | 1/16 |  | - | - |
| `layer.a.arp.octaves` | Layer A Arp Octaves | 1 .. 4 | 1 |  | - | - |
| `layer.a.arp.gate` | Layer A Arp Gate | 5 .. 100 | 50 | % | o | o |
| `layer.a.arp.swing` | Layer A Arp Swing | 0 .. 75 | 0 | % | o | o |
| `layer.a.gate.enabled` | Layer A Gate On | Off / On | Off |  | - | - |
| `layer.a.gate.pattern` | Layer A Gate Pattern | 0 .. 65535 | 43690 |  | - | - |
| `layer.a.gate.length` | Layer A Gate Length | 1 .. 16 | 16 |  | - | - |
| `layer.a.gate.rate` | Layer A Gate Rate | 1/8 / 1/16 / 1/32 | 1/16 |  | - | - |
| `layer.a.gate.depth` | Layer A Gate Depth | 0 .. 100 | 100 | % | o | o |
| `layer.a.gate.smooth` | Layer A Gate Smooth | 0 .. 100 | 20 | % | o | o |
| `layer.b.enabled` | Layer B Enabled | Off / On | Off |  | - | - |
| `layer.b.engine` | Layer B Engine | VA / FM / Wavetable / Noise / Additive | FM |  | - | - |
| `layer.b.level` | Layer B Level | -60 .. 6 (centre -12) | 0 | dB | o | o |
| `layer.b.pan` | Layer B Pan | -100 .. 100 | 0 | % | o | o |
| `layer.b.width` | Layer B Width | 0 .. 200 | 100 | % | o | o |
| `layer.b.transpose` | Layer B Transpose | -24 .. 24 | 0 | st | o | - |
| `layer.b.fine` | Layer B Fine | -100 .. 100 | 0 | ct | o | o |
| `layer.b.keyLow` | Layer B Key Low | 0 .. 127 | 0 |  | - | - |
| `layer.b.keyHigh` | Layer B Key High | 0 .. 127 | 127 |  | - | - |
| `layer.b.velLow` | Layer B Velocity Low | 1 .. 127 | 1 |  | - | - |
| `layer.b.velHigh` | Layer B Velocity High | 1 .. 127 | 127 |  | - | - |
| `layer.b.amp.attack` | Layer B Amp Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.b.amp.attackCurve` | Layer B Amp Attack Curve | -100 .. 100 | 0 | % | o | o |
| `layer.b.amp.decay` | Layer B Amp Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.b.amp.sustain` | Layer B Amp Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.b.amp.release` | Layer B Amp Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.b.amp.velocity` | Layer B Amp Velocity | 0 .. 100 | 50 | % | o | o |
| `layer.b.filter.type` | Layer B Filter Type | LP 12 / LP 24 / HP 12 / HP 24 / BP 12 / Notch 12 / Notch 24 | LP 12 |  | - | - |
| `layer.b.filter.cutoff` | Layer B Filter Cutoff | 20 .. 20000 (centre 1000) | 20000 | Hz | o | o |
| `layer.b.filter.resonance` | Layer B Filter Resonance | 0 .. 100 | 0 | % | o | o |
| `layer.b.filter.drive` | Layer B Filter Drive | 0 .. 100 | 0 | % | o | o |
| `layer.b.filter.keytrack` | Layer B Filter Keytrack | 0 .. 100 | 0 | % | o | o |
| `layer.b.filter.envAmount` | Layer B Filter Env Amount | -5 .. 5 | 0 | oct | o | o |
| `layer.b.fenv.attack` | Layer B Filter Env Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.b.fenv.attackCurve` | Layer B Filter Env Attack Curve | -100 .. 100 | 0 | % | o | o |
| `layer.b.fenv.decay` | Layer B Filter Env Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.b.fenv.sustain` | Layer B Filter Env Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.b.fenv.release` | Layer B Filter Env Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.b.va.osc1.wave` | Layer B VA Osc1 Wave | Sine / Triangle / Saw / Pulse | Saw |  | - | - |
| `layer.b.va.osc1.pw` | Layer B VA Osc1 Pulse Width | 5 .. 95 | 50 | % | o | o |
| `layer.b.va.osc2.wave` | Layer B VA Osc2 Wave | Sine / Triangle / Saw / Pulse | Saw |  | - | - |
| `layer.b.va.osc2.pw` | Layer B VA Osc2 Pulse Width | 5 .. 95 | 50 | % | o | o |
| `layer.b.va.osc2.semi` | Layer B VA Osc2 Semi | -24 .. 24 | 0 | st | o | - |
| `layer.b.va.osc2.fine` | Layer B VA Osc2 Fine | -100 .. 100 | 0 | ct | o | o |
| `layer.b.va.mix` | Layer B VA Osc Mix | 0 .. 100 | 0 | % | o | o |
| `layer.b.va.unison` | Layer B VA Unison | 1 .. 8 | 1 |  | o | - |
| `layer.b.va.detune` | Layer B VA Detune | 0 .. 100 | 10 | ct | o | o |
| `layer.b.va.spread` | Layer B VA Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.b.va.drift` | Layer B VA Drift | 0 .. 100 | 10 | % | o | o |
| `layer.b.fm.algorithm` | Layer B FM Algorithm | 2>1 / 3>2>1 / 4>3>2>1 / 2>1 + 4>3 / 2+3>1 | 2>1 |  | - | - |
| `layer.b.fm.feedback` | Layer B FM Feedback | 0 .. 100 | 0 | % | o | o |
| `layer.b.fm.unison` | Layer B FM Unison | 1 .. 8 | 1 |  | o | - |
| `layer.b.fm.detune` | Layer B FM Detune | 0 .. 50 | 5 | ct | o | o |
| `layer.b.fm.spread` | Layer B FM Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.b.fm.op1.ratio` | Layer B FM Op1 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.b.fm.op1.detune` | Layer B FM Op1 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.b.fm.op1.level` | Layer B FM Op1 Level | 0 .. 100 | 100 | % | o | o |
| `layer.b.fm.op1.index` | Layer B FM Op1 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.b.fm.op1.attack` | Layer B FM Op1 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.b.fm.op1.decay` | Layer B FM Op1 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.b.fm.op1.sustain` | Layer B FM Op1 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.b.fm.op1.release` | Layer B FM Op1 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.b.fm.op2.ratio` | Layer B FM Op2 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.b.fm.op2.detune` | Layer B FM Op2 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.b.fm.op2.level` | Layer B FM Op2 Level | 0 .. 100 | 100 | % | o | o |
| `layer.b.fm.op2.index` | Layer B FM Op2 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.b.fm.op2.attack` | Layer B FM Op2 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.b.fm.op2.decay` | Layer B FM Op2 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.b.fm.op2.sustain` | Layer B FM Op2 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.b.fm.op2.release` | Layer B FM Op2 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.b.fm.op3.ratio` | Layer B FM Op3 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.b.fm.op3.detune` | Layer B FM Op3 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.b.fm.op3.level` | Layer B FM Op3 Level | 0 .. 100 | 100 | % | o | o |
| `layer.b.fm.op3.index` | Layer B FM Op3 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.b.fm.op3.attack` | Layer B FM Op3 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.b.fm.op3.decay` | Layer B FM Op3 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.b.fm.op3.sustain` | Layer B FM Op3 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.b.fm.op3.release` | Layer B FM Op3 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.b.fm.op4.ratio` | Layer B FM Op4 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.b.fm.op4.detune` | Layer B FM Op4 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.b.fm.op4.level` | Layer B FM Op4 Level | 0 .. 100 | 100 | % | o | o |
| `layer.b.fm.op4.index` | Layer B FM Op4 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.b.fm.op4.attack` | Layer B FM Op4 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.b.fm.op4.decay` | Layer B FM Op4 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.b.fm.op4.sustain` | Layer B FM Op4 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.b.fm.op4.release` | Layer B FM Op4 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.b.wt.table` | Layer B WT Table | Soft Morph / Glass / Vocal / Organ / Pulse Sweep | Soft Morph |  | - | - |
| `layer.b.wt.position` | Layer B WT Position | 0 .. 100 | 0 | % | o | o |
| `layer.b.wt.interpolation` | Layer B WT Interpolation | Smooth / Stepped | Smooth |  | - | - |
| `layer.b.wt.warp` | Layer B WT Warp | None / Bend / Mirror | None |  | - | - |
| `layer.b.wt.warpAmount` | Layer B WT Warp Amount | 0 .. 100 | 0 | % | o | o |
| `layer.b.wt.unison` | Layer B WT Unison | 1 .. 8 | 1 |  | o | - |
| `layer.b.wt.detune` | Layer B WT Detune | 0 .. 100 | 10 | ct | o | o |
| `layer.b.wt.spread` | Layer B WT Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.b.noise.type` | Layer B Noise Type | White / Pink / Brown | Pink |  | - | - |
| `layer.b.noise.color` | Layer B Noise Color | -100 .. 100 | 0 | % | o | o |
| `layer.b.noise.resonance` | Layer B Noise Resonance | 0 .. 100 | 0 | % | o | o |
| `layer.b.noise.decorrelation` | Layer B Noise Stereo | 0 .. 100 | 100 | % | o | o |
| `layer.b.noise.variation` | Layer B Noise Variation | 0 .. 100 | 0 | % | o | o |
| `layer.b.noise.variationRate` | Layer B Noise Variation Rate | 0.020 .. 4 (centre 0.3) | 0.3 | Hz | o | o |
| `layer.b.add.partials` | Layer B Additive Partials | 16 .. 32 | 24 |  | o | - |
| `layer.b.add.tilt` | Layer B Additive Tilt | -12 .. 6 | -6 | dB/oct | o | o |
| `layer.b.add.oddEven` | Layer B Additive Odd/Even | -100 .. 100 | 0 | % | o | o |
| `layer.b.add.inharmonicity` | Layer B Additive Inharmonicity | 0 .. 100 | 0 | % | o | o |
| `layer.b.add.octaveMix` | Layer B Additive Octave Mix | 0 .. 100 | 0 | % | o | o |
| `layer.b.add.unison` | Layer B Additive Unison | 1 .. 4 | 1 |  | o | - |
| `layer.b.add.detune` | Layer B Additive Detune | 0 .. 50 | 6 | ct | o | o |
| `layer.b.add.spread` | Layer B Additive Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.b.arp.enabled` | Layer B Arp On | Off / On | Off |  | - | - |
| `layer.b.arp.mode` | Layer B Arp Mode | Up / Down / Up-Down / Random / As Played / Chord | Up |  | - | - |
| `layer.b.arp.rate` | Layer B Arp Rate | 1/4 / 1/8 / 1/8T / 1/16 / 1/16T / 1/32 | 1/16 |  | - | - |
| `layer.b.arp.octaves` | Layer B Arp Octaves | 1 .. 4 | 1 |  | - | - |
| `layer.b.arp.gate` | Layer B Arp Gate | 5 .. 100 | 50 | % | o | o |
| `layer.b.arp.swing` | Layer B Arp Swing | 0 .. 75 | 0 | % | o | o |
| `layer.b.gate.enabled` | Layer B Gate On | Off / On | Off |  | - | - |
| `layer.b.gate.pattern` | Layer B Gate Pattern | 0 .. 65535 | 43690 |  | - | - |
| `layer.b.gate.length` | Layer B Gate Length | 1 .. 16 | 16 |  | - | - |
| `layer.b.gate.rate` | Layer B Gate Rate | 1/8 / 1/16 / 1/32 | 1/16 |  | - | - |
| `layer.b.gate.depth` | Layer B Gate Depth | 0 .. 100 | 100 | % | o | o |
| `layer.b.gate.smooth` | Layer B Gate Smooth | 0 .. 100 | 20 | % | o | o |
| `layer.c.enabled` | Layer C Enabled | Off / On | Off |  | - | - |
| `layer.c.engine` | Layer C Engine | VA / FM / Wavetable / Noise / Additive | Wavetable |  | - | - |
| `layer.c.level` | Layer C Level | -60 .. 6 (centre -12) | 0 | dB | o | o |
| `layer.c.pan` | Layer C Pan | -100 .. 100 | 0 | % | o | o |
| `layer.c.width` | Layer C Width | 0 .. 200 | 100 | % | o | o |
| `layer.c.transpose` | Layer C Transpose | -24 .. 24 | 0 | st | o | - |
| `layer.c.fine` | Layer C Fine | -100 .. 100 | 0 | ct | o | o |
| `layer.c.keyLow` | Layer C Key Low | 0 .. 127 | 0 |  | - | - |
| `layer.c.keyHigh` | Layer C Key High | 0 .. 127 | 127 |  | - | - |
| `layer.c.velLow` | Layer C Velocity Low | 1 .. 127 | 1 |  | - | - |
| `layer.c.velHigh` | Layer C Velocity High | 1 .. 127 | 127 |  | - | - |
| `layer.c.amp.attack` | Layer C Amp Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.c.amp.attackCurve` | Layer C Amp Attack Curve | -100 .. 100 | 0 | % | o | o |
| `layer.c.amp.decay` | Layer C Amp Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.c.amp.sustain` | Layer C Amp Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.c.amp.release` | Layer C Amp Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.c.amp.velocity` | Layer C Amp Velocity | 0 .. 100 | 50 | % | o | o |
| `layer.c.filter.type` | Layer C Filter Type | LP 12 / LP 24 / HP 12 / HP 24 / BP 12 / Notch 12 / Notch 24 | LP 12 |  | - | - |
| `layer.c.filter.cutoff` | Layer C Filter Cutoff | 20 .. 20000 (centre 1000) | 20000 | Hz | o | o |
| `layer.c.filter.resonance` | Layer C Filter Resonance | 0 .. 100 | 0 | % | o | o |
| `layer.c.filter.drive` | Layer C Filter Drive | 0 .. 100 | 0 | % | o | o |
| `layer.c.filter.keytrack` | Layer C Filter Keytrack | 0 .. 100 | 0 | % | o | o |
| `layer.c.filter.envAmount` | Layer C Filter Env Amount | -5 .. 5 | 0 | oct | o | o |
| `layer.c.fenv.attack` | Layer C Filter Env Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.c.fenv.attackCurve` | Layer C Filter Env Attack Curve | -100 .. 100 | 0 | % | o | o |
| `layer.c.fenv.decay` | Layer C Filter Env Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.c.fenv.sustain` | Layer C Filter Env Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.c.fenv.release` | Layer C Filter Env Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.c.va.osc1.wave` | Layer C VA Osc1 Wave | Sine / Triangle / Saw / Pulse | Saw |  | - | - |
| `layer.c.va.osc1.pw` | Layer C VA Osc1 Pulse Width | 5 .. 95 | 50 | % | o | o |
| `layer.c.va.osc2.wave` | Layer C VA Osc2 Wave | Sine / Triangle / Saw / Pulse | Saw |  | - | - |
| `layer.c.va.osc2.pw` | Layer C VA Osc2 Pulse Width | 5 .. 95 | 50 | % | o | o |
| `layer.c.va.osc2.semi` | Layer C VA Osc2 Semi | -24 .. 24 | 0 | st | o | - |
| `layer.c.va.osc2.fine` | Layer C VA Osc2 Fine | -100 .. 100 | 0 | ct | o | o |
| `layer.c.va.mix` | Layer C VA Osc Mix | 0 .. 100 | 0 | % | o | o |
| `layer.c.va.unison` | Layer C VA Unison | 1 .. 8 | 1 |  | o | - |
| `layer.c.va.detune` | Layer C VA Detune | 0 .. 100 | 10 | ct | o | o |
| `layer.c.va.spread` | Layer C VA Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.c.va.drift` | Layer C VA Drift | 0 .. 100 | 10 | % | o | o |
| `layer.c.fm.algorithm` | Layer C FM Algorithm | 2>1 / 3>2>1 / 4>3>2>1 / 2>1 + 4>3 / 2+3>1 | 2>1 |  | - | - |
| `layer.c.fm.feedback` | Layer C FM Feedback | 0 .. 100 | 0 | % | o | o |
| `layer.c.fm.unison` | Layer C FM Unison | 1 .. 8 | 1 |  | o | - |
| `layer.c.fm.detune` | Layer C FM Detune | 0 .. 50 | 5 | ct | o | o |
| `layer.c.fm.spread` | Layer C FM Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.c.fm.op1.ratio` | Layer C FM Op1 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.c.fm.op1.detune` | Layer C FM Op1 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.c.fm.op1.level` | Layer C FM Op1 Level | 0 .. 100 | 100 | % | o | o |
| `layer.c.fm.op1.index` | Layer C FM Op1 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.c.fm.op1.attack` | Layer C FM Op1 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.c.fm.op1.decay` | Layer C FM Op1 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.c.fm.op1.sustain` | Layer C FM Op1 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.c.fm.op1.release` | Layer C FM Op1 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.c.fm.op2.ratio` | Layer C FM Op2 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.c.fm.op2.detune` | Layer C FM Op2 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.c.fm.op2.level` | Layer C FM Op2 Level | 0 .. 100 | 100 | % | o | o |
| `layer.c.fm.op2.index` | Layer C FM Op2 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.c.fm.op2.attack` | Layer C FM Op2 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.c.fm.op2.decay` | Layer C FM Op2 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.c.fm.op2.sustain` | Layer C FM Op2 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.c.fm.op2.release` | Layer C FM Op2 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.c.fm.op3.ratio` | Layer C FM Op3 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.c.fm.op3.detune` | Layer C FM Op3 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.c.fm.op3.level` | Layer C FM Op3 Level | 0 .. 100 | 100 | % | o | o |
| `layer.c.fm.op3.index` | Layer C FM Op3 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.c.fm.op3.attack` | Layer C FM Op3 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.c.fm.op3.decay` | Layer C FM Op3 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.c.fm.op3.sustain` | Layer C FM Op3 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.c.fm.op3.release` | Layer C FM Op3 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.c.fm.op4.ratio` | Layer C FM Op4 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.c.fm.op4.detune` | Layer C FM Op4 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.c.fm.op4.level` | Layer C FM Op4 Level | 0 .. 100 | 100 | % | o | o |
| `layer.c.fm.op4.index` | Layer C FM Op4 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.c.fm.op4.attack` | Layer C FM Op4 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.c.fm.op4.decay` | Layer C FM Op4 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.c.fm.op4.sustain` | Layer C FM Op4 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.c.fm.op4.release` | Layer C FM Op4 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.c.wt.table` | Layer C WT Table | Soft Morph / Glass / Vocal / Organ / Pulse Sweep | Soft Morph |  | - | - |
| `layer.c.wt.position` | Layer C WT Position | 0 .. 100 | 0 | % | o | o |
| `layer.c.wt.interpolation` | Layer C WT Interpolation | Smooth / Stepped | Smooth |  | - | - |
| `layer.c.wt.warp` | Layer C WT Warp | None / Bend / Mirror | None |  | - | - |
| `layer.c.wt.warpAmount` | Layer C WT Warp Amount | 0 .. 100 | 0 | % | o | o |
| `layer.c.wt.unison` | Layer C WT Unison | 1 .. 8 | 1 |  | o | - |
| `layer.c.wt.detune` | Layer C WT Detune | 0 .. 100 | 10 | ct | o | o |
| `layer.c.wt.spread` | Layer C WT Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.c.noise.type` | Layer C Noise Type | White / Pink / Brown | Pink |  | - | - |
| `layer.c.noise.color` | Layer C Noise Color | -100 .. 100 | 0 | % | o | o |
| `layer.c.noise.resonance` | Layer C Noise Resonance | 0 .. 100 | 0 | % | o | o |
| `layer.c.noise.decorrelation` | Layer C Noise Stereo | 0 .. 100 | 100 | % | o | o |
| `layer.c.noise.variation` | Layer C Noise Variation | 0 .. 100 | 0 | % | o | o |
| `layer.c.noise.variationRate` | Layer C Noise Variation Rate | 0.020 .. 4 (centre 0.3) | 0.3 | Hz | o | o |
| `layer.c.add.partials` | Layer C Additive Partials | 16 .. 32 | 24 |  | o | - |
| `layer.c.add.tilt` | Layer C Additive Tilt | -12 .. 6 | -6 | dB/oct | o | o |
| `layer.c.add.oddEven` | Layer C Additive Odd/Even | -100 .. 100 | 0 | % | o | o |
| `layer.c.add.inharmonicity` | Layer C Additive Inharmonicity | 0 .. 100 | 0 | % | o | o |
| `layer.c.add.octaveMix` | Layer C Additive Octave Mix | 0 .. 100 | 0 | % | o | o |
| `layer.c.add.unison` | Layer C Additive Unison | 1 .. 4 | 1 |  | o | - |
| `layer.c.add.detune` | Layer C Additive Detune | 0 .. 50 | 6 | ct | o | o |
| `layer.c.add.spread` | Layer C Additive Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.c.arp.enabled` | Layer C Arp On | Off / On | Off |  | - | - |
| `layer.c.arp.mode` | Layer C Arp Mode | Up / Down / Up-Down / Random / As Played / Chord | Up |  | - | - |
| `layer.c.arp.rate` | Layer C Arp Rate | 1/4 / 1/8 / 1/8T / 1/16 / 1/16T / 1/32 | 1/16 |  | - | - |
| `layer.c.arp.octaves` | Layer C Arp Octaves | 1 .. 4 | 1 |  | - | - |
| `layer.c.arp.gate` | Layer C Arp Gate | 5 .. 100 | 50 | % | o | o |
| `layer.c.arp.swing` | Layer C Arp Swing | 0 .. 75 | 0 | % | o | o |
| `layer.c.gate.enabled` | Layer C Gate On | Off / On | Off |  | - | - |
| `layer.c.gate.pattern` | Layer C Gate Pattern | 0 .. 65535 | 43690 |  | - | - |
| `layer.c.gate.length` | Layer C Gate Length | 1 .. 16 | 16 |  | - | - |
| `layer.c.gate.rate` | Layer C Gate Rate | 1/8 / 1/16 / 1/32 | 1/16 |  | - | - |
| `layer.c.gate.depth` | Layer C Gate Depth | 0 .. 100 | 100 | % | o | o |
| `layer.c.gate.smooth` | Layer C Gate Smooth | 0 .. 100 | 20 | % | o | o |
| `layer.d.enabled` | Layer D Enabled | Off / On | Off |  | - | - |
| `layer.d.engine` | Layer D Engine | VA / FM / Wavetable / Noise / Additive | Noise |  | - | - |
| `layer.d.level` | Layer D Level | -60 .. 6 (centre -12) | 0 | dB | o | o |
| `layer.d.pan` | Layer D Pan | -100 .. 100 | 0 | % | o | o |
| `layer.d.width` | Layer D Width | 0 .. 200 | 100 | % | o | o |
| `layer.d.transpose` | Layer D Transpose | -24 .. 24 | 0 | st | o | - |
| `layer.d.fine` | Layer D Fine | -100 .. 100 | 0 | ct | o | o |
| `layer.d.keyLow` | Layer D Key Low | 0 .. 127 | 0 |  | - | - |
| `layer.d.keyHigh` | Layer D Key High | 0 .. 127 | 127 |  | - | - |
| `layer.d.velLow` | Layer D Velocity Low | 1 .. 127 | 1 |  | - | - |
| `layer.d.velHigh` | Layer D Velocity High | 1 .. 127 | 127 |  | - | - |
| `layer.d.amp.attack` | Layer D Amp Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.d.amp.attackCurve` | Layer D Amp Attack Curve | -100 .. 100 | 0 | % | o | o |
| `layer.d.amp.decay` | Layer D Amp Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.d.amp.sustain` | Layer D Amp Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.d.amp.release` | Layer D Amp Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.d.amp.velocity` | Layer D Amp Velocity | 0 .. 100 | 50 | % | o | o |
| `layer.d.filter.type` | Layer D Filter Type | LP 12 / LP 24 / HP 12 / HP 24 / BP 12 / Notch 12 / Notch 24 | LP 12 |  | - | - |
| `layer.d.filter.cutoff` | Layer D Filter Cutoff | 20 .. 20000 (centre 1000) | 20000 | Hz | o | o |
| `layer.d.filter.resonance` | Layer D Filter Resonance | 0 .. 100 | 0 | % | o | o |
| `layer.d.filter.drive` | Layer D Filter Drive | 0 .. 100 | 0 | % | o | o |
| `layer.d.filter.keytrack` | Layer D Filter Keytrack | 0 .. 100 | 0 | % | o | o |
| `layer.d.filter.envAmount` | Layer D Filter Env Amount | -5 .. 5 | 0 | oct | o | o |
| `layer.d.fenv.attack` | Layer D Filter Env Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.d.fenv.attackCurve` | Layer D Filter Env Attack Curve | -100 .. 100 | 0 | % | o | o |
| `layer.d.fenv.decay` | Layer D Filter Env Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.d.fenv.sustain` | Layer D Filter Env Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.d.fenv.release` | Layer D Filter Env Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.d.va.osc1.wave` | Layer D VA Osc1 Wave | Sine / Triangle / Saw / Pulse | Saw |  | - | - |
| `layer.d.va.osc1.pw` | Layer D VA Osc1 Pulse Width | 5 .. 95 | 50 | % | o | o |
| `layer.d.va.osc2.wave` | Layer D VA Osc2 Wave | Sine / Triangle / Saw / Pulse | Saw |  | - | - |
| `layer.d.va.osc2.pw` | Layer D VA Osc2 Pulse Width | 5 .. 95 | 50 | % | o | o |
| `layer.d.va.osc2.semi` | Layer D VA Osc2 Semi | -24 .. 24 | 0 | st | o | - |
| `layer.d.va.osc2.fine` | Layer D VA Osc2 Fine | -100 .. 100 | 0 | ct | o | o |
| `layer.d.va.mix` | Layer D VA Osc Mix | 0 .. 100 | 0 | % | o | o |
| `layer.d.va.unison` | Layer D VA Unison | 1 .. 8 | 1 |  | o | - |
| `layer.d.va.detune` | Layer D VA Detune | 0 .. 100 | 10 | ct | o | o |
| `layer.d.va.spread` | Layer D VA Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.d.va.drift` | Layer D VA Drift | 0 .. 100 | 10 | % | o | o |
| `layer.d.fm.algorithm` | Layer D FM Algorithm | 2>1 / 3>2>1 / 4>3>2>1 / 2>1 + 4>3 / 2+3>1 | 2>1 |  | - | - |
| `layer.d.fm.feedback` | Layer D FM Feedback | 0 .. 100 | 0 | % | o | o |
| `layer.d.fm.unison` | Layer D FM Unison | 1 .. 8 | 1 |  | o | - |
| `layer.d.fm.detune` | Layer D FM Detune | 0 .. 50 | 5 | ct | o | o |
| `layer.d.fm.spread` | Layer D FM Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.d.fm.op1.ratio` | Layer D FM Op1 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.d.fm.op1.detune` | Layer D FM Op1 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.d.fm.op1.level` | Layer D FM Op1 Level | 0 .. 100 | 100 | % | o | o |
| `layer.d.fm.op1.index` | Layer D FM Op1 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.d.fm.op1.attack` | Layer D FM Op1 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.d.fm.op1.decay` | Layer D FM Op1 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.d.fm.op1.sustain` | Layer D FM Op1 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.d.fm.op1.release` | Layer D FM Op1 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.d.fm.op2.ratio` | Layer D FM Op2 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.d.fm.op2.detune` | Layer D FM Op2 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.d.fm.op2.level` | Layer D FM Op2 Level | 0 .. 100 | 100 | % | o | o |
| `layer.d.fm.op2.index` | Layer D FM Op2 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.d.fm.op2.attack` | Layer D FM Op2 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.d.fm.op2.decay` | Layer D FM Op2 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.d.fm.op2.sustain` | Layer D FM Op2 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.d.fm.op2.release` | Layer D FM Op2 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.d.fm.op3.ratio` | Layer D FM Op3 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.d.fm.op3.detune` | Layer D FM Op3 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.d.fm.op3.level` | Layer D FM Op3 Level | 0 .. 100 | 100 | % | o | o |
| `layer.d.fm.op3.index` | Layer D FM Op3 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.d.fm.op3.attack` | Layer D FM Op3 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.d.fm.op3.decay` | Layer D FM Op3 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.d.fm.op3.sustain` | Layer D FM Op3 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.d.fm.op3.release` | Layer D FM Op3 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.d.fm.op4.ratio` | Layer D FM Op4 Ratio | 0.125 .. 16 (centre 2) | 1 |  | o | o |
| `layer.d.fm.op4.detune` | Layer D FM Op4 Detune | -50 .. 50 | 0 | ct | o | o |
| `layer.d.fm.op4.level` | Layer D FM Op4 Level | 0 .. 100 | 100 | % | o | o |
| `layer.d.fm.op4.index` | Layer D FM Op4 Index | 0 .. 8 | 0 | rad | o | o |
| `layer.d.fm.op4.attack` | Layer D FM Op4 Attack | 0.001 .. 120 (centre 1) | 0.01 | s | o | o |
| `layer.d.fm.op4.decay` | Layer D FM Op4 Decay | 0.001 .. 120 (centre 1) | 1 | s | o | o |
| `layer.d.fm.op4.sustain` | Layer D FM Op4 Sustain | 0 .. 100 | 100 | % | o | o |
| `layer.d.fm.op4.release` | Layer D FM Op4 Release | 0.001 .. 120 (centre 1) | 0.5 | s | o | o |
| `layer.d.wt.table` | Layer D WT Table | Soft Morph / Glass / Vocal / Organ / Pulse Sweep | Soft Morph |  | - | - |
| `layer.d.wt.position` | Layer D WT Position | 0 .. 100 | 0 | % | o | o |
| `layer.d.wt.interpolation` | Layer D WT Interpolation | Smooth / Stepped | Smooth |  | - | - |
| `layer.d.wt.warp` | Layer D WT Warp | None / Bend / Mirror | None |  | - | - |
| `layer.d.wt.warpAmount` | Layer D WT Warp Amount | 0 .. 100 | 0 | % | o | o |
| `layer.d.wt.unison` | Layer D WT Unison | 1 .. 8 | 1 |  | o | - |
| `layer.d.wt.detune` | Layer D WT Detune | 0 .. 100 | 10 | ct | o | o |
| `layer.d.wt.spread` | Layer D WT Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.d.noise.type` | Layer D Noise Type | White / Pink / Brown | Pink |  | - | - |
| `layer.d.noise.color` | Layer D Noise Color | -100 .. 100 | 0 | % | o | o |
| `layer.d.noise.resonance` | Layer D Noise Resonance | 0 .. 100 | 0 | % | o | o |
| `layer.d.noise.decorrelation` | Layer D Noise Stereo | 0 .. 100 | 100 | % | o | o |
| `layer.d.noise.variation` | Layer D Noise Variation | 0 .. 100 | 0 | % | o | o |
| `layer.d.noise.variationRate` | Layer D Noise Variation Rate | 0.020 .. 4 (centre 0.3) | 0.3 | Hz | o | o |
| `layer.d.add.partials` | Layer D Additive Partials | 16 .. 32 | 24 |  | o | - |
| `layer.d.add.tilt` | Layer D Additive Tilt | -12 .. 6 | -6 | dB/oct | o | o |
| `layer.d.add.oddEven` | Layer D Additive Odd/Even | -100 .. 100 | 0 | % | o | o |
| `layer.d.add.inharmonicity` | Layer D Additive Inharmonicity | 0 .. 100 | 0 | % | o | o |
| `layer.d.add.octaveMix` | Layer D Additive Octave Mix | 0 .. 100 | 0 | % | o | o |
| `layer.d.add.unison` | Layer D Additive Unison | 1 .. 4 | 1 |  | o | - |
| `layer.d.add.detune` | Layer D Additive Detune | 0 .. 50 | 6 | ct | o | o |
| `layer.d.add.spread` | Layer D Additive Stereo Spread | 0 .. 100 | 50 | % | o | o |
| `layer.d.arp.enabled` | Layer D Arp On | Off / On | Off |  | - | - |
| `layer.d.arp.mode` | Layer D Arp Mode | Up / Down / Up-Down / Random / As Played / Chord | Up |  | - | - |
| `layer.d.arp.rate` | Layer D Arp Rate | 1/4 / 1/8 / 1/8T / 1/16 / 1/16T / 1/32 | 1/16 |  | - | - |
| `layer.d.arp.octaves` | Layer D Arp Octaves | 1 .. 4 | 1 |  | - | - |
| `layer.d.arp.gate` | Layer D Arp Gate | 5 .. 100 | 50 | % | o | o |
| `layer.d.arp.swing` | Layer D Arp Swing | 0 .. 75 | 0 | % | o | o |
| `layer.d.gate.enabled` | Layer D Gate On | Off / On | Off |  | - | - |
| `layer.d.gate.pattern` | Layer D Gate Pattern | 0 .. 65535 | 43690 |  | - | - |
| `layer.d.gate.length` | Layer D Gate Length | 1 .. 16 | 16 |  | - | - |
| `layer.d.gate.rate` | Layer D Gate Rate | 1/8 / 1/16 / 1/32 | 1/16 |  | - | - |
| `layer.d.gate.depth` | Layer D Gate Depth | 0 .. 100 | 100 | % | o | o |
| `layer.d.gate.smooth` | Layer D Gate Smooth | 0 .. 100 | 20 | % | o | o |
| `mod.lfo1.rate` | LFO 1 Rate | 0.001 .. 20 (centre 1) | 0.5 | Hz | o | o |
| `mod.lfo1.shape` | LFO 1 Shape | Sine / Triangle / Saw / Square / S&H | Sine |  | - | - |
| `mod.lfo1.sync` | LFO 1 Tempo Sync | Off / On | Off |  | - | - |
| `mod.lfo1.division` | LFO 1 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.lfo1.phase` | LFO 1 Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo2.rate` | LFO 2 Rate | 0.001 .. 20 (centre 1) | 0.5 | Hz | o | o |
| `mod.lfo2.shape` | LFO 2 Shape | Sine / Triangle / Saw / Square / S&H | Sine |  | - | - |
| `mod.lfo2.sync` | LFO 2 Tempo Sync | Off / On | Off |  | - | - |
| `mod.lfo2.division` | LFO 2 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.lfo2.phase` | LFO 2 Phase | 0 .. 100 | 0 | % | o | - |
| `xy.1.x` | XY 1 X | 0 .. 100 | 50 | % | o | o |
| `xy.1.y` | XY 1 Y | 0 .. 100 | 50 | % | o | o |
| `xy.2.x` | XY 2 X | 0 .. 100 | 50 | % | o | o |
| `xy.2.y` | XY 2 Y | 0 .. 100 | 50 | % | o | o |
| `mod.seq1.rate` | Step Seq Rate | 1/4 / 1/8 / 1/16 / 1/32 / 1/8T / 1/16T / 1/2 / 1 bar | 1/8 |  | - | - |
| `mod.seq1.length` | Step Seq Length | 1 .. 64 | 8 |  | - | - |
| `mod.seq1.glide` | Step Seq Glide | 0 .. 100 | 0 | % | o | o |
| `layer.a.depth` | Layer A Depth | 0 .. 100 | 0 | % | o | o |
| `layer.a.elevation` | Layer A Elevation | -100 .. 100 | 0 | % | o | o |
| `layer.a.diffusion` | Layer A Diffusion | 0 .. 100 | 0 | % | o | o |
| `layer.b.depth` | Layer B Depth | 0 .. 100 | 0 | % | o | o |
| `layer.b.elevation` | Layer B Elevation | -100 .. 100 | 0 | % | o | o |
| `layer.b.diffusion` | Layer B Diffusion | 0 .. 100 | 0 | % | o | o |
| `layer.c.depth` | Layer C Depth | 0 .. 100 | 0 | % | o | o |
| `layer.c.elevation` | Layer C Elevation | -100 .. 100 | 0 | % | o | o |
| `layer.c.diffusion` | Layer C Diffusion | 0 .. 100 | 0 | % | o | o |
| `layer.d.depth` | Layer D Depth | 0 .. 100 | 0 | % | o | o |
| `layer.d.elevation` | Layer D Elevation | -100 .. 100 | 0 | % | o | o |
| `layer.d.diffusion` | Layer D Diffusion | 0 .. 100 | 0 | % | o | o |
| `space.pan` | Space Pan | -100 .. 100 | 0 | % | o | o |
| `space.width` | Space Width | 0 .. 200 | 100 | % | o | o |
| `space.depth` | Space Depth | -100 .. 100 | 0 | % | o | o |
| `space.elevation` | Space Elevation | -100 .. 100 | 0 | % | o | o |
| `space.diffusion` | Space Diffusion | 0 .. 100 | 0 | % | o | o |
| `space.size` | Space Size | 0 .. 100 | 50 | % | o | o |
| `space.motion` | Space Motion | 0 .. 100 | 0 | % | o | o |
| `space.lowMono` | Space Low Mono | 0 .. 100 | 0 | % | o | o |
| `space.xover1` | Space Crossover 1 | 40 .. 500 (centre 120) | 120 | Hz | o | o |
| `space.xover2` | Space Crossover 2 | 150 .. 4000 (centre 600) | 600 | Hz | o | o |
| `space.xover3` | Space Crossover 3 | 800 .. 16000 (centre 3000) | 3000 | Hz | o | o |
| `space.band1.width` | Space Band 1 Width | 0 .. 200 | 100 | % | o | o |
| `space.band1.gain` | Space Band 1 Gain | -24 .. 12 | 0 | dB | o | o |
| `space.band1.mono` | Space Band 1 Mono | Off / On | Off |  | o | - |
| `space.band1.solo` | Space Band 1 Solo | Off / On | Off |  | - | - |
| `space.band2.width` | Space Band 2 Width | 0 .. 200 | 100 | % | o | o |
| `space.band2.gain` | Space Band 2 Gain | -24 .. 12 | 0 | dB | o | o |
| `space.band2.mono` | Space Band 2 Mono | Off / On | Off |  | o | - |
| `space.band2.solo` | Space Band 2 Solo | Off / On | Off |  | - | - |
| `space.band3.width` | Space Band 3 Width | 0 .. 200 | 100 | % | o | o |
| `space.band3.gain` | Space Band 3 Gain | -24 .. 12 | 0 | dB | o | o |
| `space.band3.mono` | Space Band 3 Mono | Off / On | Off |  | o | - |
| `space.band3.solo` | Space Band 3 Solo | Off / On | Off |  | - | - |
| `space.band4.width` | Space Band 4 Width | 0 .. 200 | 100 | % | o | o |
| `space.band4.gain` | Space Band 4 Gain | -24 .. 12 | 0 | dB | o | o |
| `space.band4.mono` | Space Band 4 Mono | Off / On | Off |  | o | - |
| `space.band4.solo` | Space Band 4 Solo | Off / On | Off |  | - | - |
| `mod.lfo1.scope` | LFO 1 Scope | Global / Poly | Global |  | - | - |
| `mod.lfo1.mode` | LFO 1 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.lfo1.offset` | LFO 1 Offset | -100 .. 100 | 0 | % | o | o |
| `mod.lfo1.delay` | LFO 1 Delay | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo1.fade` | LFO 1 Fade In | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo1.smooth` | LFO 1 Smoothing | 0 .. 100 | 0 | % | o | - |
| `mod.lfo1.voicePhase` | LFO 1 Voice Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo2.scope` | LFO 2 Scope | Global / Poly | Global |  | - | - |
| `mod.lfo2.mode` | LFO 2 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.lfo2.offset` | LFO 2 Offset | -100 .. 100 | 0 | % | o | o |
| `mod.lfo2.delay` | LFO 2 Delay | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo2.fade` | LFO 2 Fade In | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo2.smooth` | LFO 2 Smoothing | 0 .. 100 | 0 | % | o | - |
| `mod.lfo2.voicePhase` | LFO 2 Voice Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo3.rate` | LFO 3 Rate | 0.001 .. 20 (centre 1) | 0.5 | Hz | o | o |
| `mod.lfo3.shape` | LFO 3 Shape | Sine / Triangle / Saw / Square / S&H | Sine |  | - | - |
| `mod.lfo3.sync` | LFO 3 Tempo Sync | Off / On | Off |  | - | - |
| `mod.lfo3.division` | LFO 3 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.lfo3.phase` | LFO 3 Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo3.scope` | LFO 3 Scope | Global / Poly | Global |  | - | - |
| `mod.lfo3.mode` | LFO 3 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.lfo3.offset` | LFO 3 Offset | -100 .. 100 | 0 | % | o | o |
| `mod.lfo3.delay` | LFO 3 Delay | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo3.fade` | LFO 3 Fade In | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo3.smooth` | LFO 3 Smoothing | 0 .. 100 | 0 | % | o | - |
| `mod.lfo3.voicePhase` | LFO 3 Voice Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo4.rate` | LFO 4 Rate | 0.001 .. 20 (centre 1) | 0.5 | Hz | o | o |
| `mod.lfo4.shape` | LFO 4 Shape | Sine / Triangle / Saw / Square / S&H | Sine |  | - | - |
| `mod.lfo4.sync` | LFO 4 Tempo Sync | Off / On | Off |  | - | - |
| `mod.lfo4.division` | LFO 4 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.lfo4.phase` | LFO 4 Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo4.scope` | LFO 4 Scope | Global / Poly | Global |  | - | - |
| `mod.lfo4.mode` | LFO 4 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.lfo4.offset` | LFO 4 Offset | -100 .. 100 | 0 | % | o | o |
| `mod.lfo4.delay` | LFO 4 Delay | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo4.fade` | LFO 4 Fade In | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo4.smooth` | LFO 4 Smoothing | 0 .. 100 | 0 | % | o | - |
| `mod.lfo4.voicePhase` | LFO 4 Voice Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo5.rate` | LFO 5 Rate | 0.001 .. 20 (centre 1) | 0.5 | Hz | o | o |
| `mod.lfo5.shape` | LFO 5 Shape | Sine / Triangle / Saw / Square / S&H | Sine |  | - | - |
| `mod.lfo5.sync` | LFO 5 Tempo Sync | Off / On | Off |  | - | - |
| `mod.lfo5.division` | LFO 5 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.lfo5.phase` | LFO 5 Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo5.scope` | LFO 5 Scope | Global / Poly | Global |  | - | - |
| `mod.lfo5.mode` | LFO 5 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.lfo5.offset` | LFO 5 Offset | -100 .. 100 | 0 | % | o | o |
| `mod.lfo5.delay` | LFO 5 Delay | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo5.fade` | LFO 5 Fade In | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo5.smooth` | LFO 5 Smoothing | 0 .. 100 | 0 | % | o | - |
| `mod.lfo5.voicePhase` | LFO 5 Voice Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo6.rate` | LFO 6 Rate | 0.001 .. 20 (centre 1) | 0.5 | Hz | o | o |
| `mod.lfo6.shape` | LFO 6 Shape | Sine / Triangle / Saw / Square / S&H | Sine |  | - | - |
| `mod.lfo6.sync` | LFO 6 Tempo Sync | Off / On | Off |  | - | - |
| `mod.lfo6.division` | LFO 6 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.lfo6.phase` | LFO 6 Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo6.scope` | LFO 6 Scope | Global / Poly | Global |  | - | - |
| `mod.lfo6.mode` | LFO 6 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.lfo6.offset` | LFO 6 Offset | -100 .. 100 | 0 | % | o | o |
| `mod.lfo6.delay` | LFO 6 Delay | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo6.fade` | LFO 6 Fade In | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo6.smooth` | LFO 6 Smoothing | 0 .. 100 | 0 | % | o | - |
| `mod.lfo6.voicePhase` | LFO 6 Voice Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo7.rate` | LFO 7 Rate | 0.001 .. 20 (centre 1) | 0.5 | Hz | o | o |
| `mod.lfo7.shape` | LFO 7 Shape | Sine / Triangle / Saw / Square / S&H | Sine |  | - | - |
| `mod.lfo7.sync` | LFO 7 Tempo Sync | Off / On | Off |  | - | - |
| `mod.lfo7.division` | LFO 7 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.lfo7.phase` | LFO 7 Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo7.scope` | LFO 7 Scope | Global / Poly | Global |  | - | - |
| `mod.lfo7.mode` | LFO 7 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.lfo7.offset` | LFO 7 Offset | -100 .. 100 | 0 | % | o | o |
| `mod.lfo7.delay` | LFO 7 Delay | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo7.fade` | LFO 7 Fade In | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo7.smooth` | LFO 7 Smoothing | 0 .. 100 | 0 | % | o | - |
| `mod.lfo7.voicePhase` | LFO 7 Voice Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo8.rate` | LFO 8 Rate | 0.001 .. 20 (centre 1) | 0.5 | Hz | o | o |
| `mod.lfo8.shape` | LFO 8 Shape | Sine / Triangle / Saw / Square / S&H | Sine |  | - | - |
| `mod.lfo8.sync` | LFO 8 Tempo Sync | Off / On | Off |  | - | - |
| `mod.lfo8.division` | LFO 8 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.lfo8.phase` | LFO 8 Phase | 0 .. 100 | 0 | % | o | - |
| `mod.lfo8.scope` | LFO 8 Scope | Global / Poly | Global |  | - | - |
| `mod.lfo8.mode` | LFO 8 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.lfo8.offset` | LFO 8 Offset | -100 .. 100 | 0 | % | o | o |
| `mod.lfo8.delay` | LFO 8 Delay | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo8.fade` | LFO 8 Fade In | 0 .. 10 (centre 1) | 0 | s | o | - |
| `mod.lfo8.smooth` | LFO 8 Smoothing | 0 .. 100 | 0 | % | o | - |
| `mod.lfo8.voicePhase` | LFO 8 Voice Phase | 0 .. 100 | 0 | % | o | - |
| `mod.mseg1.scope` | MSEG 1 Scope | Global / Poly | Global |  | - | - |
| `mod.mseg1.mode` | MSEG 1 Time Mode | Free / Note Trigger / Transport / One Shot | Note Trigger |  | - | - |
| `mod.mseg1.time` | MSEG 1 Time | 0.010 .. 60 (centre 2) | 2 | s | o | o |
| `mod.mseg1.sync` | MSEG 1 Tempo Sync | Off / On | Off |  | - | - |
| `mod.mseg1.division` | MSEG 1 Sync Length | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.mseg2.scope` | MSEG 2 Scope | Global / Poly | Global |  | - | - |
| `mod.mseg2.mode` | MSEG 2 Time Mode | Free / Note Trigger / Transport / One Shot | Note Trigger |  | - | - |
| `mod.mseg2.time` | MSEG 2 Time | 0.010 .. 60 (centre 2) | 2 | s | o | o |
| `mod.mseg2.sync` | MSEG 2 Tempo Sync | Off / On | Off |  | - | - |
| `mod.mseg2.division` | MSEG 2 Sync Length | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.mseg3.scope` | MSEG 3 Scope | Global / Poly | Global |  | - | - |
| `mod.mseg3.mode` | MSEG 3 Time Mode | Free / Note Trigger / Transport / One Shot | Note Trigger |  | - | - |
| `mod.mseg3.time` | MSEG 3 Time | 0.010 .. 60 (centre 2) | 2 | s | o | o |
| `mod.mseg3.sync` | MSEG 3 Tempo Sync | Off / On | Off |  | - | - |
| `mod.mseg3.division` | MSEG 3 Sync Length | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.mseg4.scope` | MSEG 4 Scope | Global / Poly | Global |  | - | - |
| `mod.mseg4.mode` | MSEG 4 Time Mode | Free / Note Trigger / Transport / One Shot | Note Trigger |  | - | - |
| `mod.mseg4.time` | MSEG 4 Time | 0.010 .. 60 (centre 2) | 2 | s | o | o |
| `mod.mseg4.sync` | MSEG 4 Tempo Sync | Off / On | Off |  | - | - |
| `mod.mseg4.division` | MSEG 4 Sync Length | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.mseg5.scope` | MSEG 5 Scope | Global / Poly | Global |  | - | - |
| `mod.mseg5.mode` | MSEG 5 Time Mode | Free / Note Trigger / Transport / One Shot | Note Trigger |  | - | - |
| `mod.mseg5.time` | MSEG 5 Time | 0.010 .. 60 (centre 2) | 2 | s | o | o |
| `mod.mseg5.sync` | MSEG 5 Tempo Sync | Off / On | Off |  | - | - |
| `mod.mseg5.division` | MSEG 5 Sync Length | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.mseg6.scope` | MSEG 6 Scope | Global / Poly | Global |  | - | - |
| `mod.mseg6.mode` | MSEG 6 Time Mode | Free / Note Trigger / Transport / One Shot | Note Trigger |  | - | - |
| `mod.mseg6.time` | MSEG 6 Time | 0.010 .. 60 (centre 2) | 2 | s | o | o |
| `mod.mseg6.sync` | MSEG 6 Tempo Sync | Off / On | Off |  | - | - |
| `mod.mseg6.division` | MSEG 6 Sync Length | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.mseg7.scope` | MSEG 7 Scope | Global / Poly | Global |  | - | - |
| `mod.mseg7.mode` | MSEG 7 Time Mode | Free / Note Trigger / Transport / One Shot | Note Trigger |  | - | - |
| `mod.mseg7.time` | MSEG 7 Time | 0.010 .. 60 (centre 2) | 2 | s | o | o |
| `mod.mseg7.sync` | MSEG 7 Tempo Sync | Off / On | Off |  | - | - |
| `mod.mseg7.division` | MSEG 7 Sync Length | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.mseg8.scope` | MSEG 8 Scope | Global / Poly | Global |  | - | - |
| `mod.mseg8.mode` | MSEG 8 Time Mode | Free / Note Trigger / Transport / One Shot | Note Trigger |  | - | - |
| `mod.mseg8.time` | MSEG 8 Time | 0.010 .. 60 (centre 2) | 2 | s | o | o |
| `mod.mseg8.sync` | MSEG 8 Tempo Sync | Off / On | Off |  | - | - |
| `mod.mseg8.division` | MSEG 8 Sync Length | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1 bar |  | - | - |
| `mod.random1.scope` | Random 1 Scope | Global / Poly | Global |  | - | - |
| `mod.random1.mode` | Random 1 Time Mode | Free / Note Trigger / Transport / One Shot | Free |  | - | - |
| `mod.random1.type` | Random 1 Type | S&H / Smooth / Walk / Organic | Smooth |  | - | - |
| `mod.random1.rate` | Random 1 Rate | 0.010 .. 50 (centre 2) | 1 | Hz | o | o |
| `mod.random1.sync` | Random 1 Tempo Sync | Off / On | Off |  | - | - |
| `mod.random1.division` | Random 1 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1/4 |  | - | - |
| `mod.random1.smooth` | Random 1 Smoothing | 0 .. 100 | 0 | % | o | o |
| `mod.random1.seed` | Random 1 Seed | 0 .. 9999 | 1007 |  | - | - |
| `mod.random2.scope` | Random 2 Scope | Global / Poly | Global |  | - | - |
| `mod.random2.mode` | Random 2 Time Mode | Free / Note Trigger / Transport / One Shot | Free |  | - | - |
| `mod.random2.type` | Random 2 Type | S&H / Smooth / Walk / Organic | Smooth |  | - | - |
| `mod.random2.rate` | Random 2 Rate | 0.010 .. 50 (centre 2) | 1 | Hz | o | o |
| `mod.random2.sync` | Random 2 Tempo Sync | Off / On | Off |  | - | - |
| `mod.random2.division` | Random 2 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1/4 |  | - | - |
| `mod.random2.smooth` | Random 2 Smoothing | 0 .. 100 | 0 | % | o | o |
| `mod.random2.seed` | Random 2 Seed | 0 .. 9999 | 2007 |  | - | - |
| `mod.random3.scope` | Random 3 Scope | Global / Poly | Global |  | - | - |
| `mod.random3.mode` | Random 3 Time Mode | Free / Note Trigger / Transport / One Shot | Free |  | - | - |
| `mod.random3.type` | Random 3 Type | S&H / Smooth / Walk / Organic | Smooth |  | - | - |
| `mod.random3.rate` | Random 3 Rate | 0.010 .. 50 (centre 2) | 1 | Hz | o | o |
| `mod.random3.sync` | Random 3 Tempo Sync | Off / On | Off |  | - | - |
| `mod.random3.division` | Random 3 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1/4 |  | - | - |
| `mod.random3.smooth` | Random 3 Smoothing | 0 .. 100 | 0 | % | o | o |
| `mod.random3.seed` | Random 3 Seed | 0 .. 9999 | 3007 |  | - | - |
| `mod.random4.scope` | Random 4 Scope | Global / Poly | Global |  | - | - |
| `mod.random4.mode` | Random 4 Time Mode | Free / Note Trigger / Transport / One Shot | Free |  | - | - |
| `mod.random4.type` | Random 4 Type | S&H / Smooth / Walk / Organic | Smooth |  | - | - |
| `mod.random4.rate` | Random 4 Rate | 0.010 .. 50 (centre 2) | 1 | Hz | o | o |
| `mod.random4.sync` | Random 4 Tempo Sync | Off / On | Off |  | - | - |
| `mod.random4.division` | Random 4 Sync Division | 1/16 / 1/8 / 1/4 / 1/2 / 1 bar / 2 bars / 4 bars / 8 bars / 1/32 / 1/16T / 1/8T / 1/4T / 1/2T / 1/16D / 1/8D / 1/4D / 16 bars / 32 bars / 64 bars / 128 bars | 1/4 |  | - | - |
| `mod.random4.smooth` | Random 4 Smoothing | 0 .. 100 | 0 | % | o | o |
| `mod.random4.seed` | Random 4 Seed | 0 .. 9999 | 4007 |  | - | - |
| `mod.seq1.scope` | Step Seq 1 Scope | Global / Poly | Global |  | - | - |
| `mod.seq1.mode` | Step Seq 1 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.seq2.rate` | Step Seq 2 Rate | 1/4 / 1/8 / 1/16 / 1/32 / 1/8T / 1/16T / 1/2 / 1 bar | 1/8 |  | - | - |
| `mod.seq2.length` | Step Seq 2 Length | 1 .. 64 | 8 |  | - | - |
| `mod.seq2.glide` | Step Seq 2 Glide | 0 .. 100 | 0 | % | o | o |
| `mod.seq2.scope` | Step Seq 2 Scope | Global / Poly | Global |  | - | - |
| `mod.seq2.mode` | Step Seq 2 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.seq3.rate` | Step Seq 3 Rate | 1/4 / 1/8 / 1/16 / 1/32 / 1/8T / 1/16T / 1/2 / 1 bar | 1/8 |  | - | - |
| `mod.seq3.length` | Step Seq 3 Length | 1 .. 64 | 8 |  | - | - |
| `mod.seq3.glide` | Step Seq 3 Glide | 0 .. 100 | 0 | % | o | o |
| `mod.seq3.scope` | Step Seq 3 Scope | Global / Poly | Global |  | - | - |
| `mod.seq3.mode` | Step Seq 3 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.seq4.rate` | Step Seq 4 Rate | 1/4 / 1/8 / 1/16 / 1/32 / 1/8T / 1/16T / 1/2 / 1 bar | 1/8 |  | - | - |
| `mod.seq4.length` | Step Seq 4 Length | 1 .. 64 | 8 |  | - | - |
| `mod.seq4.glide` | Step Seq 4 Glide | 0 .. 100 | 0 | % | o | o |
| `mod.seq4.scope` | Step Seq 4 Scope | Global / Poly | Global |  | - | - |
| `mod.seq4.mode` | Step Seq 4 Time Mode | Free / Note Trigger / Transport / One Shot | Transport |  | - | - |
| `mod.follower1.input` | Follower 1 Input | Layer A / Layer B / Layer C / Layer D / Master (pre-FX) / Sidechain | Master (pre-FX) |  | - | - |
| `mod.follower1.attack` | Follower 1 Attack | 1 .. 1000 (centre 30) | 20 | ms | o | o |
| `mod.follower1.release` | Follower 1 Release | 10 .. 5000 (centre 300) | 300 | ms | o | o |
| `mod.follower1.gain` | Follower 1 Sensitivity | -24 .. 24 | 0 | dB | o | o |
| `mod.follower2.input` | Follower 2 Input | Layer A / Layer B / Layer C / Layer D / Master (pre-FX) / Sidechain | Master (pre-FX) |  | - | - |
| `mod.follower2.attack` | Follower 2 Attack | 1 .. 1000 (centre 30) | 20 | ms | o | o |
| `mod.follower2.release` | Follower 2 Release | 10 .. 5000 (centre 300) | 300 | ms | o | o |
| `mod.follower2.gain` | Follower 2 Sensitivity | -24 .. 24 | 0 | dB | o | o |
| `mod.speed` | Motion Speed | 25 .. 400 (centre 100) | 100 | % | o | o |
| `mod.math1.op` | Math 1 Operation | Add / Multiply / Min / Max / Invert / Quantize / Slew / Clamp / S&H / Lag / Curve | Add |  | - | - |
| `mod.math1.inA` | Math 1 Input A | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math1.inB` | Math 1 Input B | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math1.amount` | Math 1 Amount | 0 .. 100 | 50 | % | o | o |
| `mod.math2.op` | Math 2 Operation | Add / Multiply / Min / Max / Invert / Quantize / Slew / Clamp / S&H / Lag / Curve | Add |  | - | - |
| `mod.math2.inA` | Math 2 Input A | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math2.inB` | Math 2 Input B | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math2.amount` | Math 2 Amount | 0 .. 100 | 50 | % | o | o |
| `mod.math3.op` | Math 3 Operation | Add / Multiply / Min / Max / Invert / Quantize / Slew / Clamp / S&H / Lag / Curve | Add |  | - | - |
| `mod.math3.inA` | Math 3 Input A | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math3.inB` | Math 3 Input B | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math3.amount` | Math 3 Amount | 0 .. 100 | 50 | % | o | o |
| `mod.math4.op` | Math 4 Operation | Add / Multiply / Min / Max / Invert / Quantize / Slew / Clamp / S&H / Lag / Curve | Add |  | - | - |
| `mod.math4.inA` | Math 4 Input A | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math4.inB` | Math 4 Input B | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math4.amount` | Math 4 Amount | 0 .. 100 | 50 | % | o | o |
| `mod.math5.op` | Math 5 Operation | Add / Multiply / Min / Max / Invert / Quantize / Slew / Clamp / S&H / Lag / Curve | Add |  | - | - |
| `mod.math5.inA` | Math 5 Input A | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math5.inB` | Math 5 Input B | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math5.amount` | Math 5 Amount | 0 .. 100 | 50 | % | o | o |
| `mod.math6.op` | Math 6 Operation | Add / Multiply / Min / Max / Invert / Quantize / Slew / Clamp / S&H / Lag / Curve | Add |  | - | - |
| `mod.math6.inA` | Math 6 Input A | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math6.inB` | Math 6 Input B | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math6.amount` | Math 6 Amount | 0 .. 100 | 50 | % | o | o |
| `mod.math7.op` | Math 7 Operation | Add / Multiply / Min / Max / Invert / Quantize / Slew / Clamp / S&H / Lag / Curve | Add |  | - | - |
| `mod.math7.inA` | Math 7 Input A | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math7.inB` | Math 7 Input B | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math7.amount` | Math 7 Amount | 0 .. 100 | 50 | % | o | o |
| `mod.math8.op` | Math 8 Operation | Add / Multiply / Min / Max / Invert / Quantize / Slew / Clamp / S&H / Lag / Curve | Add |  | - | - |
| `mod.math8.inA` | Math 8 Input A | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math8.inB` | Math 8 Input B | None / LFO 1 / LFO 2 / LFO 3 / LFO 4 / LFO 5 / LFO 6 / LFO 7 / LFO 8 / MSEG 1 / MSEG 2 / MSEG 3 / MSEG 4 / MSEG 5 / MSEG 6 / MSEG 7 / MSEG 8 / Random 1 / Random 2 / Random 3 / Random 4 / Step Seq 1 / Step Seq 2 / Step Seq 3 / Step Seq 4 / Follower 1 / Follower 2 / Math 1 / Math 2 / Math 3 / Math 4 / Math 5 / Math 6 / Math 7 / Math 8 / Mod Wheel / Aftertouch / Macro 1 / Macro 2 / Macro 3 / Macro 4 / Macro 5 / Macro 6 / Macro 7 / Macro 8 / FX Macro 1 / FX Macro 2 / FX Macro 3 / FX Macro 4 / FX Macro 5 / FX Macro 6 / FX Macro 7 / FX Macro 8 / XY 1 X / XY 1 Y / XY 2 X / XY 2 Y / Velocity / Key / Note Random / Amp Env A / Amp Env B / Amp Env C / Amp Env D / Filter Env A / Filter Env B / Filter Env C / Filter Env D | None |  | - | - |
| `mod.math8.amount` | Math 8 Amount | 0 .. 100 | 50 | % | o | o |
| `fx.bypassAll` | FX Bypass All | Off / On | Off |  | o | - |
| `fx.spillover` | FX Tail Spillover | Off / On | On |  | - | - |
| `fx.sendA.fromA` | Send A from Layer A | 0 .. 100 | 0 | % | o | o |
| `fx.sendA.fromB` | Send A from Layer B | 0 .. 100 | 0 | % | o | o |
| `fx.sendA.fromC` | Send A from Layer C | 0 .. 100 | 0 | % | o | o |
| `fx.sendA.fromD` | Send A from Layer D | 0 .. 100 | 0 | % | o | o |
| `fx.sendA.return` | Send A Return | -60 .. 6 (centre -12) | 0 | dB | o | o |
| `fx.sendB.fromA` | Send B from Layer A | 0 .. 100 | 0 | % | o | o |
| `fx.sendB.fromB` | Send B from Layer B | 0 .. 100 | 0 | % | o | o |
| `fx.sendB.fromC` | Send B from Layer C | 0 .. 100 | 0 | % | o | o |
| `fx.sendB.fromD` | Send B from Layer D | 0 .. 100 | 0 | % | o | o |
| `fx.sendB.return` | Send B Return | -60 .. 6 (centre -12) | 0 | dB | o | o |
| `fx.a.bypass` | FX Layer A Bypass | Off / On | Off |  | o | - |
| `fx.a.order` | FX Layer A Order | 0 .. 23 | 0 |  | - | - |
| `fx.b.bypass` | FX Layer B Bypass | Off / On | Off |  | o | - |
| `fx.b.order` | FX Layer B Order | 0 .. 23 | 0 |  | - | - |
| `fx.c.bypass` | FX Layer C Bypass | Off / On | Off |  | o | - |
| `fx.c.order` | FX Layer C Order | 0 .. 23 | 0 |  | - | - |
| `fx.d.bypass` | FX Layer D Bypass | Off / On | Off |  | o | - |
| `fx.d.order` | FX Layer D Order | 0 .. 23 | 0 |  | - | - |
| `fx.sendA.bypass` | FX Send A Bypass | Off / On | Off |  | o | - |
| `fx.sendA.order` | FX Send A Order | 0 .. 23 | 0 |  | - | - |
| `fx.sendB.bypass` | FX Send B Bypass | Off / On | Off |  | o | - |
| `fx.sendB.order` | FX Send B Order | 0 .. 23 | 0 |  | - | - |
| `fx.master.bypass` | FX Master Bypass | Off / On | Off |  | o | - |
| `fx.master.order` | FX Master Order | 0 .. 40319 | 0 |  | - | - |
| `fx.a.1.type` | FX Layer A 1 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.a.1.on` | FX Layer A 1 On | Off / On | On |  | o | - |
| `fx.a.1.mix` | FX Layer A 1 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.a.1.in` | FX Layer A 1 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.a.1.out` | FX Layer A 1 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.a.1.p1` | FX Layer A 1 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.1.p2` | FX Layer A 1 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.1.p3` | FX Layer A 1 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.1.p4` | FX Layer A 1 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.1.p5` | FX Layer A 1 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.1.p6` | FX Layer A 1 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.1.p7` | FX Layer A 1 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.1.p8` | FX Layer A 1 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.2.type` | FX Layer A 2 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.a.2.on` | FX Layer A 2 On | Off / On | On |  | o | - |
| `fx.a.2.mix` | FX Layer A 2 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.a.2.in` | FX Layer A 2 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.a.2.out` | FX Layer A 2 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.a.2.p1` | FX Layer A 2 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.2.p2` | FX Layer A 2 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.2.p3` | FX Layer A 2 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.2.p4` | FX Layer A 2 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.2.p5` | FX Layer A 2 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.2.p6` | FX Layer A 2 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.2.p7` | FX Layer A 2 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.2.p8` | FX Layer A 2 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.3.type` | FX Layer A 3 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.a.3.on` | FX Layer A 3 On | Off / On | On |  | o | - |
| `fx.a.3.mix` | FX Layer A 3 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.a.3.in` | FX Layer A 3 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.a.3.out` | FX Layer A 3 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.a.3.p1` | FX Layer A 3 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.3.p2` | FX Layer A 3 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.3.p3` | FX Layer A 3 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.3.p4` | FX Layer A 3 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.3.p5` | FX Layer A 3 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.3.p6` | FX Layer A 3 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.3.p7` | FX Layer A 3 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.3.p8` | FX Layer A 3 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.4.type` | FX Layer A 4 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.a.4.on` | FX Layer A 4 On | Off / On | On |  | o | - |
| `fx.a.4.mix` | FX Layer A 4 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.a.4.in` | FX Layer A 4 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.a.4.out` | FX Layer A 4 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.a.4.p1` | FX Layer A 4 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.4.p2` | FX Layer A 4 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.4.p3` | FX Layer A 4 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.4.p4` | FX Layer A 4 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.4.p5` | FX Layer A 4 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.4.p6` | FX Layer A 4 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.4.p7` | FX Layer A 4 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.a.4.p8` | FX Layer A 4 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.1.type` | FX Layer B 1 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.b.1.on` | FX Layer B 1 On | Off / On | On |  | o | - |
| `fx.b.1.mix` | FX Layer B 1 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.b.1.in` | FX Layer B 1 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.b.1.out` | FX Layer B 1 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.b.1.p1` | FX Layer B 1 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.1.p2` | FX Layer B 1 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.1.p3` | FX Layer B 1 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.1.p4` | FX Layer B 1 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.1.p5` | FX Layer B 1 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.1.p6` | FX Layer B 1 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.1.p7` | FX Layer B 1 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.1.p8` | FX Layer B 1 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.2.type` | FX Layer B 2 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.b.2.on` | FX Layer B 2 On | Off / On | On |  | o | - |
| `fx.b.2.mix` | FX Layer B 2 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.b.2.in` | FX Layer B 2 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.b.2.out` | FX Layer B 2 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.b.2.p1` | FX Layer B 2 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.2.p2` | FX Layer B 2 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.2.p3` | FX Layer B 2 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.2.p4` | FX Layer B 2 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.2.p5` | FX Layer B 2 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.2.p6` | FX Layer B 2 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.2.p7` | FX Layer B 2 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.2.p8` | FX Layer B 2 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.3.type` | FX Layer B 3 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.b.3.on` | FX Layer B 3 On | Off / On | On |  | o | - |
| `fx.b.3.mix` | FX Layer B 3 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.b.3.in` | FX Layer B 3 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.b.3.out` | FX Layer B 3 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.b.3.p1` | FX Layer B 3 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.3.p2` | FX Layer B 3 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.3.p3` | FX Layer B 3 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.3.p4` | FX Layer B 3 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.3.p5` | FX Layer B 3 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.3.p6` | FX Layer B 3 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.3.p7` | FX Layer B 3 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.3.p8` | FX Layer B 3 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.4.type` | FX Layer B 4 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.b.4.on` | FX Layer B 4 On | Off / On | On |  | o | - |
| `fx.b.4.mix` | FX Layer B 4 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.b.4.in` | FX Layer B 4 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.b.4.out` | FX Layer B 4 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.b.4.p1` | FX Layer B 4 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.4.p2` | FX Layer B 4 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.4.p3` | FX Layer B 4 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.4.p4` | FX Layer B 4 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.4.p5` | FX Layer B 4 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.4.p6` | FX Layer B 4 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.4.p7` | FX Layer B 4 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.b.4.p8` | FX Layer B 4 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.1.type` | FX Layer C 1 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.c.1.on` | FX Layer C 1 On | Off / On | On |  | o | - |
| `fx.c.1.mix` | FX Layer C 1 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.c.1.in` | FX Layer C 1 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.c.1.out` | FX Layer C 1 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.c.1.p1` | FX Layer C 1 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.1.p2` | FX Layer C 1 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.1.p3` | FX Layer C 1 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.1.p4` | FX Layer C 1 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.1.p5` | FX Layer C 1 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.1.p6` | FX Layer C 1 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.1.p7` | FX Layer C 1 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.1.p8` | FX Layer C 1 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.2.type` | FX Layer C 2 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.c.2.on` | FX Layer C 2 On | Off / On | On |  | o | - |
| `fx.c.2.mix` | FX Layer C 2 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.c.2.in` | FX Layer C 2 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.c.2.out` | FX Layer C 2 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.c.2.p1` | FX Layer C 2 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.2.p2` | FX Layer C 2 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.2.p3` | FX Layer C 2 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.2.p4` | FX Layer C 2 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.2.p5` | FX Layer C 2 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.2.p6` | FX Layer C 2 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.2.p7` | FX Layer C 2 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.2.p8` | FX Layer C 2 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.3.type` | FX Layer C 3 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.c.3.on` | FX Layer C 3 On | Off / On | On |  | o | - |
| `fx.c.3.mix` | FX Layer C 3 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.c.3.in` | FX Layer C 3 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.c.3.out` | FX Layer C 3 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.c.3.p1` | FX Layer C 3 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.3.p2` | FX Layer C 3 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.3.p3` | FX Layer C 3 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.3.p4` | FX Layer C 3 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.3.p5` | FX Layer C 3 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.3.p6` | FX Layer C 3 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.3.p7` | FX Layer C 3 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.3.p8` | FX Layer C 3 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.4.type` | FX Layer C 4 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.c.4.on` | FX Layer C 4 On | Off / On | On |  | o | - |
| `fx.c.4.mix` | FX Layer C 4 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.c.4.in` | FX Layer C 4 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.c.4.out` | FX Layer C 4 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.c.4.p1` | FX Layer C 4 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.4.p2` | FX Layer C 4 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.4.p3` | FX Layer C 4 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.4.p4` | FX Layer C 4 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.4.p5` | FX Layer C 4 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.4.p6` | FX Layer C 4 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.4.p7` | FX Layer C 4 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.c.4.p8` | FX Layer C 4 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.1.type` | FX Layer D 1 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.d.1.on` | FX Layer D 1 On | Off / On | On |  | o | - |
| `fx.d.1.mix` | FX Layer D 1 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.d.1.in` | FX Layer D 1 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.d.1.out` | FX Layer D 1 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.d.1.p1` | FX Layer D 1 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.1.p2` | FX Layer D 1 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.1.p3` | FX Layer D 1 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.1.p4` | FX Layer D 1 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.1.p5` | FX Layer D 1 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.1.p6` | FX Layer D 1 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.1.p7` | FX Layer D 1 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.1.p8` | FX Layer D 1 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.2.type` | FX Layer D 2 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.d.2.on` | FX Layer D 2 On | Off / On | On |  | o | - |
| `fx.d.2.mix` | FX Layer D 2 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.d.2.in` | FX Layer D 2 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.d.2.out` | FX Layer D 2 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.d.2.p1` | FX Layer D 2 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.2.p2` | FX Layer D 2 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.2.p3` | FX Layer D 2 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.2.p4` | FX Layer D 2 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.2.p5` | FX Layer D 2 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.2.p6` | FX Layer D 2 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.2.p7` | FX Layer D 2 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.2.p8` | FX Layer D 2 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.3.type` | FX Layer D 3 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.d.3.on` | FX Layer D 3 On | Off / On | On |  | o | - |
| `fx.d.3.mix` | FX Layer D 3 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.d.3.in` | FX Layer D 3 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.d.3.out` | FX Layer D 3 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.d.3.p1` | FX Layer D 3 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.3.p2` | FX Layer D 3 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.3.p3` | FX Layer D 3 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.3.p4` | FX Layer D 3 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.3.p5` | FX Layer D 3 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.3.p6` | FX Layer D 3 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.3.p7` | FX Layer D 3 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.3.p8` | FX Layer D 3 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.4.type` | FX Layer D 4 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.d.4.on` | FX Layer D 4 On | Off / On | On |  | o | - |
| `fx.d.4.mix` | FX Layer D 4 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.d.4.in` | FX Layer D 4 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.d.4.out` | FX Layer D 4 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.d.4.p1` | FX Layer D 4 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.4.p2` | FX Layer D 4 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.4.p3` | FX Layer D 4 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.4.p4` | FX Layer D 4 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.4.p5` | FX Layer D 4 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.4.p6` | FX Layer D 4 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.4.p7` | FX Layer D 4 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.d.4.p8` | FX Layer D 4 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.1.type` | FX Send A 1 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Hall |  | - | - |
| `fx.sendA.1.on` | FX Send A 1 On | Off / On | On |  | o | - |
| `fx.sendA.1.mix` | FX Send A 1 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.sendA.1.in` | FX Send A 1 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.sendA.1.out` | FX Send A 1 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.sendA.1.p1` | FX Send A 1 P1 | 0 .. 1 | 0.6 |  | o | o |
| `fx.sendA.1.p2` | FX Send A 1 P2 | 0 .. 1 | 0.571 |  | o | o |
| `fx.sendA.1.p3` | FX Send A 1 P3 | 0 .. 1 | 0.1 |  | o | o |
| `fx.sendA.1.p4` | FX Send A 1 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.1.p5` | FX Send A 1 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.1.p6` | FX Send A 1 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.1.p7` | FX Send A 1 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.1.p8` | FX Send A 1 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.2.type` | FX Send A 2 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.sendA.2.on` | FX Send A 2 On | Off / On | On |  | o | - |
| `fx.sendA.2.mix` | FX Send A 2 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.sendA.2.in` | FX Send A 2 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.sendA.2.out` | FX Send A 2 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.sendA.2.p1` | FX Send A 2 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.2.p2` | FX Send A 2 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.2.p3` | FX Send A 2 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.2.p4` | FX Send A 2 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.2.p5` | FX Send A 2 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.2.p6` | FX Send A 2 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.2.p7` | FX Send A 2 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.2.p8` | FX Send A 2 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.3.type` | FX Send A 3 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.sendA.3.on` | FX Send A 3 On | Off / On | On |  | o | - |
| `fx.sendA.3.mix` | FX Send A 3 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.sendA.3.in` | FX Send A 3 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.sendA.3.out` | FX Send A 3 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.sendA.3.p1` | FX Send A 3 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.3.p2` | FX Send A 3 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.3.p3` | FX Send A 3 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.3.p4` | FX Send A 3 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.3.p5` | FX Send A 3 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.3.p6` | FX Send A 3 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.3.p7` | FX Send A 3 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.3.p8` | FX Send A 3 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.4.type` | FX Send A 4 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.sendA.4.on` | FX Send A 4 On | Off / On | On |  | o | - |
| `fx.sendA.4.mix` | FX Send A 4 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.sendA.4.in` | FX Send A 4 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.sendA.4.out` | FX Send A 4 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.sendA.4.p1` | FX Send A 4 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.4.p2` | FX Send A 4 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.4.p3` | FX Send A 4 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.4.p4` | FX Send A 4 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.4.p5` | FX Send A 4 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.4.p6` | FX Send A 4 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.4.p7` | FX Send A 4 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendA.4.p8` | FX Send A 4 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.1.type` | FX Send B 1 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.sendB.1.on` | FX Send B 1 On | Off / On | On |  | o | - |
| `fx.sendB.1.mix` | FX Send B 1 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.sendB.1.in` | FX Send B 1 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.sendB.1.out` | FX Send B 1 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.sendB.1.p1` | FX Send B 1 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.1.p2` | FX Send B 1 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.1.p3` | FX Send B 1 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.1.p4` | FX Send B 1 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.1.p5` | FX Send B 1 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.1.p6` | FX Send B 1 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.1.p7` | FX Send B 1 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.1.p8` | FX Send B 1 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.2.type` | FX Send B 2 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.sendB.2.on` | FX Send B 2 On | Off / On | On |  | o | - |
| `fx.sendB.2.mix` | FX Send B 2 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.sendB.2.in` | FX Send B 2 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.sendB.2.out` | FX Send B 2 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.sendB.2.p1` | FX Send B 2 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.2.p2` | FX Send B 2 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.2.p3` | FX Send B 2 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.2.p4` | FX Send B 2 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.2.p5` | FX Send B 2 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.2.p6` | FX Send B 2 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.2.p7` | FX Send B 2 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.2.p8` | FX Send B 2 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.3.type` | FX Send B 3 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.sendB.3.on` | FX Send B 3 On | Off / On | On |  | o | - |
| `fx.sendB.3.mix` | FX Send B 3 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.sendB.3.in` | FX Send B 3 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.sendB.3.out` | FX Send B 3 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.sendB.3.p1` | FX Send B 3 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.3.p2` | FX Send B 3 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.3.p3` | FX Send B 3 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.3.p4` | FX Send B 3 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.3.p5` | FX Send B 3 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.3.p6` | FX Send B 3 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.3.p7` | FX Send B 3 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.3.p8` | FX Send B 3 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.4.type` | FX Send B 4 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.sendB.4.on` | FX Send B 4 On | Off / On | On |  | o | - |
| `fx.sendB.4.mix` | FX Send B 4 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.sendB.4.in` | FX Send B 4 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.sendB.4.out` | FX Send B 4 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.sendB.4.p1` | FX Send B 4 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.4.p2` | FX Send B 4 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.4.p3` | FX Send B 4 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.4.p4` | FX Send B 4 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.4.p5` | FX Send B 4 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.4.p6` | FX Send B 4 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.4.p7` | FX Send B 4 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.sendB.4.p8` | FX Send B 4 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.1.type` | FX Master 1 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.master.1.on` | FX Master 1 On | Off / On | On |  | o | - |
| `fx.master.1.mix` | FX Master 1 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.master.1.in` | FX Master 1 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.master.1.out` | FX Master 1 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.master.1.p1` | FX Master 1 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.1.p2` | FX Master 1 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.1.p3` | FX Master 1 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.1.p4` | FX Master 1 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.1.p5` | FX Master 1 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.1.p6` | FX Master 1 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.1.p7` | FX Master 1 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.1.p8` | FX Master 1 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.2.type` | FX Master 2 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.master.2.on` | FX Master 2 On | Off / On | On |  | o | - |
| `fx.master.2.mix` | FX Master 2 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.master.2.in` | FX Master 2 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.master.2.out` | FX Master 2 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.master.2.p1` | FX Master 2 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.2.p2` | FX Master 2 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.2.p3` | FX Master 2 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.2.p4` | FX Master 2 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.2.p5` | FX Master 2 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.2.p6` | FX Master 2 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.2.p7` | FX Master 2 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.2.p8` | FX Master 2 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.3.type` | FX Master 3 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.master.3.on` | FX Master 3 On | Off / On | On |  | o | - |
| `fx.master.3.mix` | FX Master 3 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.master.3.in` | FX Master 3 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.master.3.out` | FX Master 3 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.master.3.p1` | FX Master 3 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.3.p2` | FX Master 3 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.3.p3` | FX Master 3 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.3.p4` | FX Master 3 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.3.p5` | FX Master 3 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.3.p6` | FX Master 3 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.3.p7` | FX Master 3 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.3.p8` | FX Master 3 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.4.type` | FX Master 4 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.master.4.on` | FX Master 4 On | Off / On | On |  | o | - |
| `fx.master.4.mix` | FX Master 4 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.master.4.in` | FX Master 4 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.master.4.out` | FX Master 4 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.master.4.p1` | FX Master 4 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.4.p2` | FX Master 4 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.4.p3` | FX Master 4 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.4.p4` | FX Master 4 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.4.p5` | FX Master 4 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.4.p6` | FX Master 4 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.4.p7` | FX Master 4 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.4.p8` | FX Master 4 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.5.type` | FX Master 5 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.master.5.on` | FX Master 5 On | Off / On | On |  | o | - |
| `fx.master.5.mix` | FX Master 5 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.master.5.in` | FX Master 5 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.master.5.out` | FX Master 5 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.master.5.p1` | FX Master 5 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.5.p2` | FX Master 5 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.5.p3` | FX Master 5 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.5.p4` | FX Master 5 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.5.p5` | FX Master 5 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.5.p6` | FX Master 5 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.5.p7` | FX Master 5 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.5.p8` | FX Master 5 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.6.type` | FX Master 6 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.master.6.on` | FX Master 6 On | Off / On | On |  | o | - |
| `fx.master.6.mix` | FX Master 6 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.master.6.in` | FX Master 6 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.master.6.out` | FX Master 6 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.master.6.p1` | FX Master 6 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.6.p2` | FX Master 6 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.6.p3` | FX Master 6 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.6.p4` | FX Master 6 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.6.p5` | FX Master 6 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.6.p6` | FX Master 6 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.6.p7` | FX Master 6 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.6.p8` | FX Master 6 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.7.type` | FX Master 7 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.master.7.on` | FX Master 7 On | Off / On | On |  | o | - |
| `fx.master.7.mix` | FX Master 7 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.master.7.in` | FX Master 7 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.master.7.out` | FX Master 7 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.master.7.p1` | FX Master 7 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.7.p2` | FX Master 7 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.7.p3` | FX Master 7 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.7.p4` | FX Master 7 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.7.p5` | FX Master 7 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.7.p6` | FX Master 7 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.7.p7` | FX Master 7 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.7.p8` | FX Master 7 P8 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.8.type` | FX Master 8 Type | Off / Hall / Room / Plate / Stereo Delay / Ping Pong Delay / Chorus / Ensemble / Parametric EQ / Tilt EQ / Compressor / Limiter / Stereo Imager / Chamber / Cathedral / Dark Reverb / Shimmer / Cloud / Reverse Reverb / Freeze / Tape Delay / Diffusion Delay / Reverse Delay / Modulated Delay / Multi Tap Delay / Dimension / Flanger / Phaser / Tremolo / Auto Pan / Vibrato / Rotary / Micro Pitch / Frequency Shifter / Tube Saturation / Tape Saturation / Soft Clip / Exciter / Bit Crusher / Lo-Fi / Wave Shaper / Resonator / Comb Filter / Formant Filter / Transient Shaper / Trance Gate / Volume Shaper / Sidechain Ducker / Envelope Filter / Mid/Side EQ / Vocal Space / Bass Mono / Stereo Decorrelator / Depth Designer / Multiband Stereo Imager / Spectral Blur | Off |  | - | - |
| `fx.master.8.on` | FX Master 8 On | Off / On | On |  | o | - |
| `fx.master.8.mix` | FX Master 8 Mix | 0 .. 100 | 100 | % | o | o |
| `fx.master.8.in` | FX Master 8 Input | -24 .. 12 | 0 | dB | o | o |
| `fx.master.8.out` | FX Master 8 Output | -24 .. 12 | 0 | dB | o | o |
| `fx.master.8.p1` | FX Master 8 P1 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.8.p2` | FX Master 8 P2 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.8.p3` | FX Master 8 P3 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.8.p4` | FX Master 8 P4 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.8.p5` | FX Master 8 P5 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.8.p6` | FX Master 8 P6 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.8.p7` | FX Master 8 P7 | 0 .. 1 | 0.5 |  | o | o |
| `fx.master.8.p8` | FX Master 8 P8 | 0 .. 1 | 0.5 |  | o | o |
| `voice.chordSmooth` | Chord Smoothing | Off / On | Off |  | o | - |
| `voice.chordSmoothTime` | Chord Smoothing Time | 30 .. 2000 (centre 300) | 300 | ms | o | - |

### 状態（Phase 1後半）
- `master.*`・`voice.*`・`layer.a.*`〜`layer.d.*`（VA / FM / Wavetable / Noise / Additive）：エンジンに接続済み。
- `macro.*`：値のみ。割当はMod Graphのルート（source = マクロ）で表す。編集UIはPhase 2。
- `mod.lfo1.*`・`mod.lfo2.*`：Global LFO（Phase 1の基盤。SPECの上限は8で、残りは末尾に追加する）。ルート自体はホストパラメータではなく、stateとプリセット（`payload.routes`）に保存する。
- `proto.*`：Phase 1の試作FX（Ensemble / Hall / Imager）。Phase 4AのFXレジストリへ移行する際に置き換える予定のID。公開前に整理する（D-016）。

マクロの既定表示名（プリセットで変更可、SPEC §6）：
- Sound：Brightness, Attack, Release, Character, Presence, Sparkle, Motion, Air
- FX：Space, Shimmer, Width, Depth, Movement, Texture, Warmth, Echo

ホスト上の名前は「Sound Macro N」「FX Macro N」に固定し、プリセットごとの表示名はUIにのみ出す（FMLUMEと同じ方針）。
