#!/usr/bin/env python3
"""Phase 7-11: twenty factory Full Sounds (61..80) for the two thin categories, Motion (10) and Special (10).
Each is a separate ready-to-use pad (no variants, D-055); the pad stays in front, the motion is slow and
slight (feedback-pad-first), the special colour comes from the engines and the FX, not from loudness.

Motion   uses every kind of modulator: slow LFOs, Random (Smooth / Walk / Organic), an MSEG that swells
         while the chord is held or loops slowly, a step sequencer stepping one bar at a time with glide,
         and Poly LFOs (each note moving on its own).
Special  inharmonic FM and additive tones, pitched noise, and the FX that colour: frequency shifter,
         resonator, formant, comb, shimmer, cloud, reverse reverb / delay, lo-fi. (Spectral Blur was removed
         before the first release, D-076: Frozen Lake was rebuilt on Cloud.)

Tags: every factory tag on two sounds or more (a test checks this). These also use the vocabulary tags
no sound had yet: Swirling, Metallic, Deep, Dense, Rich, Peaceful, Sparse, Near, Rough.

Uses the pipeline of make_factory_p7.py (extra FX slots get their type's defaults for what they do not
give). Run this, then scripts/assign_factory_macros.py (the Motion macro scales every modulator route),
render, scripts/calibrate_p7_levels.py <summary> scripts/make_factory_p9.py, and run both again.

usage: FXNORM=build/Release/sonoveil_fxnorm python3 scripts/make_factory_p9.py
"""
import pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from make_factory_p7 import (L, fm_ops, hall, ens, width, lfo, route, merge, load_types, write_sounds,
                             VA, FM, WT, NOISE, ADD, SINE, TRI, SAW, PULSE, LP12, LP24, HP12, HP24, BP12)

SOFT_MORPH, GLASS, VOCAL, ORGAN, PULSE_SWEEP = 0, 1, 2, 3, 4
LFO_SINE, LFO_TRI, LFO_SAW, LFO_SQUARE, LFO_SH = 0, 1, 2, 3, 4
FREE, NOTE_TRIGGER, TRANSPORT, ONE_SHOT = 0, 1, 2, 3
R_SH, R_SMOOTH, R_WALK, R_ORGANIC = 0, 1, 2, 3
SEQ_1BAR = 7

def route_uni(src, dest, amount):
    """a 0..1 source (MSEG) pushing one way from the knob value"""
    return {"source": src, "destination": dest, "amount": amount, "polarity": "unipolar", "curve": "linear"}

def poly_lfo(n, rate, shape=LFO_SINE, voice_phase=100):
    """an LFO per note: each voice starts at its own phase (Voice Phase), so the notes of a chord move apart"""
    p = lfo(n, rate, shape)
    p.update({f"mod.lfo{n}.scope": 1, f"mod.lfo{n}.voicePhase": voice_phase})
    return p

def rnd(n, kind, rate, smooth=0, seed=None):
    p = {f"mod.random{n}.type": kind, f"mod.random{n}.rate": rate, f"mod.random{n}.smooth": smooth, f"mod.random{n}.mode": FREE}
    if seed is not None: p[f"mod.random{n}.seed"] = seed
    return p

def mseg(n, seconds, mode=NOTE_TRIGGER):
    return {f"mod.mseg{n}.time": seconds, f"mod.mseg{n}.mode": mode, f"mod.mseg{n}.sync": 0}

def seq(n, rate, length, glide):
    return {f"mod.seq{n}.rate": rate, f"mod.seq{n}.length": length, f"mod.seq{n}.glide": glide, f"mod.seq{n}.mode": FREE}

def mod_data(msegs=(), seqs=()):
    """msegs: (index, points [[time, value, curve], ...], loop, loopStart, loopEnd, sustain); seqs: (index, [values])"""
    d = {}
    if msegs:
        d["msegs"] = [{"index": i, "points": [list(pt) + [0] for pt in pts], "loop": loop, "loopStart": ls, "loopEnd": le, "sustain": sus}
                      for i, pts, loop, ls, le, sus in msegs]
    if seqs:
        d["seqs"] = [{"index": i, "steps": [[v, 1, 0] for v in values]} for i, values in seqs]
    return {"__modData": d}

