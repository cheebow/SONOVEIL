#!/usr/bin/env python3
"""0.2.0: sixteen more factory Full Sounds (129..144), two per category. The 129 sounds of 0.1.x are not
touched (this script writes its own sixteen files only).

These are the first factory sounds that use what the modulation pages gained in 0.2.0, each for a reason of
the sound itself:

- playing: Velocity, Key and Note Random move a layer's brightness, level or overtones per note; the Mod
  Wheel and Aftertouch open a sound, bring a layer in or send it further away (with Smoothing, so a
  stepped controller does not zipper);
- time: MSEGs that unfold while a chord is held, LFOs and Randoms at unrelated rates on separate layers
  (the layers change independently), tempo-synced LFOs and a step sequencer for the rhythmic ones;
- depth: Via (one source scaling another: motion that fades in, a wheel that deepens a pulse), Curve
  (exp / log / s on a route) and routes to the FX (sends, reverb tone, delay feedback) and to the
  Space Designer (width, depth, elevation, size).

Every sound at rest (wheel down, macros at 50 %) is a usable pad; the pad stays in front and the motion is
slight (feedback-pad-first). Chord-carrying FM layers use whole-number ratios only.

Pipeline (docs/DECISIONS.md D-097): this script, then the standard macro and XY assignments FOR THESE FILES ONLY (the two
assign scripts rewrite every factory file, so they are run on a copy that holds just these sixteen), build,
render, scripts/calibrate_p7_levels.py <summary> scripts/make_factory_p12.py, and the same again.

usage: FXNORM=<build>/sonoveil_fxnorm python3 scripts/make_factory_p12.py
"""
import pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from make_factory_p7 import (L, fm_ops, hall, ens, width, lfo, merge, load_types, write_sounds,
                             VA, FM, WT, NOISE, ADD, SINE, TRI, SAW, PULSE, LP12, LP24, HP12, HP24, BP12)
from make_factory_p8 import arp, gate, ARP_UP, ARP_DOWN, ARP_UPDOWN, ARP_RANDOM, ARP_PLAYED, R8, R8T, R16, G8, G16
from make_factory_p9 import (rnd, poly_lfo, mseg, seq, mod_data, SEQ_1BAR, SOFT_MORPH, GLASS, VOCAL, ORGAN, PULSE_SWEEP,
                             LFO_SINE, LFO_TRI, LFO_SAW, LFO_SQUARE, FREE, NOTE_TRIGGER, TRANSPORT,
                             R_SMOOTH, R_WALK, R_ORGANIC)

WHITE, PINK, BROWN = 0, 1, 2
DIV_16, DIV_8, DIV_4, DIV_2, DIV_1BAR, DIV_2BARS, DIV_4BARS = 0, 1, 2, 3, 4, 5, 6   # mod.lfoN.division


def r(src, dest, amount, pol=None, curve="linear", via=None, smooth=None):
    """A route. pol: 'bipolar' / 'unipolar' (default: the source's own, as a drag and drop gives);
    curve: linear / exp / log / s; via: a second source that scales this one; smooth: 0..1 (1 = 500 ms)."""
    if pol is None:
        pol = "bipolar" if src.startswith(("lfo", "random", "seq", "math")) or src == "key" else "unipolar"
    out = {"source": src, "destination": dest, "amount": amount, "polarity": pol, "curve": curve}
    if via: out["via"] = via
    if smooth is not None: out["smoothing"] = smooth
    return out


def sync_lfo(n, division, shape=LFO_SINE, smooth=0):
    """an LFO locked to the song (Transport): the same place in the bar every time"""
    return {f"mod.lfo{n}.sync": 1, f"mod.lfo{n}.division": division, f"mod.lfo{n}.shape": shape,
            f"mod.lfo{n}.mode": TRANSPORT, f"mod.lfo{n}.smooth": smooth}


