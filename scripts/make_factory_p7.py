#!/usr/bin/env python3
"""Phase 7-3: twenty more factory Full Sounds (21..40), each a separate ready-to-use pad (no variants, D-055).

Main categories (PRESET_DESIGN §5), filling what the first 20 lack towards a 40-sound set:
analog 5, sparkle 1, warm 4, sad 4, thin / airy 3, natural motion 2, special 1.

Sounds are written with the prototype FX vocabulary (proto.hall / ensemble / imager, see scripts/fxmap.py),
migrated to FX slots here, plus optional extra slots given with physical values (converted by
sonoveil_fxnorm). Afterwards run scripts/assign_factory_macros.py (standard macro routes) and
scripts/calibrate_p7_levels.py (loudness). Re-running keeps each file's status and review notes.

usage: FXNORM=build/Release/sonoveil_fxnorm python3 scripts/make_factory_p7.py
"""
import json, os, pathlib, re, subprocess, sys, uuid

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import fxmap

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "Resources/Presets/Factory"
NS = uuid.UUID("5c0e7e11-0000-4000-8000-000000000073")
VA, FM, WT, NOISE, ADD = 0, 1, 2, 3, 4
SINE, TRI, SAW, PULSE = 0, 1, 2, 3
LP12, LP24, HP12, HP24, BP12 = 0, 1, 2, 3, 4

TYPES = {}
def load_types():
    out = subprocess.run([os.environ["FXNORM"], "--types"], capture_output=True, text=True, check=True).stdout
    for line in out.splitlines():
        i, t = line.split()
        TYPES[t] = int(i)

def norm(type_id, k, value):
    r = subprocess.run([os.environ["FXNORM"]], input=f"{type_id} {k} {value}\n", capture_output=True, text=True).stdout.strip()
    if r == "ERR": sys.exit(f"{type_id} p{k}={value}: out of range")
    return round(float(r), 6)

def L(s, **kw):
    """layer parameters: L('a', va_osc1_wave=SAW) -> {'layer.a.va.osc1.wave': 2}"""
    return {f"layer.{s}." + k.replace("_", "."): v for k, v in kw.items()}

def slot(prefix, type_id, mix, values):
    p = {f"{prefix}.type": TYPES[type_id], f"{prefix}.on": 1, f"{prefix}.mix": mix}
    for k, v in values.items(): p[f"{prefix}.p{k}"] = norm(type_id, k, v)
    return p

def hall(mix, size=60, decay=4, predelay=20, tone=50):
    return {"proto.hall.mix": mix, "proto.hall.size": size, "proto.hall.decay": decay, "proto.hall.predelay": predelay, "proto.hall.tone": tone}

def ens(mix, rate=0.4, depth=50):
    return {"proto.ensemble.mix": mix, "proto.ensemble.rate": rate, "proto.ensemble.depth": depth}

def width(w, mono_bass=1):
    return {"proto.imager.width": w, "proto.imager.monoBass": mono_bass}

def lfo(n, rate, shape=0, mode=0):
    # mode 0 = Free: the slow drifts do not restart with the transport
    return {f"mod.lfo{n}.rate": rate, f"mod.lfo{n}.shape": shape, f"mod.lfo{n}.mode": mode}

def route(src, dest, amount):
    return {"source": src, "destination": dest, "amount": amount, "polarity": "bipolar", "curve": "linear"}

def fm_ops(s, ops):
    """ops: {n: dict(ratio=, level=, index=, attack=, decay=, sustain=, release=, detune=)}"""
    p = {}
    for n, o in ops.items():
        for k, v in o.items(): p[f"layer.{s}.fm.op{n}.{k}"] = v
    return p

def merge(*ds):
    out = {}
    for d in ds: out.update(d)
    return out