# (number, name, category, description, tags, parameters, extra FX slots, routes)
SOUNDS = [
    # ================================================================== Motion
    (61, "Breathing Field", "motion", "Warm saws whose filter breathes very slowly, a soft wavetable drifting at random and air that comes and goes.",
     {"Flowing": 75, "Evolving": 65, "Calm": 70, "Warm": 60, "Peaceful": 70, "Background": 65},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=7, va_mix=50, va_unison=3, va_detune=10, va_spread=60, va_drift=20,
             filter_type=LP24, filter_cutoff=1300, filter_keytrack=40, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.4, amp_velocity=35),
           L("b", engine=WT, level=-14, wt_table=SOFT_MORPH, wt_position=30, wt_unison=2, wt_detune=8, wt_spread=70,
             filter_type=LP12, filter_cutoff=2200, filter_keytrack=40, amp_attack=1.0, amp_release=2.4, amp_velocity=35),
           L("c", engine=NOISE, level=-32, noise_type=1, noise_color=10, filter_type=HP12, filter_cutoff=1800, amp_attack=1.5, amp_release=2.4, amp_velocity=30),
           lfo(1, 0.07), rnd(1, R_SMOOTH, 0.15), lfo(2, 0.05, LFO_TRI),
           hall(26, 64, 4.5, 20, 48), ens(25), width(115)),
     [], [route("lfo1", "layer.a.filter.cutoff", 0.12), route("random1", "layer.b.wt.position", 0.25), route("lfo2", "layer.c.level", 0.12)]),
    (62, "Slow Kaleidoscope", "motion", "Every note of the chord turns on its own: a glass wavetable whose timbre and place drift apart note by note.",
     {"Swirling": 80, "Shimmering": 70, "Dreamy": 70, "Evolving": 65, "Pre-Chorus": 55},
     merge(L("a", engine=WT, level=-7, wt_table=GLASS, wt_position=35, wt_unison=2, wt_detune=7, wt_spread=60,
             filter_type=LP12, filter_cutoff=3200, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=40),
           L("b", level=-14, va_osc1_wave=TRI, va_osc2_wave=SINE, va_osc2_semi=12, va_mix=30, va_unison=2, va_detune=6,
             filter_type=LP12, filter_cutoff=1800, filter_keytrack=40, amp_attack=0.6, amp_release=2.6, amp_velocity=40),
           L("c", engine=FM, level=-21, fm_algorithm=0, fm_unison=2, fm_detune=6, fm_spread=80, transpose=12, amp_attack=1.0, amp_release=2.8, amp_velocity=40),
           fm_ops("c", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.35, decay=4, sustain=60)}),
           poly_lfo(3, 0.12), poly_lfo(4, 0.09, LFO_TRI),
           hall(30, 70, 5, 22, 58), width(125)),
     [], [route("lfo3", "layer.a.wt.position", 0.3), route("lfo4", "layer.a.pan", 0.3)]),
    (63, "Turning Tide", "motion", "Starts dark and quiet; while the chord is held it opens over about seven seconds, its FM overtones and a second wavetable rising with it.",
     {"Evolving": 80, "Hopeful": 70, "Bridge": 70, "Warm": 55, "Rich": 65},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=8, va_mix=50, va_unison=4, va_detune=12, va_spread=70, va_drift=15,
             filter_type=LP24, filter_cutoff=700, filter_keytrack=40, amp_attack=0.8, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=35),
           L("b", engine=FM, level=-16, fm_algorithm=0, amp_attack=1.0, amp_release=2.6, amp_velocity=35),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.2, decay=5, sustain=80)}),
           L("c", engine=WT, level=-18, wt_table=SOFT_MORPH, wt_position=50, wt_unison=2, wt_detune=9, wt_spread=80, transpose=12,
             filter_type=LP12, filter_cutoff=2600, filter_keytrack=40, amp_attack=1.5, amp_release=2.8, amp_velocity=35),
           mseg(1, 10.0), mod_data(msegs=[(1, [[0, 0, 0], [0.7, 1, -0.4], [1, 1, 0]], "off", 0, 0, 2)]),
           hall(28, 70, 5, 25, 50), ens(28), width(120)),
     [], [route_uni("mseg1", "layer.a.filter.cutoff", 0.22), route_uni("mseg1", "layer.b.fm.op2.index", 0.18), route_uni("mseg1", "layer.c.level", 0.15)]),
    (64, "Wandering Light", "motion", "An octave-rich additive glow; a small FM sparkle above it wanders left and right and brightens and dims by chance.",
     {"Flowing": 70, "Gentle": 70, "Floating": 70, "Sparkling": 60, "Background": 55},
     merge(L("a", engine=ADD, level=-7, add_partials=20, add_tilt=-7, add_octaveMix=45, add_unison=2, add_detune=5, add_spread=60,
             filter_type=LP12, filter_cutoff=3000, filter_keytrack=40, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.4, amp_velocity=35),
           L("b", engine=FM, level=-17, fm_algorithm=0, fm_unison=2, fm_detune=7, transpose=12, amp_attack=0.8, amp_release=2.6, amp_velocity=40),
           fm_ops("b", {1: dict(ratio=2, level=100), 2: dict(ratio=3, index=0.5, decay=4, sustain=50)}),
           L("c", level=-16, va_osc1_wave=TRI, va_unison=2, va_detune=5, transpose=-12, filter_type=LP12, filter_cutoff=900, amp_attack=0.7, amp_release=2.4, amp_velocity=35),
           rnd(1, R_WALK, 0.3), rnd(2, R_ORGANIC, 0.2), lfo(1, 0.06),
           hall(32, 72, 5.5, 25, 56), width(120)),
     [], [route("random1", "layer.b.pan", 0.35), route("random2", "layer.b.fm.op2.index", 0.15), route("lfo1", "layer.a.add.tilt", 0.1)]),
    (65, "Ocean Floor", "motion", "Low and dark: a sub-heavy saw bed, a deep vowel wavetable and a surf of brown noise rising and falling far below.",
     {"Deep": 80, "Dark": 70, "Calm": 65, "Flowing": 60, "Background": 70},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SINE, va_osc2_semi=-12, va_mix=45, va_unison=3, va_detune=9, va_drift=20,
             filter_type=LP24, filter_cutoff=520, filter_keytrack=40, filter_drive=10, amp_attack=1.0, amp_decay=2, amp_sustain=100, amp_release=2.8, amp_velocity=35),
           L("b", engine=NOISE, level=-25, noise_type=2, noise_color=-30, noise_variation=40, noise_variationRate=0.15, amp_attack=2.0, amp_release=3.0, amp_velocity=30),
           L("c", engine=WT, level=-16, wt_table=VOCAL, wt_position=15, wt_unison=2, wt_detune=8, wt_spread=55,
             filter_type=LP12, filter_cutoff=900, filter_keytrack=40, amp_attack=1.2, amp_release=2.8, amp_velocity=35),
           lfo(1, 0.04), lfo(2, 0.06, LFO_TRI), rnd(1, R_SMOOTH, 0.1),
           hall(30, 70, 6, 30, 34), width(110)),
     [], [route("lfo1", "layer.b.noise.color", 0.2), route("lfo2", "layer.a.filter.cutoff", 0.1), route("random1", "layer.c.wt.position", 0.2)]),
    (66, "Swaying Reeds", "motion", "Two additive reeds, hollow below and soft above, swaying slowly past each other from side to side.",
     {"Swirling": 70, "Organic": 70, "Gentle": 65, "Verse": 60, "Soft": 55},
     merge(L("a", engine=ADD, level=-8, add_partials=20, add_tilt=-7, add_oddEven=60, add_unison=2, add_detune=5, pan=-25,
             filter_type=LP12, filter_cutoff=2400, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=40),
           L("b", engine=ADD, level=-10, add_partials=18, add_tilt=-8, add_oddEven=-20, add_unison=2, add_detune=6, transpose=12, pan=25,
             filter_type=LP12, filter_cutoff=3000, filter_keytrack=40, amp_attack=0.8, amp_release=2.4, amp_velocity=40),
           L("c", level=-17, va_osc1_wave=SINE, transpose=-12, amp_attack=0.6, amp_release=2.2, amp_velocity=40),
           lfo(1, 0.1, LFO_TRI), lfo(2, 0.07),
           hall(26, 60, 4, 20, 50), width(110)),
     [], [route("lfo1", "layer.a.pan", 0.25), route("lfo1", "layer.b.pan", -0.25), route("lfo2", "layer.a.add.tilt", 0.08)]),
    (67, "Unfolding Petals", "motion", "A soft wavetable that opens and closes like a flower over sixteen seconds, a quiet FM glow following it.",
     {"Evolving": 75, "Dreamy": 70, "Tender": 65, "Soft": 65, "Pre-Chorus": 50},
     merge(L("a", engine=WT, level=-6, wt_table=SOFT_MORPH, wt_position=25, wt_unison=3, wt_detune=9, wt_spread=65,
             filter_type=LP12, filter_cutoff=2000, filter_keytrack=40, amp_attack=0.8, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=35),
           L("b", engine=FM, level=-18, fm_algorithm=0, fm_unison=2, fm_detune=6, amp_attack=1.0, amp_release=2.6, amp_velocity=35),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.3, decay=5, sustain=80)}),
           L("c", level=-16, va_osc1_wave=TRI, transpose=-12, filter_type=LP12, filter_cutoff=800, amp_attack=0.8, amp_release=2.6, amp_velocity=35),
           mseg(2, 16.0, FREE), mod_data(msegs=[(2, [[0, 0.2, 0], [0.5, 1, 0.3], [1, 0.3, 0]], "pingPong", 0, 2, -1)]),
           hall(30, 66, 5, 25, 52), ens(22), width(118)),
     [], [route("mseg2", "layer.a.wt.position", 0.3), route("mseg2", "layer.b.fm.op2.index", 0.12)]),
    (68, "Passing Weather", "motion", "Two layers trade places slowly and at random, a pulse body and a glass shimmer, under a veil of moving air.",
     {"Evolving": 70, "Hazy": 65, "Airy": 65, "Wide": 60, "Support": 55},
     merge(L("a", level=-7, va_osc1_wave=PULSE, va_osc1_pw=40, va_osc2_wave=SAW, va_osc2_fine=7, va_mix=45, va_unison=3, va_detune=10, va_spread=65,
             filter_type=LP24, filter_cutoff=1400, filter_keytrack=40, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.4, amp_velocity=35),
           L("b", engine=WT, level=-13, wt_table=GLASS, wt_position=30, wt_unison=2, wt_detune=8, wt_spread=85, transpose=12,
             filter_type=HP12, filter_cutoff=350, filter_keytrack=80, amp_attack=1.0, amp_release=2.6, amp_velocity=35),
           L("c", engine=NOISE, level=-31, noise_type=1, noise_color=15, noise_variation=30, filter_type=HP12, filter_cutoff=2000, amp_attack=1.5, amp_release=2.6, amp_velocity=30),
           rnd(1, R_SMOOTH, 0.08, seed=11), rnd(2, R_SMOOTH, 0.08, seed=23), lfo(1, 0.05),
           hall(30, 68, 5, 25, 52), width(135)),
     [], [route("random1", "layer.a.level", 0.08), route("random2", "layer.b.level", 0.1), route("lfo1", "layer.c.noise.color", 0.2),
          route("random1", "layer.a.filter.cutoff", 0.08)]),
    (69, "Rotating Prism", "motion", "Four layers turning around each other: an FM body, a glass wavetable sweeping its table, a thin saw circling and air, through a slow phaser.",
     {"Swirling": 80, "Glassy": 65, "Wide": 70, "Chorus": 60, "Dense": 65},
     merge(L("a", engine=FM, level=-8, fm_algorithm=0, fm_unison=2, fm_detune=7, fm_spread=60, filter_type=LP12, filter_cutoff=3500, filter_keytrack=40,
             amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=40),
           fm_ops("a", {1: dict(ratio=1, level=100), 2: dict(ratio=1, index=0.45, decay=4, sustain=70)}),
           L("b", engine=WT, level=-13, wt_table=GLASS, wt_position=20, wt_unison=2, wt_detune=8, wt_spread=80,
             filter_type=LP12, filter_cutoff=3800, filter_keytrack=40, amp_attack=0.7, amp_release=2.4, amp_velocity=40),
           L("c", level=-17, va_osc1_wave=SAW, va_unison=2, va_detune=8, transpose=12, filter_type=LP12, filter_cutoff=2600, filter_keytrack=50,
             amp_attack=0.8, amp_release=2.4, amp_velocity=40),
           L("d", engine=NOISE, level=-32, noise_type=0, noise_color=25, filter_type=HP12, filter_cutoff=3200, amp_attack=1.2, amp_release=2.4, amp_velocity=30),
           lfo(1, 0.06, LFO_SAW), lfo(2, 0.11), lfo(3, 0.08),
           hall(28, 66, 4.5, 20, 56), width(130)),
     [("fx.master.3", "mod.phaser", 30, {1: 0.08, 3: 40, 4: 20, 6: 900})],
     [route("lfo1", "layer.b.wt.position", 0.3), route("lfo2", "layer.c.pan", 0.35), route("lfo3", "layer.a.pan", 0.2)]),
    (70, "Long Exhale", "motion", "Warm saws whose filter steps to a new place each bar and glides there slowly, like a long breath out; a soft additive tone above.",
     {"Flowing": 65, "Peaceful": 75, "Nostalgic": 65, "Calm": 70, "Support": 60},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=-7, va_mix=50, va_unison=3, va_detune=10, va_spread=60, va_drift=20,
             filter_type=LP24, filter_cutoff=1100, filter_keytrack=40, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.4, amp_velocity=35),
           L("b", level=-16, va_osc1_wave=SINE, transpose=-12, amp_attack=0.7, amp_release=2.4, amp_velocity=35),
           L("c", engine=ADD, level=-15, add_partials=16, add_tilt=-8, add_octaveMix=40, add_unison=2, transpose=12, amp_attack=1.2, amp_release=2.6, amp_velocity=35),
           seq(2, SEQ_1BAR, 4, 100), mod_data(seqs=[(2, [0.6, -0.2, 0.3, -0.6])]), lfo(1, 0.05),
           hall(26, 62, 4.5, 20, 46), ens(25), width(112)),
     [], [route("seq2", "layer.a.filter.cutoff", 0.12), route("lfo1", "layer.c.level", 0.1)]),
    # ================================================================== Special
    (71, "Ghost Station", "special", "A clear FM pad haunted by a faint inharmonic shimmer above and a pitched whisper of noise, with a reversed reverb swelling behind.",
     {"Mysterious": 80, "Cinematic": 70, "Metallic": 65, "Distant": 70, "Background": 55},
     merge(L("a", engine=FM, level=-8, fm_algorithm=0, fm_unison=2, fm_detune=8, fm_spread=60, filter_type=LP12, filter_cutoff=3000, filter_keytrack=40,
             amp_attack=1.2, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=35),
           fm_ops("a", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.45, decay=6, sustain=50)}),
           L("d", engine=FM, level=-17, fm_algorithm=0, transpose=12, filter_type=LP12, filter_cutoff=5000, filter_keytrack=40,
             amp_attack=2.0, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=30),
           fm_ops("d", {1: dict(ratio=1, level=100), 2: dict(ratio=1.41, index=0.5, decay=6, sustain=60)}),
           L("b", engine=NOISE, level=-19, noise_type=0, noise_resonance=70, amp_attack=1.5, amp_release=3.0, amp_velocity=30),
           L("c", level=-15, va_osc1_wave=SINE, transpose=-12, amp_attack=1.2, amp_release=3.0, amp_velocity=35),
           hall(17, 65, 4.0, 30, 42), width(115),
           {"fx.sendB.fromA": 12, "fx.sendB.fromB": 30, "fx.sendB.fromD": 45},
           rnd(1, R_WALK, 0.12), lfo(1, 0.045)),
     # (first version: a Frequency Shifter at 0.4 Hz, mirrored L / R, mix 35 % - "a little unpleasant" in
     # listening, 2026-11-29: the opposite shifts beat against each other. Removed; the mystery comes
     # from the FM ratio, the pitched noise and the reversed reverb)
     # (second listening, 2026-11-29: "the effects are too strong; the low pitch is unclear": FM index 0.6 -> 0.4
     # (the 1.41 ratio puts a sideband at 0.41 x the note), hall 24 -> 17 % / 5.5 -> 4 s, reverse reverb
     # sends 25 / 25 -> 12 / 20 % and 5 -> 3.5 s, low sine -18 -> -15 dB)
     # (third listening, 2026-11-29: "it is the chord, not the bass, that is unclear": the 1.41 ratio gave every
     # note inharmonic partials that clash within a chord. Layer A now uses ratio 2 (harmonic, the chord reads);
     # the inharmonic colour moved to a quiet layer D an octave up, -24 dB, slow attack)
     # (fourth listening, 2026-11-29: "not mysterious enough": layer D -24 -> -17 dB, pitched noise -26 -> -19 dB,
     # the reversed reverb mostly on D and the noise (sends 45 / 30 %, A stays at 12 %), D wanders in the stereo
     # field (Random Walk) and its FM index breathes (LFO, 22 s). The chord core (A) is unchanged)
     [("fx.sendB.1", "reverb.reverse", 100, {1: 55, 2: 3.5, 3: 900, 4: 45})],
     [route("random1", "layer.d.pan", 0.5), route("lfo1", "layer.d.fm.op2.index", 0.25)]),
    (72, "Iron Choir", "special", "A voice-like wavetable sung through a formant filter, with a metallic FM edge and a faint ring of tuned resonators.",
     {"Metallic": 75, "Dark": 60, "Cinematic": 70, "Ethereal": 65, "Dense": 55},
     merge(L("a", engine=WT, level=-7, wt_table=VOCAL, wt_position=40, wt_unison=3, wt_detune=9, wt_spread=65,
             filter_type=LP12, filter_cutoff=2400, filter_keytrack=40, amp_attack=0.9, amp_decay=2, amp_sustain=100, amp_release=2.8, amp_velocity=35),
           L("b", engine=FM, level=-19, fm_algorithm=0, fm_unison=2, fm_detune=6, amp_attack=1.0, amp_release=2.8, amp_velocity=35),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=3.5, index=0.5, decay=5, sustain=60)}),
           lfo(1, 0.05),
           hall(30, 72, 5.5, 25, 40), width(115)),
     [("fx.a.1", "tex.formant", 60, {1: 40, 2: 0, 3: 55}),
      ("fx.master.3", "tex.resonator", 20, {1: 0, 2: 2, 3: 1.5, 4: 40, 5: 1})],
     [route("lfo1", "layer.a.wt.position", 0.15)]),
    (73, "Frozen Lake", "special", "A still, slightly inharmonic additive tone dissolved into a dense, cold haze, with a shimmer rising far above it.",
     {"Cold": 80, "Ethereal": 70, "Still": 75, "Glassy": 60, "Sparse": 65},
     merge(L("a", engine=ADD, level=-7, add_partials=24, add_tilt=-6, add_inharmonicity=25, add_unison=2, add_detune=4, add_spread=60,
             filter_type=LP12, filter_cutoff=4000, filter_keytrack=40, amp_attack=1.0, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=35),
           L("b", engine=NOISE, level=-31, noise_type=0, noise_color=30, filter_type=HP12, filter_cutoff=4000, amp_attack=2.0, amp_release=3.0, amp_velocity=30),
           hall(22, 70, 5, 25, 58), width(125),
           {"fx.sendB.fromA": 20}),
     # D-076: Cloud instead of Spectral Blur (no latency): a dense, slow-moving haze that holds the tone still,
     # dark (Tone 20) so the Hall and the shimmer stay on top; no pre-delay, so it fuses with the dry tone; little
     # modulation and Mix 25 keep it about as wide as before (L/R correlation 0.52, factory median 0.68)
     [("fx.master.3", "reverb.cloud", 25, {1: 85, 2: 9, 3: 0, 4: 20, 5: 90, 6: 0.15, 7: 40}),
      ("fx.sendB.1", "reverb.shimmer", 100, {1: 80, 2: 8, 3: 30, 4: 60, 5: 30, 6: 0, 7: 100})], []),
    (74, "Starfield", "special", "A soft triangle bed under scattered FM bells and pitched noise two octaves up, rising into a shimmering sky.",
     {"Cosmic": 80, "Sparkling": 75, "Fantasy": 65, "Sparse": 60, "Background": 50},
     merge(L("a", level=-7, va_osc1_wave=TRI, va_osc2_wave=SINE, va_osc2_fine=5, va_mix=40, va_unison=2, va_detune=6,
             filter_type=LP12, filter_cutoff=1800, filter_keytrack=40, amp_attack=0.8, amp_decay=2, amp_sustain=100, amp_release=2.8, amp_velocity=35),
           L("b", engine=FM, level=-19, fm_algorithm=0, fm_unison=3, fm_detune=8, fm_spread=100, transpose=24,
             amp_attack=0.02, amp_decay=3, amp_sustain=20, amp_release=3.0, amp_velocity=45),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=3.5, index=0.5, decay=2.5, sustain=15)}),
           L("c", engine=NOISE, level=-28, noise_type=0, noise_resonance=80, noise_variation=50, noise_variationRate=1.0, transpose=24,
             amp_attack=1.0, amp_release=3.0, amp_velocity=30),
           hall(28, 78, 6, 30, 60), width(140),
           {"fx.sendB.fromB": 30, "fx.sendB.fromC": 30}),
     [("fx.sendB.1", "reverb.shimmer", 100, {1: 75, 2: 7, 3: 25, 4: 62, 5: 35, 6: 0, 7: 100})], []),
    (75, "Undertow", "special", "Thick, dark saws pulled down by a low comb resonance and a slow frequency shift that turns the chord gently.",
     {"Deep": 75, "Mysterious": 70, "Dark": 70, "Dense": 65, "Cinematic": 50},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=9, va_mix=50, va_unison=3, va_detune=11, va_spread=60, va_drift=20,
             filter_type=LP24, filter_cutoff=900, filter_keytrack=40, filter_drive=20, amp_attack=0.8, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=35),
           L("b", level=-15, va_osc1_wave=SINE, transpose=-12, amp_attack=0.8, amp_release=2.6, amp_velocity=35),
           hall(26, 68, 5, 25, 36), width(110)),
     [("fx.master.3", "tex.comb", 25, {1: 110, 2: 70, 3: 50, 4: 40}),
      ("fx.master.4", "mod.freqShifter", 18, {1: 0.1, 2: 0, 3: 0, 4: 0})], []),  # gentler after Ghost Station's listening
    (76, "Old Broadcast", "special", "A narrow, faded pad as if from an old radio: wobbling tape, a hiss of band-passed noise and soft crackle.",
     {"Nostalgic": 80, "Rough": 65, "Distant": 65, "Hazy": 70, "Intimate": 45},
     merge(L("a", level=-6, va_osc1_wave=PULSE, va_osc1_pw=30, va_osc2_wave=TRI, va_osc2_fine=6, va_mix=45, va_unison=2, va_detune=8,
             filter_type=BP12, filter_cutoff=1200, filter_resonance=15, filter_keytrack=50, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=40),
           L("b", engine=NOISE, level=-8.4, noise_type=1, filter_type=BP12, filter_cutoff=2500, filter_resonance=10, amp_attack=0.8, amp_release=2.2, amp_velocity=30),
           L("c", engine=FM, level=-18, fm_algorithm=0, amp_attack=0.6, amp_release=2.2, amp_velocity=40),
           fm_ops("c", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.3, decay=4, sustain=60)}),
           hall(22, 50, 3, 15, 40), width(80)),
     # noise 20 -> 55 -> 100 %, crackle 15 -> 50 -> 100 %, wobble 45 -> 55 -> 65 %, hiss layer -30 -> -25 -> -19 -> -8.4 dB, Lo-Fi tone 4.5 -> 8 kHz after listening (user values)
     # (2026-11-29: "hardly any noise or crackle; could be stronger", then "stronger still"; Lo-Fi noise and crackle now at maximum)
     [("fx.master.3", "tex.lofi", 100, {1: 8000, 2: 65, 3: 100, 4: 100}),
      ("fx.master.4", "tex.tape", 100, {1: 8, 2: 7000, 3: 2}),
      # radio-voice EQ (user, 2026-11-29): low cut 300 Hz, low shelf -4 dB, +5 dB around 1.6 kHz, high shelf -10 dB from 3.5 kHz
      ("fx.master.5", "eq.parametric", 100, {1: 250, 2: -4, 3: 1600, 4: 5, 5: 1.0, 6: 3500, 7: -10, 8: 300})], []),
    (77, "Signal Bloom", "special", "A soft wavetable pad whose echoes play backwards, swelling into each chord before it arrives.",
     {"Cinematic": 70, "Dreamy": 70, "Evolving": 65, "Floating": 60, "Bridge": 50},
     merge(L("a", engine=WT, level=-6, wt_table=SOFT_MORPH, wt_position=30, wt_unison=3, wt_detune=9, wt_spread=70,
             filter_type=LP12, filter_cutoff=2200, filter_keytrack=40, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=35),
           L("b", level=-14, va_osc1_wave=TRI, va_unison=2, va_detune=6, transpose=12, filter_type=LP12, filter_cutoff=2600, filter_keytrack=40,
             amp_attack=0.9, amp_release=2.6, amp_velocity=35),
           hall(26, 70, 5, 25, 50), width(122),
           {"fx.sendB.fromA": 25, "fx.sendB.fromB": 25}),
     [("fx.sendB.1", "delay.reverse", 100, {1: 600, 2: 800, 3: 0, 4: 35, 5: 200, 6: 7000})], []),
    (78, "Glass Machine", "special", "Close, metallic FM tones in clean ratios, ringing through a tuned comb: precise and a little mechanical.",
     {"Metallic": 80, "Digital": 70, "Glassy": 65, "Near": 60, "Clear": 55},
     merge(L("a", engine=FM, level=-8, fm_algorithm=0, fm_unison=2, fm_detune=5, fm_spread=50, filter_type=LP12, filter_cutoff=4500, filter_keytrack=40,
             amp_attack=0.3, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=45),
           fm_ops("a", {1: dict(ratio=1, level=100), 2: dict(ratio=3, index=0.8, decay=3, sustain=50)}),
           L("b", engine=FM, level=-19, fm_algorithm=0, transpose=12, amp_attack=0.05, amp_decay=2.5, amp_sustain=40, amp_release=2.2, amp_velocity=50),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=7, index=0.4, decay=2, sustain=20)}),
           L("c", level=-17, va_osc1_wave=SINE, transpose=-12, amp_attack=0.3, amp_release=2.0, amp_velocity=40),
           hall(18, 45, 2.5, 10, 55), width(100)),
     [("fx.master.3", "tex.comb", 20, {1: 880, 2: 50, 3: 30, 4: 60})], []),
    (79, "Deep Space", "special", "A low sine-and-triangle bed, a glass wavetable and pitched noise above, in a vast cloud of reverb slowly shifted in frequency.",
     {"Cosmic": 80, "Deep": 75, "Wide": 70, "Cinematic": 70, "Rich": 60},
     merge(L("a", level=-6, va_osc1_wave=SINE, va_osc2_wave=TRI, va_osc2_semi=12, va_mix=35, va_unison=2, va_detune=6, transpose=-12,
             filter_type=LP12, filter_cutoff=1200, filter_keytrack=40, amp_attack=1.2, amp_decay=2, amp_sustain=100, amp_release=3.2, amp_velocity=35),
           L("b", engine=WT, level=-14, wt_table=GLASS, wt_position=40, wt_unison=3, wt_detune=10, wt_spread=90, transpose=12,
             filter_type=HP12, filter_cutoff=400, filter_keytrack=80, amp_attack=1.8, amp_release=3.2, amp_velocity=35),
           L("c", engine=NOISE, level=-28, noise_type=0, noise_resonance=60, transpose=12, amp_attack=2.0, amp_release=3.2, amp_velocity=30),
           hall(18, 80, 6, 30, 45), width(140),
           {"fx.sendB.fromA": 20, "fx.sendB.fromB": 30, "fx.sendB.fromC": 30}),
     [("fx.sendB.1", "reverb.cloud", 100, {1: 100, 2: 12, 3: 40, 4: 45, 5: 90}),
      ("fx.master.3", "mod.freqShifter", 15, {1: 0.12, 2: 0, 3: 0, 4: 0})], []),  # gentler after Ghost Station's listening
    (80, "Hollow Moon", "special", "Breath sung through a slowly changing vowel over a hollow, odd-harmonic tone: close, airy and a little strange.",
     {"Ethereal": 70, "Mysterious": 65, "Intimate": 60, "Near": 65, "Rough": 55},
     merge(L("a", engine=NOISE, level=-14, noise_type=1, noise_color=0, noise_resonance=35, amp_attack=0.8, amp_decay=2, amp_sustain=100, amp_release=2.4, amp_velocity=35),
           L("b", engine=ADD, level=-8, add_partials=18, add_tilt=-8, add_oddEven=65, add_unison=2, add_detune=4,
             filter_type=LP12, filter_cutoff=2200, filter_keytrack=40, amp_attack=0.7, amp_release=2.4, amp_velocity=40),
           lfo(1, 0.04),
           hall(24, 55, 3.5, 15, 48), width(105)),
     [("fx.a.1", "tex.formant", 100, {1: 30, 2: 0, 3: 70})],
     [route("lfo1", "fx.a.1.p1", 0.2)]),
]

# Loudness trims (dB, added to every layer level) from scripts/calibrate_p7_levels.py: bright_100 steady
# RMS brought to the factory median (-19.3 dBFS).
TRIM_DB = {'Breathing Field': 0.8, 'Slow Kaleidoscope': -1.4, 'Turning Tide': 0.2, 'Wandering Light': -1.4, 'Ocean Floor': 2.0, 'Swaying Reeds': -0.8, 'Unfolding Petals': -3.5, 'Passing Weather': 0.5, 'Rotating Prism': -1.5, 'Long Exhale': -0.5, 'Ghost Station': -0.7, 'Iron Choir': 5.6, 'Frozen Lake': -0.2, 'Starfield': 3.5, 'Undertow': 0.1, 'Old Broadcast': 6.2, 'Signal Bloom': -2.4, 'Glass Machine': -1.1, 'Deep Space': 1.8, 'Hollow Moon': 1.1}

def main():
    load_types()
    write_sounds(SOUNDS, TRIM_DB, full_slot_defaults=True)

if __name__ == "__main__":
    main()