# (number, name, category, description, tags, parameters, extra FX slots, routes)
SOUNDS = [
    # ================================================================== Analog
    (129, "Wheel Sunrise", "analog",
     "A closed, warm saw pad at rest. The mod wheel is the sunrise: the filter opens, an octave of saws comes up and the hall widens. Ride it into the chorus.",
     {"Analog": 75, "Warm": 65, "Evolving": 55, "Full": 60, "Pre-Chorus": 65, "Chorus": 55},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=8, va_mix=50, va_unison=4, va_detune=11, va_spread=65, va_drift=18,
             filter_type=LP24, filter_cutoff=650, filter_keytrack=40, amp_attack=0.45, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", level=-30, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=-6, va_mix=50, va_unison=3, va_detune=10, va_spread=85, transpose=12,
             filter_type=LP12, filter_cutoff=2400, filter_keytrack=40, amp_attack=0.6, amp_release=2.0, amp_velocity=35),
           L("c", level=-15, va_osc1_wave=PULSE, va_osc1_pw=50, transpose=-12, filter_type=LP24, filter_cutoff=500, amp_attack=0.45, amp_release=2.0, amp_velocity=35),
           hall(20, 60, 3.8, 18, 46), ens(22), width(108)),
     [],
     [r("modWheel", "layer.a.filter.cutoff", 0.3, curve="log", smooth=0.3),
      r("modWheel", "layer.b.level", 0.3, curve="s", smooth=0.3),
      r("modWheel", "layer.b.filter.cutoff", 0.15, smooth=0.3),
      r("modWheel", "space.width", 0.14, smooth=0.4),
      r("velocity", "layer.a.filter.cutoff", 0.08)]),
    (130, "Three Tides", "analog",
     "Three analog layers, saws, pulses and a high triangle, each swelling at its own slow pace. They never line up the same way twice, so a held chord keeps changing colour.",
     {"Analog": 75, "Evolving": 70, "Flowing": 65, "Wide": 60, "Support": 55, "Verse": 50},
     merge(L("a", level=-8, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=7, va_mix=50, va_unison=3, va_detune=10, va_spread=60, va_drift=20, pan=-18,
             filter_type=LP24, filter_cutoff=1200, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.4, amp_velocity=35),
           L("b", level=-9, va_osc1_wave=PULSE, va_osc1_pw=38, va_osc2_wave=PULSE, va_osc2_pw=55, va_osc2_fine=-6, va_mix=50, va_unison=3, va_detune=8, va_spread=60, pan=18,
             filter_type=LP24, filter_cutoff=1500, filter_keytrack=40, amp_attack=0.7, amp_release=2.4, amp_velocity=35),
           L("c", level=-15, va_osc1_wave=TRI, va_osc2_wave=SINE, va_osc2_semi=12, va_mix=35, va_unison=2, va_detune=6, transpose=12,
             filter_type=LP12, filter_cutoff=3000, filter_keytrack=40, amp_attack=0.9, amp_release=2.6, amp_velocity=35),
           lfo(1, 0.061), lfo(2, 0.043, LFO_TRI), lfo(3, 0.029), lfo(4, 0.11, LFO_TRI),
           hall(24, 62, 4.2, 20, 48), ens(20), width(115)),
     [],
     [r("lfo1", "layer.a.level", 0.07), r("lfo1", "layer.a.filter.cutoff", 0.1),
      r("lfo2", "layer.b.level", 0.07), r("lfo2", "layer.b.filter.cutoff", 0.09),
      r("lfo3", "layer.c.level", 0.1),
      r("lfo4", "layer.b.va.osc1.pw", 0.2)]),
    # ================================================================== Warm
    (131, "Held Breath", "warm",
     "A soft triangle and saw pad. Hold the chord and, over eight seconds, a round FM tone and a longer hall come up underneath, like a breath being let out. Short chords stay plain and close.",
     {"Warm": 75, "Evolving": 60, "Tender": 60, "Intimate": 55, "Bridge": 60, "Verse": 55},
     merge(L("a", level=-6, va_osc1_wave=TRI, va_osc2_wave=SAW, va_osc2_fine=6, va_mix=35, va_unison=3, va_detune=8, va_spread=55, va_drift=15,
             filter_type=LP24, filter_cutoff=1100, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.4, amp_velocity=40),
           L("b", engine=FM, level=-34, fm_algorithm=0, fm_unison=2, fm_detune=5, fm_spread=60, filter_type=LP12, filter_cutoff=2200, filter_keytrack=40,
             amp_attack=0.8, amp_release=2.6, amp_velocity=35),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.25, decay=5, sustain=70)}),
           mseg(1, 8.0), mod_data(msegs=[(1, [[0, 0, 0], [0.15, 0, 0], [1, 1, 0]], "off", 0, 0, 2)]),
           hall(18, 62, 4.5, 22, 44), width(108)),
     [],
     [r("mseg1", "layer.b.level", 0.36, curve="s"),
      r("mseg1", "proto.hall.mix", 0.14),
      r("mseg1", "layer.a.filter.cutoff", 0.07),
      r("velocity", "layer.a.filter.cutoff", 0.1)]),
    (132, "Ember Touch", "warm",
     "Answers the hands: played softly it is a dark, round triangle glow; played harder a saw layer and warmer overtones come in. Aftertouch opens it further. One pad for the verse and the lift.",
     {"Warm": 80, "Glowing": 60, "Soft": 55, "Organic": 55, "Featured": 50, "Verse": 55},
     merge(L("a", level=-6, va_osc1_wave=TRI, va_osc2_wave=SAW, va_osc2_fine=5, va_mix=30, va_unison=3, va_detune=7, va_spread=55,
             filter_type=LP24, filter_cutoff=700, filter_keytrack=40, amp_attack=0.3, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=55),
           L("b", level=-27, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=7, va_mix=50, va_unison=3, va_detune=9, va_spread=65,
             filter_type=LP24, filter_cutoff=1200, filter_keytrack=40, amp_attack=0.3, amp_release=2.0, amp_velocity=55),
           L("c", engine=FM, level=-22, fm_algorithm=0, transpose=-12, amp_attack=0.35, amp_release=2.0, amp_velocity=45),
           fm_ops("c", {1: dict(ratio=1, level=100), 2: dict(ratio=1, index=0.15, decay=4, sustain=70)}),
           hall(20, 55, 3.4, 16, 42), width(106)),
     [("fx.master.3", "tex.tape", 100, {1: 5, 2: 8000, 3: 1.5})],
     [r("velocity", "layer.b.level", 0.3, curve="exp"),
      r("velocity", "layer.b.filter.cutoff", 0.22),
      r("velocity", "layer.a.filter.cutoff", 0.22),
      r("velocity", "layer.c.fm.op2.index", 0.06),
      r("aftertouch", "layer.a.filter.cutoff", 0.14, smooth=0.3),
      r("aftertouch", "layer.b.filter.cutoff", 0.14, smooth=0.3)]),
    # ================================================================== Lyrical
    (133, "Letter Unsent", "lyrical",
     "A quiet vowel wavetable over a sine, its pitch wavering very slightly like an old tape. The mod wheel sends it into a dark, worn echo: the memory of the chord, not the chord.",
     {"Sad": 65, "Nostalgic": 70, "Bittersweet": 60, "Hazy": 60, "Bridge": 65, "Background": 50},
     merge(L("a", engine=WT, level=-7, wt_table=VOCAL, wt_position=30, wt_unison=2, wt_detune=7, wt_spread=55,
             filter_type=LP12, filter_cutoff=1700, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=40),
           L("b", level=-13, va_osc1_wave=SINE, va_osc2_wave=TRI, va_osc2_semi=-12, va_mix=40, va_unison=2, va_detune=5,
             filter_type=LP12, filter_cutoff=1200, amp_attack=0.6, amp_release=2.6, amp_velocity=40),
           rnd(1, R_ORGANIC, 0.35, 60), rnd(2, R_SMOOTH, 0.08),
           hall(22, 58, 4.2, 22, 38), width(104),
           {"fx.sendB.fromA": 0, "fx.sendB.fromB": 0}),
     [("fx.sendB.1", "delay.tape", 100, {1: 520, 2: 700, 3: 0, 4: 45, 5: 2400, 6: 45, 7: 20, 8: 25})],
     [r("random1", "layer.a.fine", 0.035, smooth=0.5),
      r("random1", "layer.b.fine", 0.025, smooth=0.5),
      r("random2", "layer.a.wt.position", 0.15),
      r("modWheel", "fx.sendB.fromA", 0.4, curve="log", smooth=0.4),
      r("modWheel", "fx.sendB.fromB", 0.25, curve="log", smooth=0.4),
      r("modWheel", "layer.a.filter.cutoff", -0.08, smooth=0.4)]),
    (134, "After the Rain", "lyrical",
     "A dim saw pad with small FM drops above it. Each drop is a little different, and harder notes ring brighter and clearer. The pad darkens slowly after every chord, like light going after rain.",
     {"Melancholic": 60, "Tender": 65, "Glassy": 55, "Calm": 55, "Verse": 55, "Bridge": 55},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=TRI, va_osc2_fine=-7, va_mix=45, va_unison=3, va_detune=9, va_spread=60, va_drift=15,
             filter_type=LP24, filter_cutoff=1500, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=40),
           L("b", engine=FM, level=-16, fm_algorithm=0, fm_unison=2, fm_detune=5, fm_spread=80, transpose=12,
             amp_attack=0.005, amp_decay=2.8, amp_sustain=0, amp_release=2.4, amp_velocity=65),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=4, index=0.3, decay=1.2, sustain=5)}),
           mseg(1, 6.0), mod_data(msegs=[(1, [[0, 1, 0], [1, 0, 0.4]], "off", 0, 0, -1)]),
           hall(26, 66, 4.8, 24, 46), width(116)),
     [],
     [r("mseg1", "layer.a.filter.cutoff", 0.1),
      r("velocity", "layer.b.fm.op2.index", 0.14, curve="exp"),
      r("noteRandom", "layer.b.pan", 0.45, pol="bipolar"),
      r("noteRandom", "layer.b.fm.op2.index", 0.04),
      r("key", "layer.b.level", -0.06)]),
    # ================================================================== Airy
    (135, "Vapor Trail", "airy",
     "Thin, high and mostly air: a glass wavetable and filtered noise that drift across the room, wider and higher, then back. The mod wheel lets it recede into the distance.",
     {"Airy": 80, "Thin": 65, "Floating": 65, "Light": 60, "Distant": 55, "Background": 60},
     merge(L("a", engine=WT, level=-8, wt_table=GLASS, wt_position=25, wt_unison=2, wt_detune=6, wt_spread=70, transpose=12,
             filter_type=LP12, filter_cutoff=4500, filter_keytrack=40, amp_attack=0.9, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=35),
           L("b", engine=NOISE, level=-24, noise_type=PINK, noise_color=30, noise_variation=35, filter_type=BP12, filter_cutoff=3800, filter_resonance=15,
             amp_attack=1.4, amp_release=3.0, amp_velocity=30),
           L("c", level=-18, va_osc1_wave=SINE, filter_type=LP12, filter_cutoff=1500, amp_attack=0.9, amp_release=3.0, amp_velocity=35),
           lfo(1, 0.05), lfo(2, 0.034, LFO_TRI), rnd(1, R_SMOOTH, 0.12),
           hall(30, 72, 5.5, 25, 58), width(118),
           {"space.diffusion": 25, "space.size": 65}),
     [("fx.master.3", "eq.parametric", 100, {1: 300, 2: -6, 3: 1000, 4: 0, 5: 0.9, 6: 8000, 7: 2, 8: 90})],
     [r("lfo1", "space.width", 0.12), r("lfo2", "space.elevation", 0.22),
      r("random1", "layer.b.level", 0.1), r("random1", "layer.b.filter.cutoff", 0.08),
      r("modWheel", "space.depth", 0.4, smooth=0.5),
      r("modWheel", "layer.a.filter.cutoff", -0.08, smooth=0.5)]),
    (136, "Silk Kite", "airy",
     "A light additive tone where every note floats to its own place and back, like kites on separate strings. Bright but weightless; the wheel raises a cloud of reverb behind it.",
     {"Airy": 75, "Light": 70, "Floating": 65, "Fresh": 55, "Hopeful": 55, "Pre-Chorus": 55},
     merge(L("a", engine=ADD, level=-7, add_partials=22, add_tilt=-7, add_octaveMix=35, add_unison=2, add_detune=4, add_spread=45,
             filter_type=LP12, filter_cutoff=5500, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=40),
           L("b", engine=NOISE, level=-30, noise_type=WHITE, noise_color=45, filter_type=HP12, filter_cutoff=5000, amp_attack=1.0, amp_release=2.6, amp_velocity=30),
           L("c", level=-17, va_osc1_wave=TRI, transpose=-12, filter_type=LP12, filter_cutoff=1000, amp_attack=0.6, amp_release=2.6, amp_velocity=35),
           poly_lfo(1, 0.13), poly_lfo(2, 0.09, LFO_TRI), rnd(1, R_WALK, 0.2),
           hall(24, 66, 4.6, 22, 60), width(116),
           {"fx.sendB.fromA": 0}),
     [("fx.master.3", "eq.parametric", 100, {1: 220, 2: -5, 3: 1000, 4: 0, 5: 0.9, 6: 8000, 7: 1.5, 8: 90}),
      ("fx.sendB.1", "reverb.cloud", 100, {1: 78, 2: 7, 3: 15, 4: 55, 5: 80})],
     [r("lfo1", "layer.a.pan", 0.4), r("lfo2", "layer.a.level", 0.06),
      r("random1", "layer.a.add.tilt", 0.1),
      r("modWheel", "fx.sendB.fromA", 0.45, curve="log", smooth=0.4)]),
    # ================================================================== Sparkle
    (137, "Shimmer Bloom", "sparkle",
     "A glass wavetable with a soft FM gleam. While the chord is held, a shimmer an octave up blooms slowly behind it and fades when you let go. Harder notes gleam more.",
     {"Shimmering": 80, "Sparkling": 65, "Ethereal": 60, "Dreamy": 60, "Chorus": 55, "Pre-Chorus": 55},
     merge(L("a", engine=WT, level=-7, wt_table=GLASS, wt_position=30, wt_unison=3, wt_detune=7, wt_spread=65,
             filter_type=LP12, filter_cutoff=3200, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.8, amp_velocity=40),
           L("b", engine=FM, level=-18, fm_algorithm=0, fm_unison=2, fm_detune=5, fm_spread=75, transpose=12, amp_attack=0.3, amp_decay=4, amp_sustain=50, amp_release=2.8, amp_velocity=50),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=3, index=0.3, decay=3, sustain=40)}),
           L("c", level=-16, va_osc1_wave=SINE, transpose=-12, amp_attack=0.5, amp_release=2.8, amp_velocity=35),
           mseg(1, 9.0), mod_data(msegs=[(1, [[0, 0, 0], [0.2, 0.05, 0], [1, 1, 0]], "off", 0, 0, 2)]),
           hall(22, 66, 4.8, 22, 58), width(120),
           {"fx.sendB.fromA": 6, "fx.sendB.fromB": 6}),
     [("fx.sendB.1", "reverb.shimmer", 100, {1: 74, 2: 6, 3: 25, 4: 58, 5: 28, 6: 0, 7: 90})],
     [r("mseg1", "fx.sendB.fromA", 0.3, curve="s"),
      r("mseg1", "fx.sendB.fromB", 0.3, curve="s"),
      r("mseg1", "layer.a.wt.position", 0.12),
      r("velocity", "layer.b.fm.op2.index", 0.07),
      r("velocity", "layer.b.level", 0.12)]),
    (138, "Halo Glint", "sparkle",
     "A clear sine bed with a ring of small FM glints: each note glints by its own amount and at its own place, the high ones softer, so chords sparkle unevenly, like light on water.",
     {"Sparkling": 80, "Glassy": 65, "Clear": 60, "Light": 55, "Innocent": 50, "Chorus": 50},
     merge(L("a", level=-7, va_osc1_wave=SINE, va_osc2_wave=TRI, va_osc2_semi=12, va_mix=30, va_unison=2, va_detune=6, va_spread=55,
             filter_type=LP12, filter_cutoff=2600, filter_keytrack=40, amp_attack=0.4, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=40),
           L("b", engine=FM, level=-15, fm_algorithm=0, fm_unison=2, fm_detune=4, fm_spread=70, transpose=12,
             amp_attack=0.01, amp_decay=3.2, amp_sustain=20, amp_release=2.8, amp_velocity=55),
           fm_ops("b", {1: dict(ratio=2, level=100), 2: dict(ratio=6, index=0.22, decay=1.6, sustain=10)}),
           L("c", engine=ADD, level=-20, add_partials=18, add_tilt=-4, add_octaveMix=60, transpose=12, amp_attack=0.8, amp_release=2.8, amp_velocity=35),
           poly_lfo(1, 0.21),
           hall(26, 68, 5, 22, 62), width(122)),
     [],
     [r("noteRandom", "layer.b.fm.op2.index", 0.07),
      r("noteRandom", "layer.b.pan", 0.5, pol="bipolar"),
      r("key", "layer.b.fm.op2.index", -0.05),
      r("lfo1", "layer.b.fm.op2.level", 0.12),
      r("velocity", "layer.b.level", 0.1),
      r("modWheel", "layer.c.level", 0.16, smooth=0.3)]),
    # ================================================================== Motion
    (139, "Counter Currents", "motion",
     "Two pads trading places: as warm saws sink, a hollow wavetable rises, and back, over half a minute. A third, high layer wanders by chance. The chord stays; its colour keeps turning.",
     {"Evolving": 80, "Flowing": 70, "Swirling": 55, "Rich": 55, "Support": 55, "Bridge": 50},
     merge(L("a", level=-8, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=8, va_mix=50, va_unison=4, va_detune=11, va_spread=65, va_drift=20,
             filter_type=LP24, filter_cutoff=1300, filter_keytrack=40, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=35),
           L("b", engine=WT, level=-10, wt_table=ORGAN, wt_position=40, wt_unison=3, wt_detune=8, wt_spread=75,
             filter_type=LP12, filter_cutoff=2000, filter_keytrack=40, amp_attack=0.9, amp_release=2.6, amp_velocity=35),
           L("c", engine=ADD, level=-19, add_partials=20, add_tilt=-5, add_octaveMix=50, add_unison=2, add_detune=5, transpose=12,
             amp_attack=1.2, amp_release=2.8, amp_velocity=35),
           lfo(1, 0.031), lfo(2, 0.047, LFO_TRI), rnd(1, R_WALK, 0.18), rnd(2, R_SMOOTH, 0.1),
           hall(26, 66, 4.8, 22, 50), ens(18), width(118)),
     [],
     [r("lfo1", "layer.a.level", -0.1), r("lfo1", "layer.b.level", 0.1),
      r("lfo2", "layer.a.filter.cutoff", 0.1), r("lfo2", "layer.b.wt.position", -0.25),
      r("random1", "layer.c.pan", 0.35), r("random2", "layer.c.level", 0.12)]),
    (140, "Long Horizon", "motion",
     "Built for long chords: it opens over twenty seconds, and only once it is open does a slow sideways drift begin. The room itself grows with it. For intros, endings and held last chords.",
     {"Evolving": 80, "Cinematic": 60, "Open": 60, "Calm": 55, "Wide": 60, "Bridge": 55},
     merge(L("a", engine=WT, level=-7, wt_table=SOFT_MORPH, wt_position=15, wt_unison=3, wt_detune=8, wt_spread=60,
             filter_type=LP24, filter_cutoff=800, filter_keytrack=40, amp_attack=1.2, amp_decay=2, amp_sustain=100, amp_release=3.2, amp_velocity=35),
           L("b", level=-13, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=7, va_mix=50, va_unison=3, va_detune=10, va_spread=70,
             filter_type=LP24, filter_cutoff=700, filter_keytrack=40, amp_attack=1.5, amp_release=3.2, amp_velocity=35),
           L("c", engine=NOISE, level=-33, noise_type=PINK, noise_color=20, filter_type=HP12, filter_cutoff=2500, amp_attack=2.0, amp_release=3.2, amp_velocity=30),
           mseg(1, 20.0), mod_data(msegs=[(1, [[0, 0, 0], [0.8, 1, -0.3], [1, 1, 0]], "off", 0, 0, 2)]),
           lfo(1, 0.07), lfo(2, 0.045, LFO_TRI),
           hall(26, 70, 5.5, 25, 50), width(112),
           {"space.size": 45}),
     [],
     [r("mseg1", "layer.a.filter.cutoff", 0.2), r("mseg1", "layer.b.filter.cutoff", 0.18),
      r("mseg1", "layer.a.wt.position", 0.3), r("mseg1", "layer.c.level", 0.16),
      r("mseg1", "space.size", 0.3), r("mseg1", "space.width", 0.12),
      r("lfo1", "layer.a.pan", 0.3, via="mseg1"), r("lfo2", "layer.b.pan", 0.3, via="mseg1")]),
    # ================================================================== Rhythm
    (141, "Pulse Lantern", "rhythm",
     "A warm pad with a soft eighth-note pulse inside it, in time with the song, whose brightness swells over two bars. At rest the pulse only glows; the mod wheel makes it beat.",
     {"Pulsing": 70, "Warm": 60, "Glowing": 55, "Hopeful": 50, "Verse": 55, "Pre-Chorus": 55},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=TRI, va_osc2_fine=7, va_mix=45, va_unison=3, va_detune=9, va_spread=60,
             filter_type=LP24, filter_cutoff=1100, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=40),
           L("b", engine=WT, level=-13, wt_table=PULSE_SWEEP, wt_position=35, wt_unison=2, wt_detune=7, wt_spread=70,
             filter_type=LP24, filter_cutoff=1400, filter_keytrack=40, amp_attack=0.05, amp_release=1.2, amp_velocity=40),
           sync_lfo(1, DIV_8, LFO_SAW, 35), sync_lfo(2, DIV_2BARS, LFO_SINE),
           hall(22, 58, 3.6, 16, 48), width(114)),
     [],
     [r("lfo1", "layer.b.level", 0.07, pol="unipolar"),
      r("lfo1", "layer.b.level", 0.2, pol="unipolar", via="modWheel"),
      r("lfo1", "layer.b.filter.cutoff", 0.1, pol="unipolar"),
      r("lfo2", "layer.b.filter.cutoff", 0.12),
      r("lfo2", "layer.b.wt.position", 0.2)]),
    (142, "Clockwork Rain", "rhythm",
     "A sine pad under additive notes falling in sixteenths. A four-step figure changes their brightness bar by bar, and harder playing brings them forward. Their echoes bounce side to side.",
     {"Pulsing": 70, "Sparkling": 60, "Digital": 50, "Fresh": 55, "Fantasy": 50, "Chorus": 50},
     merge(L("a", level=-6, va_osc1_wave=SINE, va_osc2_wave=TRI, va_osc2_semi=12, va_mix=35, va_unison=3, va_detune=7, va_spread=60,
             filter_type=LP12, filter_cutoff=1800, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=40),
           L("b", engine=ADD, level=-13, add_partials=18, add_tilt=-5, add_octaveMix=40, transpose=12, pan=-10,
             filter_type=LP12, filter_cutoff=2600, filter_keytrack=40,
             amp_attack=0.005, amp_decay=0.5, amp_sustain=0, amp_release=0.5, amp_velocity=60, **arp(ARP_UPDOWN, R16, 2, 55)),
           seq(1, SEQ_1BAR, 4, 40), {"mod.seq1.mode": TRANSPORT},
           mod_data(seqs=[(1, [-0.6, 0.1, 0.7, -0.1])]),
           hall(22, 60, 3.8, 18, 52), width(116),
           {"fx.sendB.fromB": 22}),
     [("fx.sendB.1", "delay.pingPong", 100, {1: 375, 2: 375, 3: 7, 4: 38, 5: 250, 6: 5500, 7: 0.5, 8: 8})],
     [r("seq1", "layer.b.filter.cutoff", 0.16),
      r("seq1", "layer.b.add.tilt", 0.12),
      r("velocity", "layer.b.level", 0.14),
      r("modWheel", "fx.sendB.fromB", 0.45, smooth=0.3),
      r("modWheel", "layer.b.filter.cutoff", 0.14, smooth=0.3)]),
    # ================================================================== Special
    (143, "Drowned Cathedral", "special",
     "A dark, slightly bell-like tone and a low roar inside a huge stone room whose colour shifts slowly, as if seen through water. The mod wheel sinks it deeper. For scenes, not for songs' verses.",
     {"Cinematic": 80, "Dark": 70, "Deep": 65, "Mysterious": 65, "Distant": 55, "Dense": 50},
     merge(L("a", engine=FM, level=-8, fm_algorithm=0, fm_unison=2, fm_detune=6, fm_spread=60, filter_type=LP24, filter_cutoff=1100, filter_keytrack=30,
             amp_attack=0.9, amp_decay=3, amp_sustain=90, amp_release=3.6, amp_velocity=35),
           fm_ops("a", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.35, decay=5, sustain=60)}),
           L("b", engine=FM, level=-22, fm_algorithm=0, fm_spread=80, transpose=12, amp_attack=1.5, amp_release=3.6, amp_velocity=35),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=3.53, index=0.5, decay=6, sustain=50)}),
           L("c", engine=NOISE, level=-27, noise_type=BROWN, noise_color=-30, noise_variation=50, noise_variationRate=0.1,
             filter_type=LP12, filter_cutoff=600, amp_attack=2.0, amp_release=4.0, amp_velocity=30),
           mseg(1, 28.0, FREE), mod_data(msegs=[(1, [[0, 0.2, 0], [0.4, 1, 0.2], [0.7, 0.4, 0], [1, 0.2, 0]], "loop", 0, 3, -1)]),
           lfo(1, 0.037), rnd(1, R_ORGANIC, 0.1),
           hall(0, 60, 4, 20, 50), width(110),
           {"fx.sendB.fromA": 34, "fx.sendB.fromB": 40, "fx.sendB.fromC": 30, "space.depth": 25, "space.size": 80}),
     [("fx.sendB.1", "reverb.cathedral", 100, {1: 85, 2: 9, 3: 45, 4: 36})],
     [r("mseg1", "layer.c.level", 0.16), r("mseg1", "layer.c.noise.color", 0.25),
      r("lfo1", "fx.sendB.1.p4", 0.14),
      r("random1", "layer.b.level", 0.12), r("random1", "layer.b.pan", 0.3),
      r("modWheel", "space.depth", 0.35, smooth=0.6),
      r("modWheel", "layer.a.filter.cutoff", -0.1, smooth=0.6)]),
    # 0.2.0 listening review: "the low end may be muddy". Measured alone, the sine layer (an octave below the note)
    # was 11 dB above the wavetable layer, so a chord was mostly a stack of low sines (86 % of the power below
    # 250 Hz, with the effects off too: the echo and the hall were not the cause). The sine now sits at the pitch
    # of the note and under the wavetable layer, whose band-pass is lower and wider so the sound keeps a body.
    (144, "Signal From Far", "special",
     "A hollow, pulsing wavetable and a thread of tuned noise, smeared by a diffuse echo whose regeneration breathes. It sounds received rather than played. The wheel brings the signal closer and clearer.",
     {"Cinematic": 70, "Cosmic": 65, "Mysterious": 60, "Digital": 55, "Sparse": 50, "Distant": 60},
     merge(L("a", engine=WT, level=-2.5, wt_table=PULSE_SWEEP, wt_position=55, wt_unison=3, wt_detune=9, wt_spread=70,
             filter_type=BP12, filter_cutoff=800, filter_resonance=12, filter_keytrack=50, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=35),
           L("b", engine=NOISE, level=-17.5, noise_type=WHITE, noise_color=10, noise_resonance=70, filter_type=BP12, filter_cutoff=2400, filter_resonance=55, filter_keytrack=100, amp_attack=1.0, amp_release=3.0, amp_velocity=30),
           L("c", level=-19.5, va_osc1_wave=SINE, amp_attack=0.7, amp_release=3.0, amp_velocity=35),
           rnd(1, R_SMOOTH, 0.4, 40), lfo(1, 0.06), lfo(2, 0.09, LFO_TRI),
           hall(18, 64, 4.5, 22, 44), ens(18), width(125),
           {"fx.sendB.fromA": 30, "fx.sendB.fromB": 35, "space.depth": 35, "space.diffusion": 30}),
     [("fx.sendB.1", "delay.diffusion", 100, {1: 430, 2: 610, 3: 0, 4: 48, 5: 85, 6: 300, 7: 5000})],
     [r("random1", "layer.a.wt.position", 0.3),
      r("lfo1", "fx.sendB.1.p4", 0.14),
      r("lfo2", "layer.b.level", 0.12), r("lfo2", "layer.b.pan", 0.3),
      r("modWheel", "space.depth", -0.4, smooth=0.5),
      r("modWheel", "layer.a.filter.cutoff", 0.14, smooth=0.5),
      r("modWheel", "layer.a.filter.resonance", -0.15, smooth=0.5)]),
]

TRIM_DB = {'Wheel Sunrise': 1.6, 'Three Tides': -3.1, 'Held Breath': 1.3, 'Ember Touch': 1.5, 'Letter Unsent': 2.0, 'After the Rain': 2.2, 'Vapor Trail': 1.7, 'Silk Kite': 1.0, 'Shimmer Bloom': -1.7, 'Halo Glint': 0.4, 'Counter Currents': 0.2, 'Long Horizon': -1.1, 'Pulse Lantern': 2.1, 'Clockwork Rain': 0.2, 'Drowned Cathedral': -0.3, 'Signal From Far': 8.5}

def main():
    load_types()
    write_sounds(SOUNDS, TRIM_DB, full_slot_defaults=True)

if __name__ == "__main__":
    main()