# (number, name, category, description, tags, parameters, extra FX slots, routes)
SOUNDS = [
    # ------------------------------------------------------------------ basic analog
    (21, "Winter Sun", "analog", "Classic bright poly pad: four detuned saws, a slow filter glow and a quiet FM octave.",
     {"Bright": 70, "Warm": 60, "Analog": 85, "Chorus": 70, "Open": 60, "Support": 60},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=7, va_mix=50, va_unison=4, va_detune=14, va_spread=70, va_drift=15,
             filter_type=LP24, filter_cutoff=2400, filter_resonance=5, filter_keytrack=40, filter_envAmount=1.0,
             fenv_attack=0.8, fenv_decay=4, fenv_sustain=40, fenv_release=2, amp_attack=0.35, amp_decay=2, amp_sustain=95, amp_release=1.6, amp_velocity=40),
           L("b", engine=FM, level=-18, fm_algorithm=0, amp_attack=0.5, amp_release=1.6, amp_velocity=40),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.5, decay=3, sustain=50)}),
           hall(22, 65, 3.5), ens(35, 0.5, 50), width(120)),
     [], []),
    (22, "Soft Clouds", "analog", "Mellow pulse-and-triangle pad with a slow swell; sits quietly under a verse.",
     {"Soft": 85, "Calm": 75, "Analog": 70, "Verse": 70, "Background": 75},
     merge(L("a", level=-6, va_osc1_wave=PULSE, va_osc1_pw=35, va_osc2_wave=TRI, va_osc2_semi=-12, va_mix=40, va_unison=2, va_detune=8, va_drift=15,
             filter_type=LP24, filter_cutoff=1100, filter_keytrack=30, filter_envAmount=0.5,
             fenv_attack=1.5, fenv_decay=3, fenv_sustain=50, fenv_release=2, amp_attack=0.9, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=35),
           L("b", engine=FM, level=-21, fm_algorithm=0, amp_attack=1.0, amp_release=2.2, amp_velocity=30),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=3, index=0.25, decay=4, sustain=60)}),
           hall(25, 60, 4.5, 25, 45), ens(40, 0.35, 50), width(110)),
     [], []),
    (23, "Pale Horizon", "analog", "Saws that open slowly after each chord, with a faint FM shine fading in: a sense of expectation.",
     {"Hopeful": 80, "Airy": 55, "Analog": 70, "Pre-Chorus": 75, "Evolving": 50},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_semi=12, va_osc2_fine=-5, va_mix=30, va_unison=3, va_detune=10, va_spread=60,
             filter_type=LP12, filter_cutoff=600, filter_resonance=10, filter_keytrack=40, filter_envAmount=2.0,
             fenv_attack=3.5, fenv_decay=6, fenv_sustain=60, fenv_release=3, amp_attack=1.2, amp_decay=2, amp_sustain=100, amp_release=2.5, amp_velocity=35),
           L("b", engine=FM, level=-20, fm_algorithm=0, amp_attack=2.5, amp_release=2.5, amp_velocity=30),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=4, index=0.35, attack=3, decay=4, sustain=80)}),
           hall(30, 75, 5, 30, 55), ens(25), width(130)),
     [], []),
    (24, "Silk Strings", "analog", "Smooth string-machine ensemble: six detuned saws, deep ensemble, a touch of tape warmth.",
     {"Smooth": 85, "Warm": 70, "Full": 65, "Analog": 80, "Support": 70},
     merge(L("a", level=-7, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=9, va_mix=50, va_unison=6, va_detune=16, va_spread=80, va_drift=20,
             filter_type=LP12, filter_cutoff=3000, filter_keytrack=50, amp_attack=0.25, amp_decay=1, amp_sustain=100, amp_release=1.2, amp_velocity=40),
           L("b", engine=VA, level=-15, va_osc1_wave=TRI, va_unison=1, transpose=-12, filter_type=LP12, filter_cutoff=800,
             amp_attack=0.3, amp_release=1.2, amp_velocity=40),
           hall(18, 55, 2.8), ens(60, 0.6, 70), width(115)),
     [("fx.master.3", "tex.tape", 100, {1: 6, 2: 9000, 3: 1.0})], []),
    (25, "Clear Sky", "analog", "Clean, fresh analog pad with an octave pulse on top; bright without being wide or sharp.",
     {"Bright": 80, "Fresh": 80, "Clear": 70, "Analog": 60, "Chorus": 65},
     merge(L("a", level=-8, va_osc1_wave=SAW, va_osc2_wave=PULSE, va_osc2_pw=25, va_osc2_semi=12, va_mix=35, va_unison=3, va_detune=9, va_spread=60,
             filter_type=LP12, filter_cutoff=4500, filter_keytrack=30, amp_attack=0.3, amp_decay=2, amp_sustain=100, amp_release=1.8, amp_velocity=40),
           L("b", engine=FM, level=-19, fm_algorithm=0, amp_attack=0.4, amp_release=1.8, amp_velocity=40),
           fm_ops("b", {1: dict(ratio=2, level=100), 2: dict(ratio=1, index=0.4, decay=3, sustain=70)}),
           hall(22, 60, 3.5, 15, 60), width(110)),
     [("fx.master.3", "eq.tilt", 100, {1: 1.5, 2: 1500})], []),
    # ------------------------------------------------------------------ sparkle
    (26, "Silver Lining", "sparkle", "Soft triangle body with a fine FM glitter that rings out and settles into the chord.",
     {"Sparkling": 85, "Clear": 70, "Hopeful": 65, "Chorus": 60, "Glassy": 50},
     merge(L("a", level=-8, va_osc1_wave=TRI, va_osc2_wave=SINE, va_osc2_semi=12, va_mix=30, va_unison=2, va_detune=6,
             filter_type=LP12, filter_cutoff=2000, filter_keytrack=40, amp_attack=0.3, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=FM, level=-15, fm_algorithm=0, fm_unison=3, fm_detune=8, fm_spread=80, amp_attack=0.08, amp_decay=3, amp_sustain=70, amp_release=2.5, amp_velocity=50),
           fm_ops("b", {1: dict(ratio=2, level=100), 2: dict(ratio=5, index=0.9, decay=2.5, sustain=25)}),
           hall(30, 70, 5, 20, 60), width(125)),
     [], []),
    # ------------------------------------------------------------------ warm / soft
    (27, "Tender Light", "warm", "Close, gentle triangle-and-sine pad with a soft FM body; small and intimate.",
     {"Warm": 75, "Tender": 85, "Soft": 80, "Intimate": 70, "Verse": 70},
     merge(L("a", level=-5, va_osc1_wave=TRI, va_osc2_wave=SINE, va_osc2_fine=6, va_mix=50, va_unison=2, va_detune=6, va_drift=20,
             filter_type=LP12, filter_cutoff=1500, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=FM, level=-16, fm_algorithm=0, amp_attack=0.7, amp_release=2.0, amp_velocity=40),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=1, index=0.5, decay=4, sustain=70)}),
           hall(20, 50, 3), ens(30), width(95)),
     [], []),
    (28, "Amber Room", "warm", "Rounded additive tone with a sine sub and a little tube colour, like a warm room.",
     {"Warm": 85, "Intimate": 65, "Organic": 60, "Calm": 70, "Support": 65},
     merge(L("a", engine=ADD, level=-6, add_partials=24, add_tilt=-9, add_oddEven=-20, add_octaveMix=15, add_unison=2, add_detune=5,
             filter_type=LP12, filter_cutoff=2500, filter_keytrack=40, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=1.8, amp_velocity=40),
           L("b", engine=VA, level=-17, va_osc1_wave=SINE, transpose=-12, amp_attack=0.5, amp_release=1.8, amp_velocity=40),
           hall(20, 35, 2.2, 10, 45), ens(20), width(100)),
     [("fx.master.3", "tex.tube", 100, {1: 6, 2: 20, 3: 9000})], []),
    (29, "Hearthside", "warm", "Thick, grounded warmth: a soft wavetable over a low saw, filtered dark.",
     {"Warm": 85, "Thick": 75, "Full": 60, "Grounded": 70, "Background": 65},
     merge(L("a", engine=WT, level=-6, wt_table=0, wt_position=30, wt_unison=3, wt_detune=10, wt_spread=60,
             filter_type=LP24, filter_cutoff=900, filter_keytrack=40, filter_drive=15, amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.2, amp_velocity=40),
           L("b", engine=VA, level=-14, va_osc1_wave=SAW, transpose=-12, filter_type=LP12, filter_cutoff=500, amp_attack=0.7, amp_release=2.2, amp_velocity=40),
           hall(20, 55, 3.5, 20, 40), ens(25), width(100)),
     [], []),
    (30, "Soft Wool", "warm", "Fuzzy, dark analog pad with a faint breath of noise; warm and blurred.",
     {"Warm": 80, "Soft": 80, "Hazy": 60, "Calm": 65, "Background": 75},
     merge(L("a", level=-4, va_osc1_wave=PULSE, va_osc1_pw=50, va_osc2_wave=SAW, va_osc2_fine=-8, va_mix=50, va_unison=3, va_detune=9, va_drift=25,
             filter_type=LP24, filter_cutoff=650, filter_keytrack=50, filter_drive=20, amp_attack=1.0, amp_decay=2, amp_sustain=100, amp_release=2.5, amp_velocity=35),
           L("b", engine=NOISE, level=-30, noise_type=2, noise_color=-40, noise_variation=20, amp_attack=1.2, amp_release=2.5, amp_velocity=30),
           hall(30, 60, 5, 20, 35), ens(30), width(105)),
     [], []),
    # ------------------------------------------------------------------ sad / lyrical
    (31, "Evening Haze", "sad", "Hazy, drifting saws with tape wobble and a faint echo, like a memory at dusk.",
     {"Hazy": 85, "Nostalgic": 85, "Bittersweet": 70, "Bridge": 65, "Warm": 50},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=12, va_mix=50, va_unison=4, va_detune=18, va_spread=60, va_drift=45,
             filter_type=LP12, filter_cutoff=1000, filter_keytrack=30, amp_attack=0.8, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=35),
           L("b", engine=FM, level=-20, fm_algorithm=0, fm_unison=2, fm_detune=12, amp_attack=1.0, amp_release=3.0, amp_velocity=30),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=1, index=0.3, decay=4, sustain=80)}),
           hall(35, 65, 6, 20, 35), ens(45, 0.25, 70), width(115),
           {"fx.sendB.fromA": 15, "fx.sendB.fromB": 15}),
     [("fx.master.3", "tex.tape", 100, {1: 8, 2: 6000, 3: 1.5}),
      ("fx.sendB.1", "delay.tape", 100, {1: 375, 2: 500, 3: 0, 4: 30, 5: 2500, 6: 40, 7: 20, 8: 30})], []),
    (32, "Faded Letter", "sad", "A soft, voice-like wavetable that sighs in slowly: melancholic and tender.",
     {"Melancholic": 85, "Tender": 70, "Soft": 70, "Bridge": 70, "Organic": 45},
     merge(L("a", engine=WT, level=-6, wt_table=2, wt_position=35, wt_unison=2, wt_detune=7, wt_spread=60,
             filter_type=LP12, filter_cutoff=1800, filter_keytrack=40, amp_attack=1.0, amp_decay=2, amp_sustain=100, amp_release=2.5, amp_velocity=35),
           L("b", engine=FM, level=-22, fm_algorithm=0, amp_attack=1.5, amp_release=2.5, amp_velocity=30),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=1, index=0.2, decay=4, sustain=80)}),
           hall(35, 65, 5.5, 40, 45), width(110)),
     [], []),
    (33, "Last Train", "sad", "Thin, distant pulse pad with a darker tilt; sounds far away and a little lonely.",
     {"Distant": 85, "Nostalgic": 75, "Thin": 60, "Sad": 60, "Bridge": 65},
     merge(L("a", level=-6, va_osc1_wave=PULSE, va_osc1_pw=20, va_osc2_wave=TRI, va_osc2_semi=-12, va_mix=45, va_unison=2, va_detune=6,
             filter_type=LP24, filter_cutoff=1300, filter_keytrack=50, amp_attack=0.4, amp_decay=2, amp_sustain=100, amp_release=2.5, amp_velocity=40, depth=50),
           L("b", engine=FM, level=-20, fm_algorithm=0, amp_attack=0.5, amp_release=2.5, amp_velocity=40, depth=50),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=3, index=0.4, decay=3, sustain=30)}),
           hall(30, 80, 5.5, 30, 45), width(105)),
     [("fx.master.3", "eq.tilt", 100, {1: -2, 2: 1200})], []),
    (34, "Rain Window", "sad", "Hollow, clarinet-like additive tone with a soft hush of rain behind it.",
     {"Sad": 75, "Intimate": 75, "Calm": 65, "Verse": 65, "Organic": 50},
     merge(L("a", engine=ADD, level=-6, add_partials=20, add_tilt=-8, add_oddEven=70, add_unison=2, add_detune=5,
             filter_type=LP12, filter_cutoff=2200, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=NOISE, level=-32, noise_type=1, noise_color=-30, noise_variation=40, noise_variationRate=0.5, amp_attack=1.0, amp_release=2.0, amp_velocity=30),
           hall(30, 60, 4.5, 20, 45), width(100)),
     [], []),
    # ------------------------------------------------------------------ thin / airy
    (35, "Thin Air", "airy", "A thin triangle, high-passed in step with the pitch, with breathy air above it; leaves the low mids free.",
     {"Thin": 85, "Airy": 80, "Light": 70, "Verse": 60, "Background": 75},
     merge(L("a", level=-6, va_osc1_wave=TRI, va_unison=2, va_detune=6, filter_type=HP12, filter_cutoff=450, filter_keytrack=100,
             amp_attack=0.7, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=35),
           L("b", engine=NOISE, level=-28, noise_type=0, noise_color=20, filter_type=HP12, filter_cutoff=2000, amp_attack=1.2, amp_release=2.0, amp_velocity=30),
           hall(35, 70, 5, 25, 65), width(140)),
     [], []),
    (36, "Paper Lantern", "airy", "Light octave-built tone, like a flute in a paper lantern, with a faint glow two octaves up.",
     {"Light": 80, "Innocent": 70, "Floating": 65, "Intimate": 55, "Airy": 55},
     merge(L("a", engine=ADD, level=-8, add_partials=16, add_tilt=-3, add_octaveMix=70, add_unison=2, add_detune=4,
             filter_type=HP12, filter_cutoff=300, filter_keytrack=100, amp_attack=0.5, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=FM, level=-24, fm_algorithm=0, amp_attack=1.0, amp_release=2.0, amp_velocity=35),
           fm_ops("b", {1: dict(ratio=4, level=100), 2: dict(ratio=1, index=0.2, decay=4, sustain=80)}),
           hall(30, 60, 4.5, 20, 55), width(115)),
     [], []),
    (37, "Morning Mist", "airy", "Diffuse, floating glass wavetable, high-passed, slow to arrive, with a veil of air.",
     {"Airy": 85, "Floating": 80, "Calm": 70, "Ethereal": 65, "Background": 75},
     merge(L("a", engine=WT, level=-4, wt_table=1, wt_position=15, wt_unison=3, wt_detune=8, wt_spread=80,
             filter_type=HP12, filter_cutoff=350, filter_keytrack=100, amp_attack=2.0, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=30, diffusion=40),
           L("b", engine=NOISE, level=-30, noise_type=1, noise_color=10, noise_variation=30, amp_attack=2.0, amp_release=3.0, amp_velocity=30),
           hall(40, 85, 6, 40, 55), width(150)),
     [], []),
    # ------------------------------------------------------------------ natural motion
    (38, "Gentle Tide", "motion", "Warm saws whose filter and FM shine rise and fall slowly, like a calm tide.",
     {"Flowing": 80, "Calm": 70, "Evolving": 65, "Support": 65, "Warm": 50},
     merge(L("a", level=-6, va_osc1_wave=SAW, va_osc2_wave=SAW, va_osc2_fine=8, va_mix=50, va_unison=3, va_detune=10,
             filter_type=LP24, filter_cutoff=900, filter_keytrack=40, amp_attack=0.6, amp_decay=2, amp_sustain=100, amp_release=2.0, amp_velocity=40),
           L("b", engine=FM, level=-18, fm_algorithm=0, amp_attack=0.8, amp_release=2.0, amp_velocity=35),
           fm_ops("b", {1: dict(ratio=1, level=100), 2: dict(ratio=2, index=0.4, decay=4, sustain=80)}),
           lfo(1, 0.08), lfo(2, 0.05, 1),
           hall(30, 65, 5, 20, 45), ens(30), width(115)),
     [], [route("lfo1", "layer.a.filter.cutoff", 0.12), route("lfo2", "layer.b.level", 0.1)]),
    (39, "Drifting Leaves", "motion", "Slow pulse-width movement over an organic, slightly inharmonic additive layer.",
     {"Evolving": 75, "Organic": 70, "Dreamy": 60, "Gentle": 70, "Pre-Chorus": 50},
     merge(L("a", level=-6, va_osc1_wave=PULSE, va_osc1_pw=40, va_osc2_wave=PULSE, va_osc2_pw=60, va_osc2_fine=5, va_mix=50, va_unison=2, va_detune=7,
             filter_type=LP12, filter_cutoff=1400, filter_keytrack=40, amp_attack=0.8, amp_decay=2, amp_sustain=100, amp_release=2.5, amp_velocity=40),
           L("b", engine=ADD, level=-16, add_partials=24, add_tilt=-6, add_octaveMix=30, add_inharmonicity=8, add_unison=2,
             amp_attack=1.2, amp_release=2.5, amp_velocity=35),
           lfo(1, 0.15, 1), lfo(2, 0.11),
           hall(30, 65, 5, 20, 50), ens(20), width(115)),
     [], [route("lfo1", "layer.a.va.osc1.pw", 0.2), route("lfo2", "layer.b.add.tilt", 0.1)]),
    # ------------------------------------------------------------------ special
    (40, "Distant Signal", "special", "Faintly inharmonic FM with pitched noise and a diffuse echo: mysterious, for intros and cinematic beds.",
     {"Mysterious": 85, "Cosmic": 75, "Cinematic": 70, "Digital": 55, "Background": 60},
     merge(L("a", engine=FM, level=-8, fm_algorithm=0, fm_unison=2, fm_detune=8, filter_type=LP12, filter_cutoff=3000,
             amp_attack=1.5, amp_decay=2, amp_sustain=100, amp_release=3.0, amp_velocity=35),
           fm_ops("a", {1: dict(ratio=1, level=100), 2: dict(ratio=1.41, index=0.4, decay=6, sustain=40)}),
           L("b", engine=NOISE, level=-24, noise_type=0, noise_resonance=70, amp_attack=2.0, amp_release=3.0, amp_velocity=30),
           hall(35, 80, 6, 40, 45), width(130),
           {"fx.sendB.fromA": 20, "fx.sendB.fromB": 20}),
     [("fx.sendB.1", "delay.diffusion", 100, {1: 500, 2: 750, 3: 0, 4: 45})], []),
]

