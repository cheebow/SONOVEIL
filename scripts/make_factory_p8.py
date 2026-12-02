#!/usr/bin/env python3
"""Phase 7-10: twenty layered factory Full Sounds (41..60), each a separate ready-to-use pad (no variants, D-055).

The first 40 sounds use two layers almost throughout (21 of them VA + FM). These use three or four, in
five ways (four sounds each):
  stack     a body, a shimmer, a moving layer and air (four engines together)
  octaves   the same engine stacked in octaves, one of them moving slowly
  key       layers split over the keyboard (a warm low range, a glassy high range, overlapping around C4)
  velocity  a soft layer always, brighter layers only when played harder
  rhythm    a two-layer pad with an arpeggiated layer and a gated layer under it (about 3 dB below the pad)

Tags: every tag of the factory set is on at least two sounds (a test checks this); these sounds also
carry the tags that only one earlier sound had.

Uses the helpers and the pipeline of make_factory_p7.py: run this, then scripts/assign_factory_macros.py,
then scripts/calibrate_p7_levels.py <summary> scripts/make_factory_p8.py (loudness) and run both again.

usage: FXNORM=build/Release/sonoveil_fxnorm python3 scripts/make_factory_p8.py
"""
import pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from make_factory_p7 import (L, fm_ops, hall, ens, width, lfo, route, merge, load_types, write_sounds,
                             VA, FM, WT, NOISE, ADD, SINE, TRI, SAW, PULSE, LP12, LP24, HP12, HP24, BP12)

SOFT_MORPH, GLASS, VOCAL, ORGAN, PULSE_SWEEP = 0, 1, 2, 3, 4
ARP_UP, ARP_DOWN, ARP_UPDOWN, ARP_RANDOM, ARP_PLAYED, ARP_CHORD = 0, 1, 2, 3, 4, 5
R4, R8, R8T, R16, R16T, R32 = 0, 1, 2, 3, 4, 5          # arpeggiator rates
G8, G16, G32 = 0, 1, 2                                   # gate rates
C4 = 60

def pattern(text):
    """'x..x..x.' -> gate pattern bits (bit i = step i)"""
    return sum(1 << i for i, c in enumerate(text) if c == "x")

def arp(mode, rate, octaves=1, gate=50, swing=0):
    return dict(arp_enabled=1, arp_mode=mode, arp_rate=rate, arp_octaves=octaves, arp_gate=gate, arp_swing=swing)

def gate(text, rate=G16, depth=100, smooth=25):
    return dict(gate_enabled=1, gate_pattern=pattern(text), gate_length=len(text), gate_rate=rate, gate_depth=depth, gate_smooth=smooth)