# Loudness trims (dB, added to every layer level) from scripts/calibrate_p7_levels.py: bright_100 steady
# RMS brought to the factory median (-19.3 dBFS) unless a sound is meant to be quieter.
TRIM_DB = {'Winter Sun': 2.1, 'Soft Clouds': -1.1, 'Pale Horizon': 3.1, 'Silk Strings': 2.7, 'Clear Sky': 2.4, 'Silver Lining': 2.0, 'Tender Light': -0.6, 'Amber Room': -1.2, 'Hearthside': -3.2, 'Soft Wool': -3.2, 'Evening Haze': 1.7, 'Faded Letter': 5.6, 'Last Train': -2.0, 'Rain Window': -1.0, 'Thin Air': 8.9, 'Paper Lantern': 3.1, 'Morning Mist': 5.1, 'Gentle Tide': 1.1, 'Drifting Leaves': -2.7, 'Distant Signal': 0.9}

CATEGORY_ID = {"analog": "analog", "sparkle": "sparkle", "warm": "warm", "sad": "lyrical", "lyrical": "lyrical", "airy": "airy", "motion": "motion",
               "rhythm": "rhythm", "special": "special"}  # Search.h soundCategories

def enable_layers(p):
    """Layers B-D are off by default: a layer the sound describes must be switched on.
    (Sounds 21-40 were first written without this, so their second layer was silent - fixed 2026-11-29.)"""
    for s in "bcd":
        if any(k.startswith(f"layer.{s}.") for k in p) and f"layer.{s}.enabled" not in p:
            p[f"layer.{s}.enabled"] = 1

DEFAULTS = {}
def load_defaults():
    out = subprocess.run([os.environ["FXNORM"], "--defaults"], capture_output=True, text=True, check=True).stdout
    for line in out.splitlines():
        t, k, v = line.split()
        DEFAULTS.setdefault(t, {})[int(k)] = float(v)

def slot_full(prefix, type_id, mix, values):
    """slot() with every parameter the type has: the ones not given take the type's default (an unset slot
    parameter would otherwise stay at the registry's generic 0.5, which means something else per type)"""
    if not DEFAULTS: load_defaults()
    return slot(prefix, type_id, mix, {**DEFAULTS[type_id], **values})

def write_sounds(sounds, trim_db, full_slot_defaults=False):
    """full_slot_defaults: extra FX slots get the type defaults for the parameters they do not give
    (make_factory_p9.py onwards; sounds 21-60 keep what they were generated with). A "__modData" entry in
    the parameters becomes payload.modData (MSEG points, step values; Core/ModData.h)."""
    for number, name, category, desc, tags, params, slots, routes in sounds:
        p = dict(params)
        mod_data = p.pop("__modData", None)
        enable_layers(p)
        rs = [dict(r) for r in routes]
        for k in [k for k in p if re.fullmatch(r"layer\.[abcd]\.level", k)]:
            p[k] = round(p[k] + trim_db.get(name, 0.0), 2)
            if p[k] > 6.0: sys.exit(f"{name}: {k} = {p[k]} dB is above the +6 dB range; make the sound itself louder")
        fxmap.migrate(p, rs)
        for prefix, type_id, mix, values in slots: p.update((slot_full if full_slot_defaults else slot) (prefix, type_id, mix, values))
        f = OUT / f"{number:02d} {name}.json"
        old = json.load(open(f)) if f.exists() else {}
        doc = {
            "schemaVersion": 1, "uuid": str(uuid.uuid5(NS, "fullSound/" + name)), "kind": "fullSound", "name": name,
            "author": "SONOVEIL Factory", "status": old.get("status", "candidate"), "description": desc, "category": CATEGORY_ID[category], "tags": tags,
            "familyId": None, "variantRole": None, "familyName": None,
            "payload": {"parameters": {k: (round(v, 6) if isinstance(v, float) else v) for k, v in p.items()}, "routes": rs},
        }
        if mod_data: doc["payload"]["modData"] = mod_data
        if "review" in old: doc["review"] = old["review"]
        json.dump(doc, open(f, "w"), indent=2, ensure_ascii=False)
        print(f"wrote {f.name} ({category})")

def main():
    load_types()
    write_sounds(SOUNDS, TRIM_DB)

if __name__ == "__main__":
    main()