# (number, name, category, description, tags, parameters, extra FX slots, routes)
SOUNDS = [
    # ------------------------------------------------------------------ stack: body + shimmer + motion + air
    (41, "Deep Meadow", "analog", "Four layers: wide detuned saws, an FM octave shine, a slowly morphing wavetable and a breath of air. Thick and broad.",
     {"Thick": 80, "Full": 80, "Wide": 75, "Analog": 70, "Warm": 60, "Chorus": 65},
     merge(L("a", level=-7, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=8, va_mix=50, va_unison=4, va_detune=13, va_spread=75, va_drift=20,
             filter_type=LP24, filter_cutoff=1900, filter_keytrack=40, filter_envAmount=0.8, fenv_attack=1.0, fenv_decay=4, fenv_sustain=50, fenv_release=2,
             amp_attack=0.4, amp_decay=2, amp_sustain=100, amp_release=1.8, amp_velocity=40),
           L("b", engine=FM, level=-19, fm_algorithm=0, fm_unison=2, fm_detune=6, fm_spread=70, amp_attack=0.6, amp_release=1.8, amp_velocity=40),
           fm_ops("b", {1: dict(ratio=2, level=100), 2: dict(ratio=2, index=0.5, decay=3, sustain=50)}),
           L("c", engine=WT, level=-14, wt_table=SOFT_MORPH, wt_position=30, wt_unison=2, wt_detune=8, wt_spread=60, pan=-20,
             filter_type=LP12, filter_cutoff=2600, filter_keytrack=40, amp_attack=0.8, amp_release=2.0, amp_velocity=35),
           L("d", engine=NOISE, level=-31, noise_type=1, noise_color=15, noise_variation=30, filter_type=HP12, filter_cutoff=1500,
             amp_attack=1.0, amp_release=2.0, amp_velocity=30),
           lfo(1, 0.07), hall(24, 65, 4), ens(35, 0.45, 55), width(125)),
     [], [route("lfo1", "layer.c.wt.position", 0.25)]),
    (42, "Crystal Canopy", "sparkle", "A clear triangle bed under FM glitter, a glass wavetable and bright air: a wide, sparkling ceiling.",
     {"Glassy": 80, "Sparkling": 85, "Wide": 70, "Ethereal": 65, "Fantasy": 65, "Chorus": 55},
     merge(L("a", level=-8, va_osc1_wave=TRI, va_osc2_wave=SINE, va_osc2_semi=12, va_mix=30, va_unison=2, va_detune=6,
             filter_type=LP12, filter_cutoff=2400, filter_keytrack=40, amp_attack=0.35, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=40),
           L("b", engine=FM, level=-16, fm_algorithm=0, fm_unison=3, fm_detune=8, fm_spread=85, amp_attack=0.05, amp_decay=3, amp_sustain=65, amp_release=2.5, amp_velocity=50),
           fm_ops("b", {1: dict(ratio=2, level=100), 2: dict(ratio=5, index=0.8, decay=2.5, sustain=25)}),
           L("c", engine=WT, level=-15, wt_table=GLASS, wt_position=25, wt_unison=2, wt_detune=7, wt_spread=80, transpose=12, pan=25,
             filter_type=HP12, filter_cutoff=400, filter_keytrack=80, amp_attack=1.2, amp_release=2.5, amp_velocity=35),
           L("d", engine=NOISE, level=-33, noise_type=0, noise_color=30, filter_type=HP12, filter_cutoff=3500, amp_attack=1.5, amp_release=2.5, amp_velocity=30),
           lfo(1, 0.06, 1), hall(32, 75, 5.5, 25, 62), width(140)),
     [], [route("lfo1", "layer.c.wt.position", 0.2)]),
    (43, "Velvet Night", "warm", "Dark and heavy: a filtered pulse body, a sine an octave down, a soft wavetable and low, brown air.",
     {"Dark": 75, "Thick": 80, "Smooth": 75, "Warm": 75, "Grounded": 70, "Background": 65},
     merge(L("a", level=-6, va_osc1_wave=PULSE, va_osc1_pw=45, va_osc2_wave=SAW, va_osc2_fine=-7, va_mix=45, va_unison=3, va_detune=9, va_drift=25,
             filter_type=LP24, filter_cutoff=700, filter_keytrack=45, filter_drive=15, amp_attack=0.9, amp_decay=2, amp_sustain=100, amp_release=2.4, amp_velocity=35),
           L("b", engine=VA, level=-15, va_osc1_wave=SINE, transpose=-12, amp_attack=0.9, amp_release=2.4, amp_velocity=35),
           L("c", engine=WT, level=-13, wt_table=SOFT_MORPH, wt_position=15, wt_unison=2, wt_detune=9, wt_spread=60,
             filter_type=LP12, filter_cutoff=1100, filter_keytrack=40, amp_attack=1.2, amp_release=2.4, amp_velocity=35),
           L("d", engine=NOISE, level=-30, noise_type=2, noise_color=-30, noise_variation=25, amp_attack=1.5, amp_release=2.4, amp_velocity=30),
           lfo(1, 0.05), hall(28, 60, 5, 20, 36), ens(28, 0.3, 55), width(105)),
     [], [route("lfo1", "layer.c.wt.position", 0.18)]),
    (44, "Northern Lights", "special", "A slightly inharmonic additive glow, an FM undertone, a glass wavetable that drifts and pitched noise far away.",
     {"Cinematic": 80, "Cosmic": 75, "Digital": 60, "Evolving": 70, "Mysterious": 70, "Wide": 65},
     merge(L("a", engine=ADD, level=-8, add_partials=24, add_tilt=-6, add_octaveMix=35, add_inharmonicity=10, add_unison=2, add_detune=6, add_spread=70,
             filter_type=LP12, filter_cutoff=3200, filter_keytrack=40, amp_attack=1.4, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=35),
           L("b", engine=FM, level=-17, fm_algorithm=0, fm_unison=2, fm_detune=9, amp_attack=1.8, amp_release=3.0, amp_velocity=30),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=1.5, index=0.35, decay=6, sustain=50)}),
           L("c", engine=WT, level=-14, wt_table=GLASS, wt_position=40, wt_unison=3, wt_detune=10, wt_spread=85, transpose=12,
             filter_type=BP12, filter_cutoff=2200, filter_resonance=15, filter_keytrack=50, amp_attack=2.5, amp_release=3.5, amp_velocity=30),
           L("d", engine=NOISE, level=-27, noise_type=0, noise_resonance=65, amp_attack=2.5, amp_release=3.5, amp_velocity=30, depth=40),
           lfo(1, 0.045), lfo(2, 0.03, 1), hall(36, 82, 6.5, 40, 48), width(140)),
     [], [route("lfo1", "layer.c.wt.position", 0.3), route("lfo2", "layer.c.filter.cutoff", 0.12)]),
    # ------------------------------------------------------------------ octaves: one engine in octaves, one of them moving
    (45, "Twin Rivers", "analog", "Saws in three octaves: the middle one steady, the upper one opening and closing slowly, a triangle below.",
     {"Analog": 80, "Full": 70, "Smooth": 70, "Flowing": 70, "Support": 65, "Warm": 50},
     merge(L("a", level=-7, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=7, va_mix=50, va_unison=3, va_detune=11, va_spread=65, va_drift=15,
             filter_type=LP24, filter_cutoff=1600, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=VA, level=-15, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=-6, va_mix=50, va_unison=2, va_detune=9, va_spread=80, transpose=12,
             filter_type=LP12, filter_cutoff=1500, filter_keytrack=50, amp_attack=0.8, amp_release=2.0, amp_velocity=40),
           L("c", engine=VA, level=-14, va_osc1_wave=TRI, transpose=-12, filter_type=LP12, filter_cutoff=900, amp_attack=0.5, amp_release=2.0, amp_velocity=40),
           lfo(1, 0.09), hall(24, 62, 4, 20, 48), ens(32, 0.4, 55), width(118)),
     [], [route("lfo1", "layer.b.filter.cutoff", 0.16)]),
    (46, "Glass Tower", "sparkle", "Three FM tones stacked in octaves; the top one fades in and out like light on a glass wall.",
     {"Glassy": 85, "Clear": 75, "Digital": 65, "Shimmering": 70, "Light": 60, "Pre-Chorus": 50},
     merge(L("a", engine=FM, level=-8, fm_algorithm=0, fm_unison=2, fm_detune=6, fm_spread=60, filter_type=LP12, filter_cutoff=4000, filter_keytrack=40,
             amp_attack=0.25, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=40),
           fm_ops("a", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.55, decay=3.5, sustain=45)}),
           L("b", engine=FM, level=-14, fm_algorithm=0, fm_unison=2, fm_detune=7, fm_spread=80, transpose=12, amp_attack=0.3, amp_decay=3, amp_sustain=80, amp_release=2.4, amp_velocity=45),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=3, index=0.45, decay=3, sustain=35)}),
           L("c", engine=FM, level=-19, fm_algorithm=0, fm_unison=2, fm_detune=8, fm_spread=90, transpose=24, amp_attack=0.8, amp_release=2.6, amp_velocity=45),
           fm_ops("c", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.3, decay=4, sustain=60)}),
           lfo(1, 0.11), hall(30, 70, 5, 20, 60), width(128)),
     [], [route("lfo1", "layer.c.level", 0.14)]),
    (47, "Choir Stairs", "lyrical", "A voice-like wavetable in two octaves, the upper one changing its vowel slowly, over a soft additive floor.",
     {"Melancholic": 80, "Ethereal": 70, "Gentle": 70, "Organic": 60, "Bridge": 65, "Tender": 55},
     merge(L("a", engine=WT, level=-7, wt_table=VOCAL, wt_position=30, wt_unison=2, wt_detune=7, wt_spread=60,
             filter_type=LP12, filter_cutoff=2000, filter_keytrack=40, amp_attack=0.9, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=35),
           L("b", engine=WT, level=-15, wt_table=VOCAL, wt_position=55, wt_unison=2, wt_detune=8, wt_spread=85, transpose=12,
             filter_type=LP12, filter_cutoff=2600, filter_keytrack=40, amp_attack=1.4, amp_release=2.8, amp_velocity=35),
           L("c", engine=ADD, level=-15, add_partials=16, add_tilt=-10, add_oddEven=-30, transpose=-12, amp_attack=1.0, amp_release=2.6, amp_velocity=35),
           lfo(1, 0.06, 1), hall(34, 68, 5.5, 35, 46), width(115)),
     [], [route("lfo1", "layer.b.wt.position", 0.25)]),
    (48, "Still Water", "airy", "Plain and quiet: an additive tone and its octave, hardly moving, with a faint sine underneath. Neutral colour.",
     {"Still": 80, "Neutral": 75, "Calm": 80, "Light": 60, "Background": 80, "Verse": 55},
     merge(L("a", engine=ADD, level=-7, add_partials=20, add_tilt=-8, add_octaveMix=25, add_unison=2, add_detune=4, add_spread=50,
             filter_type=LP12, filter_cutoff=2600, filter_keytrack=40, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=35),
           L("b", engine=ADD, level=-16, add_partials=16, add_tilt=-9, add_octaveMix=50, add_unison=2, add_detune=5, add_spread=80, transpose=12,
             amp_attack=1.0, amp_release=2.4, amp_velocity=35),
           L("c", engine=VA, level=-19, va_osc1_wave=SINE, transpose=-12, amp_attack=0.8, amp_release=2.2, amp_velocity=35),
           lfo(1, 0.03), hall(28, 62, 4.5, 25, 50), width(108)),
     [], [route("lfo1", "layer.b.add.tilt", 0.06)]),
    # ------------------------------------------------------------------ key: layers split over the keyboard
    (49, "Ember and Frost", "warm", "Warm saws below middle C, glassy additive tones above it, with a quiet FM body through the whole range.",
     {"Warm": 75, "Glassy": 60, "Full": 65, "Grounded": 65, "Support": 70, "Clear": 45},
     merge(L("a", level=-6, keyHigh=C4 + 4, va_osc1_wave=SAW, va_osc2_wave=PULSE, va_osc2_pw=40, va_osc2_fine=6, va_mix=45, va_unison=3, va_detune=10, va_drift=20,
             filter_type=LP24, filter_cutoff=950, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=ADD, level=-8, keyLow=C4, add_partials=24, add_tilt=-5, add_octaveMix=45, add_unison=2, add_detune=5, add_spread=75,
             filter_type=LP12, filter_cutoff=4200, filter_keytrack=40, amp_attack=0.5, amp_release=2.2, amp_velocity=40),
           L("c", engine=FM, level=-17, fm_algorithm=0, amp_attack=0.7, amp_release=2.0, amp_velocity=40),
           fm_ops("c", {1: dict(ratio=1, level=100), 2: dict(ratio=1, index=0.4, decay=4, sustain=70)}),
           hall(24, 60, 4, 20, 50), ens(22), width(112)),
     [], []),
    (50, "Split Horizon", "analog", "A steady saw bed in the low range; from middle C up a pulse-sweep wavetable and bright air open the top.",
     {"Analog": 70, "Wide": 75, "Open": 75, "Bright": 65, "Chorus": 65, "Hopeful": 55},
     merge(L("a", level=-7, keyHigh=C4 + 6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=9, va_mix=50, va_unison=4, va_detune=13, va_spread=70,
             filter_type=LP24, filter_cutoff=1500, filter_keytrack=40, amp_attack=0.4, amp_decay=2, amp_sustain=100, amp_release=1.8, amp_velocity=40),
           L("b", engine=WT, level=-9, keyLow=C4, wt_table=PULSE_SWEEP, wt_position=35, wt_unison=3, wt_detune=11, wt_spread=85,
             filter_type=LP12, filter_cutoff=3800, filter_keytrack=40, amp_attack=0.4, amp_release=2.0, amp_velocity=40),
           L("c", engine=NOISE, level=-31, keyLow=C4, noise_type=0, noise_color=25, filter_type=HP12, filter_cutoff=3000, amp_attack=1.0, amp_release=2.0, amp_velocity=30),
           lfo(1, 0.08), hall(24, 66, 4, 18, 56), ens(30, 0.5, 50), width(135)),
     [], [route("lfo1", "layer.b.wt.position", 0.2)]),
    (51, "Valley Fog", "lyrical", "A dark, vowel-like wavetable in the low range and soft FM bells above it, behind a veil of noise.",
     {"Sad": 70, "Hazy": 80, "Distant": 70, "Melancholic": 75, "Gentle": 65, "Bridge": 60},
     merge(L("a", engine=WT, level=-6, keyHigh=C4 + 5, wt_table=VOCAL, wt_position=20, wt_unison=2, wt_detune=8, wt_spread=55,
             filter_type=LP24, filter_cutoff=1000, filter_keytrack=40, amp_attack=1.0, amp_decay=2, amp_sustain=100, amp_release=2.8, amp_velocity=35, depth=35),
           L("b", engine=FM, level=-9, keyLow=C4, fm_algorithm=0, fm_unison=2, fm_detune=7, fm_spread=75,
             filter_type=LP12, filter_cutoff=2800, filter_keytrack=40, amp_attack=0.4, amp_decay=4, amp_sustain=75, amp_release=3.0, amp_velocity=45, depth=45),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=3, index=0.55, decay=3, sustain=25)}),
           L("c", engine=NOISE, level=-30, noise_type=1, noise_color=-20, noise_variation=35, noise_variationRate=0.4, amp_attack=1.5, amp_release=3.0, amp_velocity=30),
           hall(36, 78, 6, 35, 40), width(110)),
     [], []),
    (52, "Lantern Path", "airy", "A hollow additive tone below, a thin high-passed triangle above with a faint FM light on top. Leaves the middle free.",
     {"Thin": 80, "Light": 75, "Innocent": 65, "Neutral": 60, "Verse": 65, "Background": 65},
     merge(L("a", engine=ADD, level=-7, keyHigh=C4 + 4, add_partials=18, add_tilt=-7, add_oddEven=55, add_unison=2, add_detune=4,
             filter_type=HP12, filter_cutoff=200, filter_keytrack=100, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=VA, level=-8, keyLow=C4, va_osc1_wave=TRI, va_unison=2, va_detune=6, va_spread=70,
             filter_type=HP12, filter_cutoff=420, filter_keytrack=100, amp_attack=0.6, amp_release=2.2, amp_velocity=40),
           L("c", engine=FM, level=-21, keyLow=C4, fm_algorithm=0, transpose=12, amp_attack=1.0, amp_release=2.4, amp_velocity=45),
           fm_ops("c", {1: dict(ratio=2, level=100), 2: dict(ratio=1, index=0.25, decay=4, sustain=70)}),
           hall(30, 62, 4.5, 22, 58), width(118)),
     [], []),
    # ------------------------------------------------------------------ velocity: brighter layers when played harder
    (53, "Soft Spoken", "warm", "Played softly: a round triangle pad. Played harder: saws open up, and harder still an FM edge speaks.",
     {"Soft": 80, "Warm": 75, "Tender": 70, "Intimate": 65, "Smooth": 70, "Verse": 60},
     merge(L("a", level=-5, va_osc1_wave=TRI, va_osc2_wave=SINE, va_osc2_fine=6, va_mix=45, va_unison=2, va_detune=6, va_drift=20,
             filter_type=LP12, filter_cutoff=1500, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=45),
           L("b", engine=VA, level=-11, velLow=80, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=8, va_mix=50, va_unison=3, va_detune=10, va_spread=70,
             filter_type=LP24, filter_cutoff=1800, filter_keytrack=40, amp_attack=0.5, amp_release=2.0, amp_velocity=60),
           L("c", engine=FM, level=-16, velLow=105, fm_algorithm=0, fm_unison=2, fm_detune=6, amp_attack=0.3, amp_decay=3, amp_sustain=70, amp_release=2.0, amp_velocity=60),
           fm_ops("c", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.7, decay=3, sustain=40)}),
           hall(22, 52, 3.2, 15, 48), ens(28), width(100)),
     [], []),
    (54, "Rising Sun", "analog", "A saw pad that grows with the touch: an octave of saws and bright air join when the chord is played firmly.",
     {"Bright": 75, "Hopeful": 75, "Analog": 75, "Chorus": 70, "Featured": 55, "Open": 60},
     merge(L("a", level=-7, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=7, va_mix=50, va_unison=3, va_detune=11, va_spread=65,
             filter_type=LP24, filter_cutoff=1700, filter_keytrack=40, filter_envAmount=0.8, fenv_attack=0.6, fenv_decay=3, fenv_sustain=50, fenv_release=2,
             amp_attack=0.3, amp_decay=2, amp_sustain=100, amp_release=1.8, amp_velocity=45),
           L("b", engine=VA, level=-12, velLow=75, va_osc1_wave=SAW, va_osc2_wave=PULSE, va_osc2_pw=30, va_mix=40, va_unison=3, va_detune=10, va_spread=85, transpose=12,
             filter_type=LP12, filter_cutoff=3200, filter_keytrack=40, amp_attack=0.3, amp_release=1.8, amp_velocity=60),
           L("c", engine=NOISE, level=-29, velLow=75, noise_type=0, noise_color=25, filter_type=HP12, filter_cutoff=3000, amp_attack=0.6, amp_release=1.8, amp_velocity=50),
           hall(22, 64, 3.6, 15, 58), ens(32, 0.5, 50), width(125)),
     [], []),
    (55, "Glass Petal", "sparkle", "A soft additive bed; a firmer touch rings FM bells, and the hardest notes add a glass wavetable two octaves up.",
     {"Glassy": 80, "Sparkling": 75, "Fresh": 70, "Fantasy": 60, "Clear": 70, "Pre-Chorus": 55},
     merge(L("a", engine=ADD, level=-7, add_partials=20, add_tilt=-7, add_octaveMix=40, add_unison=2, add_detune=5, add_spread=60,
             filter_type=LP12, filter_cutoff=2800, filter_keytrack=40, amp_attack=0.4, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=45),
           L("b", engine=FM, level=-11, velLow=70, fm_algorithm=0, fm_unison=3, fm_detune=7, fm_spread=85, transpose=12,
             amp_attack=0.03, amp_decay=3, amp_sustain=60, amp_release=2.5, amp_velocity=65),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=4, index=0.8, decay=2.2, sustain=20)}),
           L("c", engine=WT, level=-17, velLow=100, wt_table=GLASS, wt_position=45, wt_unison=2, wt_detune=7, wt_spread=90, transpose=24,
             filter_type=HP12, filter_cutoff=600, filter_keytrack=80, amp_attack=0.2, amp_decay=4, amp_sustain=60, amp_release=2.8, amp_velocity=60),
           hall(30, 70, 5, 20, 62), width(128)),
     [], []),
    (56, "Grey Morning", "lyrical", "A still, sighing wavetable at a soft touch; pressing harder adds a thin, lonely pulse. A hush of noise behind.",
     {"Sad": 75, "Nostalgic": 70, "Thin": 60, "Still": 70, "Verse": 65, "Hazy": 55},
     merge(L("a", engine=WT, level=-6, wt_table=VOCAL, wt_position=25, wt_unison=2, wt_detune=6, wt_spread=55,
             filter_type=LP12, filter_cutoff=1500, filter_keytrack=40, amp_attack=1.0, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=40),
           L("b", engine=VA, level=-12, velLow=80, va_osc1_wave=PULSE, va_osc1_pw=18, va_unison=2, va_detune=7, va_spread=70,
             filter_type=LP12, filter_cutoff=2200, filter_keytrack=50, amp_attack=0.7, amp_release=2.6, amp_velocity=60),
           L("c", engine=NOISE, level=-31, noise_type=1, noise_color=-25, noise_variation=30, amp_attack=1.5, amp_release=2.6, amp_velocity=30),
           hall(32, 66, 5.5, 35, 44), width(105)),
     [], []),
    # ------------------------------------------------------------------ rhythm: pad (A + B) with an arpeggio and a gate under it
    (57, "Night Drive", "rhythm", "A dark saw pad with an FM body; under it an FM arpeggio in sixteenths and a gated saw pulse, like lights passing.",
     {"Pulsing": 80, "Dark": 65, "Digital": 60, "Thick": 65, "Chorus": 60, "Featured": 50},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=8, va_mix=50, va_unison=3, va_detune=11, va_spread=65, va_drift=15,
             filter_type=LP24, filter_cutoff=1100, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=1.8, amp_velocity=40),
           L("b", engine=FM, level=-15, fm_algorithm=0, amp_attack=0.6, amp_release=1.8, amp_velocity=40),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=1, index=0.5, decay=4, sustain=70)}),
           # the arpeggio: -4.5 dB and a softer FM edge after listening (2026-11-29 "the arpeggio is loud"),
           # now level with the arpeggio of Fireflies (approved in the same listening)
           L("c", engine=FM, level=-17.5, fm_algorithm=0, fm_unison=2, fm_detune=6, fm_spread=80, transpose=12, pan=-25,
             amp_attack=0.005, amp_decay=0.35, amp_sustain=20, amp_release=0.3, amp_velocity=50, **arp(ARP_UP, R16, 2, 55)),
           fm_ops("c", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.65, decay=0.3, sustain=15)}),
           L("d", engine=VA, level=-14, va_osc1_wave=SAW, va_unison=2, va_detune=8, va_spread=60, pan=25, filter_type=LP12, filter_cutoff=1800, filter_keytrack=40,
             amp_attack=0.05, amp_release=0.8, amp_velocity=40, **gate("x..x..x.x..x..x.", G16, 85, 30)),
           hall(22, 62, 3.8, 18, 46), ens(25), width(118),
           {"fx.sendB.fromC": 10}),
     [("fx.sendB.1", "delay.pingPong", 100, {1: 375, 2: 375, 3: 7, 4: 30, 5: 200, 6: 6000, 7: 0.5, 8: 10})], []),  # dotted eighths
    (58, "Fireflies", "rhythm", "A soft wavetable and additive bed; high FM notes of the chord flicker at random and a faint noise shimmer blinks.",
     {"Pulsing": 65, "Fantasy": 70, "Sparkling": 75, "Dreamy": 70, "Gentle": 65, "Background": 55},
     merge(L("a", engine=WT, level=-6, wt_table=SOFT_MORPH, wt_position=25, wt_unison=2, wt_detune=8, wt_spread=65,
             filter_type=LP12, filter_cutoff=1700, filter_keytrack=40, amp_attack=0.9, amp_decay=2, amp_sustain=100, amp_release=2.6, amp_velocity=35),
           L("b", engine=ADD, level=-14, add_partials=16, add_tilt=-8, add_octaveMix=40, add_unison=2, transpose=12, amp_attack=1.2, amp_release=2.6, amp_velocity=35),
           L("c", engine=FM, level=-14, fm_algorithm=0, fm_unison=2, fm_detune=6, fm_spread=90, transpose=24,
             amp_attack=0.005, amp_decay=0.9, amp_sustain=0, amp_release=0.9, amp_velocity=50, **arp(ARP_RANDOM, R8, 1, 60)),
           fm_ops("c", {1: dict(ratio=1, level=100), 2: dict(ratio=3, index=0.6, decay=0.6, sustain=10)}),
           L("d", engine=NOISE, level=-27, noise_type=0, noise_resonance=75, transpose=24, amp_attack=0.05, amp_release=1.0, amp_velocity=30,
             **gate("x...x.x...x..x..", G16, 90, 45)),
           hall(34, 74, 5.5, 25, 58), width(132)),
     [], []),
    (59, "Clockwork Garden", "rhythm", "A plain triangle and organ-wavetable pad; an additive arpeggio walks up and down and a pulse ticks in eighths.",
     {"Pulsing": 75, "Innocent": 65, "Organic": 55, "Grounded": 60, "Pre-Chorus": 65, "Fresh": 55},
     merge(L("a", level=-6, va_osc1_wave=TRI, va_osc2_wave=SINE, va_osc2_semi=12, va_mix=25, va_unison=2, va_detune=6,
             filter_type=LP12, filter_cutoff=2000, filter_keytrack=40, amp_attack=0.4, amp_decay=2, amp_sustain=100, amp_release=1.8, amp_velocity=40),
           L("b", engine=WT, level=-15, wt_table=ORGAN, wt_position=20, wt_unison=2, wt_detune=6, wt_spread=60,
             filter_type=LP12, filter_cutoff=1600, filter_keytrack=40, amp_attack=0.5, amp_release=1.8, amp_velocity=40),
           L("c", engine=ADD, level=-13, add_partials=16, add_tilt=-5, add_octaveMix=60, transpose=12, pan=20,
             amp_attack=0.005, amp_decay=0.5, amp_sustain=10, amp_release=0.4, amp_velocity=50, **arp(ARP_UPDOWN, R16, 1, 50)),
           L("d", engine=VA, level=-15, va_osc1_wave=PULSE, va_osc1_pw=25, pan=-20, filter_type=LP12, filter_cutoff=1500, filter_keytrack=50,
             amp_attack=0.02, amp_release=0.5, amp_velocity=40, **gate("x.x.x.x.", G8, 90, 20)),
           hall(22, 55, 3.2, 15, 52), width(112)),
     [], []),
    (60, "Slow Engine", "rhythm", "Heavy saws over a sub; a wavetable swells in eighths and a low FM figure repeats the chord as played. Warm and steady.",
     {"Pulsing": 70, "Thick": 75, "Warm": 70, "Flowing": 60, "Wide": 60, "Support": 60},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=-8, va_mix=50, va_unison=4, va_detune=13, va_spread=70, va_drift=20,
             filter_type=LP24, filter_cutoff=900, filter_keytrack=40, filter_drive=10, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=VA, level=-14, va_osc1_wave=SINE, transpose=-12, amp_attack=0.6, amp_release=2.0, amp_velocity=40),
           L("c", engine=WT, level=-13, wt_table=SOFT_MORPH, wt_position=45, wt_unison=3, wt_detune=10, wt_spread=85,
             filter_type=LP12, filter_cutoff=2000, filter_keytrack=40, amp_attack=0.1, amp_release=1.2, amp_velocity=40, **gate("x.xx.x.x", G8, 75, 55)),
           L("d", engine=FM, level=-14, fm_algorithm=0, fm_unison=2, fm_detune=6, fm_spread=70,
             amp_attack=0.01, amp_decay=0.6, amp_sustain=25, amp_release=0.5, amp_velocity=50, **arp(ARP_PLAYED, R8, 1, 65)),
           fm_ops("d", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.6, decay=0.5, sustain=20)}),
           hall(24, 62, 4, 18, 44), ens(28, 0.35, 55), width(125)),
     [], []),
]

# Loudness trims (dB, added to every layer level) from scripts/calibrate_p7_levels.py: bright_100 steady
# RMS brought to the factory median (-19.3 dBFS).
TRIM_DB = {'Deep Meadow': 1.3, 'Crystal Canopy': 2.5, 'Velvet Night': -2.7, 'Northern Lights': 1.8, 'Twin Rivers': 2.0, 'Glass Tower': -1.5, 'Choir Stairs': 4.0, 'Still Water': -0.5, 'Ember and Frost': -0.5, 'Split Horizon': 4.0, 'Valley Fog': 1.7, 'Lantern Path': 1.0, 'Soft Spoken': -0.4, 'Rising Sun': 2.7, 'Glass Petal': -0.5, 'Grey Morning': 1.8, 'Night Drive': 1.0, 'Fireflies': -2.4, 'Clockwork Garden': -0.2, 'Slow Engine': 0.5}

def main():
    load_types()
    write_sounds(SOUNDS, TRIM_DB)

if __name__ == "__main__":
    main()
