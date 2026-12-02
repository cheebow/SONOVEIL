#!/usr/bin/env python3
"""Writes the 20 factory Motion presets (SPEC 9.2 names 19; Glimmer added in Phase 7-4) to Resources/Presets/Motion.

kind "motion": the modulators' parameters (mod.*), their shapes (payload.modData) and the routes from
modulators (not macros / XY). Loading one keeps the sound, its macro assignments, Space and FX
(D-030, D-042). Missing mod.* ids take their defaults, so every preset is self-contained.

Pads first (user feedback): motion is subtle by default. Every route goes through the Motion macro
(macro.sound.7, default 50 %) as its Via, so the depth written here is the depth at the macro's
default; the route amount is twice that. Targets are generic (layers A / B, sometimes C), so a preset
works on any sound; a target whose engine is not in use simply does nothing.
Status stays "candidate" until a person has listened (PRESET_DESIGN 6)."""
import json, uuid, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
out = root / "Resources/Presets/Motion"

SINE, TRI, SAW, SQUARE, SH = 0, 1, 2, 3, 4
FREE, NOTE, TRANSPORT, ONESHOT = 0, 1, 2, 3
GLOBAL, POLY = 0, 1
RS_SH, RS_SMOOTH, RS_WALK, RS_ORGANIC = 0, 1, 2, 3
# lfoDivisionChoices indices
D_1_4, D_1_2, D_1BAR, D_2BARS, D_4BARS, D_8BARS, D_1_8, D_1_16, D_32BARS = 2, 3, 4, 5, 6, 7, 1, 0, 17

def lfo(n, rate=None, shape=SINE, sync=None, division=None, mode=TRANSPORT, scope=GLOBAL, phase=None, delay=None, fade=None, smooth=None, voicePhase=None, offset=None):
    p = {f"mod.lfo{n}.shape": shape, f"mod.lfo{n}.mode": mode, f"mod.lfo{n}.scope": scope}
    for k, v in (("rate", rate), ("sync", sync), ("division", division), ("phase", phase), ("delay", delay), ("fade", fade),
                 ("smooth", smooth), ("voicePhase", voicePhase), ("offset", offset)):
        if v is not None: p[f"mod.lfo{n}.{k}"] = v
    return p

def rnd(n, kind, rate=None, sync=None, division=None, mode=FREE, scope=GLOBAL, smooth=None, seed=None):
    p = {f"mod.random{n}.type": kind, f"mod.random{n}.mode": mode, f"mod.random{n}.scope": scope}
    for k, v in (("rate", rate), ("sync", sync), ("division", division), ("smooth", smooth), ("seed", seed)):
        if v is not None: p[f"mod.random{n}.{k}"] = v
    return p

def mseg_params(n, time, mode=NOTE, scope=GLOBAL):
    return {f"mod.mseg{n}.time": time, f"mod.mseg{n}.mode": mode, f"mod.mseg{n}.scope": scope}

# The depths below were written as "barely there"; the Space review showed that 1-2 dB changes are not
# heard without A/B, so every depth is scaled by 1.6 (still well inside pad territory: about +-1.5 dB
# level, +-1 octave of filter at most). The Motion macro scales them further (0..2x).
# Reviews (2026-11-26): at 1.6x "hard to hear" on speakers, but clearly moving on headphones; 3x was
# tried and the user chose to go back to 1.6x (pads first: the Motion macro can deepen it).
DEPTH_SCALE = 1.6
FINE_SCALE = 1.6

def route(src, dest, depth, bipolar=True, curve="linear"):
    # depth at the Motion macro's default (50 %): amount = 2 x depth through the Via
    depth *= FINE_SCALE if dest.endswith(".fine") else DEPTH_SCALE
    return {"source": src, "destination": dest, "amount": round(max(-1.0, min(1.0, 2.0 * depth)), 4), "via": "macro.sound.7",
            "polarity": "bipolar" if bipolar else "unipolar", "curve": curve, "enabled": True}

def both(src, key, depth, bipolar=True):
    return [route(src, f"layer.a.{key}", depth, bipolar), route(src, f"layer.b.{key}", depth, bipolar)]

P = []
def preset(name, desc, tags, params, routes, mod_data=None):
    P.append((name, desc, tags, params, routes, mod_data))

preset("Still", "No movement: the sound stands still (macros and XY still work).",
       {"Still": 95, "Calm": 70, "Background": 60}, {}, [])
preset("Breathe", "A slow swell of brightness and level, like breathing (about 8 s).",
       {"Breathe": 90, "Calm": 70, "Soft": 60},
       lfo(1, rate=0.12), both("lfo1", "filter.cutoff", 0.05) + both("lfo1", "level", 0.025))
preset("Drift", "Each note wanders a few cents and a little sideways, never in step.",
       {"Drift": 90, "Analog": 60, "Warm": 50},
       {**rnd(1, RS_SMOOTH, rate=0.15, scope=POLY, mode=NOTE, seed=4101), **rnd(2, RS_SMOOTH, rate=0.09, scope=POLY, mode=NOTE, seed=4102)},
       both("random1", "fine", 0.03) + both("random2", "pan", 0.06))
preset("Bloom", "Every note opens slowly over four seconds and keeps the glow.",
       {"Bloom": 90, "Evolving": 70, "Soft": 50},
       mseg_params(1, 4.0, mode=NOTE, scope=POLY), both("mseg1", "filter.cutoff", 0.12, bipolar=False) + [route("mseg1", "layer.b.fm.op2.index", 0.08, bipolar=False)],
       {"msegs": [{"index": 1, "points": [[0, 0, 0, 0], [0.75, 1, -0.4, 0], [1, 1, 0, 0]], "loop": "off", "loopStart": 0, "loopEnd": 0, "sustain": -1}]})
preset("Ocean", "Two slow waves out of phase: level, brightness and side-to-side.",
       {"Ocean": 90, "Flowing": 70, "Wide": 50},
       {**lfo(1, rate=0.07), **lfo(2, rate=0.11, shape=TRI)},
       # shallower than first written (user review 2026-11-26: "make Ocean's movement shallower")
       [route("lfo1", "layer.a.level", 0.02), route("lfo2", "layer.b.filter.cutoff", 0.04), route("lfo1", "layer.a.pan", 0.07), route("lfo2", "layer.b.pan", -0.07)])
preset("Flutter", "A light vibrato that fades in after the attack, per note.",
       {"Flutter": 90, "Vibrato": 80, "Lead": 40},
       lfo(1, rate=5.2, mode=NOTE, scope=POLY, delay=0.5, fade=1.5, voicePhase=60),
       both("lfo1", "fine", 0.06))  # +-4 ct, then +-10 ct were not heard on Warm Linen (unison detune + drift
                                     # mask it; user reviews 2026-11-26) -> about +-19 ct at the default Motion macro
# Aurora: the first version moved mostly the wavetable position and was not heard on a VA + FM sound
# (user review 2026-11-26); VA pulse width and oscillator mix now carry the colour change on VA layers.
preset("Aurora", "Slow colour changes: VA pulse width and mix, wavetable position, FM shimmer and a slight drift in width.",
       {"Aurora": 90, "Evolving": 75, "Airy": 55},
       {**lfo(1, rate=0.05, shape=TRI), **rnd(1, RS_SMOOTH, rate=0.18, seed=4201)},
       both("lfo1", "wt.position", 0.15) + [route("lfo1", "layer.c.wt.position", 0.15), route("random1", "layer.b.fm.op2.index", 0.05),
                                             route("random1", "layer.a.pan", 0.08)]
       + both("lfo1", "va.osc2.pw", 0.25) + both("random1", "va.mix", 0.1)
       # the colour above a dark pad's cutoff is filtered away (second review: still not heard): a slow
       # random brightness drift carries it
       + both("random1", "filter.cutoff", 0.06))
preset("Seasons", "A very long cycle (32 bars) that brightens and darkens the sound across a song section.",
       {"Seasons": 90, "Evolving": 80, "Slow": 70},
       lfo(1, sync=1, division=D_32BARS), both("lfo1", "filter.cutoff", 0.1) + both("lfo1", "level", 0.02))
# Stardust: level 0.03 / pan 0.1 per note averaged out across a chord and was not heard (user review
# 2026-11-26); brightness per note carries the sparkle now, with deeper level and position.
preset("Stardust", "Small random sparkles per note on the 16th grid: brightness, level and position.",
       {"Stardust": 90, "Sparkle": 75, "Rhythmic": 40},
       rnd(1, RS_SH, sync=1, division=D_1_16, scope=POLY, mode=NOTE, smooth=20, seed=4301),
       both("random1", "filter.cutoff", 0.08) + both("random1", "level", 0.05) + both("random1", "pan", 0.2)
       + [route("random1", "layer.b.fm.op2.index", 0.06)])
preset("Storm", "Restless brightness and level on a random walk: darker, more turbulent.",
       {"Storm": 90, "Dark": 60, "Tension": 60},
       {**rnd(1, RS_WALK, rate=0.8, seed=4401), **lfo(2, rate=0.31)},
       both("random1", "filter.cutoff", 0.12) + both("lfo2", "level", 0.04))
preset("Pulse", "A soft quarter-note pulse in the level, locked to the tempo.",
       {"Pulse": 90, "Rhythmic": 70, "Driving": 50},
       lfo(1, sync=1, division=D_1_4, shape=SINE),
       both("lfo1", "level", 0.025))  # 0.06 (about -4.6..+3.6 dB) "moves too much" (user review 2026-11-26)
# Ascend / Dissolve / Gravity, first versions not heard (user review 2026-11-26): with a chord per bar
# (2.4 s at 100 BPM) an 8 s / 6 s curve never got far. Shorter curves, about twice the depth.
preset("Ascend", "One rise over four seconds after each note: brighter and a little louder.",
       {"Ascend": 90, "Rise": 75, "Build": 60},
       mseg_params(1, 4.0, mode=ONESHOT, scope=POLY), both("mseg1", "filter.cutoff", 0.2, bipolar=False) + both("mseg1", "level", 0.03, bipolar=False),
       {"msegs": [{"index": 1, "points": [[0, 0, 0, 0], [1, 1, -0.3, 0]], "loop": "off", "loopStart": 0, "loopEnd": 0, "sustain": -1}]})
preset("Dissolve", "Each note darkens as it is held (about four seconds), while drifting sideways.",
       {"Dissolve": 90, "Fading": 75, "Soft": 55},
       {**mseg_params(1, 4.0, mode=NOTE, scope=POLY), **rnd(1, RS_SMOOTH, rate=0.12, seed=4501)},
       both("mseg1", "filter.cutoff", -0.14, bipolar=False) + [route("random1", "layer.a.pan", 0.15), route("random1", "layer.b.pan", -0.15)],
       {"msegs": [{"index": 1, "points": [[0, 0, 0, 0], [1, 1, -0.3, 0]], "loop": "off", "loopStart": 0, "loopEnd": 0, "sustain": -1}]})
preset("Gravity", "Notes settle downwards: a brief brightness at the start falls into weight.",
       {"Gravity": 90, "Weight": 70, "Grounded": 60},
       mseg_params(1, 1.5, mode=NOTE, scope=POLY), both("mseg1", "filter.cutoff", 0.2, bipolar=False) + both("mseg1", "level", 0.03, bipolar=False),
       {"msegs": [{"index": 1, "points": [[0, 1, 0, 0], [1, 0, -0.6, 0]], "loop": "off", "loopStart": 0, "loopEnd": 0, "sustain": -1}]})
preset("Chaos", "Organic, unpredictable movement of brightness, position and overtones (still pad-friendly).",
       {"Chaos": 90, "Organic": 75, "Experimental": 60},
       {**rnd(1, RS_ORGANIC, rate=0.5, seed=4601), **rnd(2, RS_SH, sync=1, division=D_1_8, seed=4602, smooth=30)},
       both("random1", "filter.cutoff", 0.08) + both("random1", "pan", 0.12) + [route("random1", "layer.b.fm.op2.index", 0.06)]
       + both("random2", "level", 0.025))
preset("Orbit", "Layers A and B circle each other in the stereo field (5 s).",
       {"Orbit": 90, "Wide": 70, "Swirling": 70},
       {**lfo(1, rate=0.2), **lfo(2, rate=0.2, phase=25)},
       # pan 0.22 peaked at -2.9 dBFS (over the -3 dBFS check)
       [route("lfo1", "layer.a.pan", 0.16), route("lfo2", "layer.b.pan", -0.16)] + both("lfo1", "filter.cutoff", 0.03))
preset("Tide", "An eight-step quarter-note pattern with glide on brightness and level.",
       {"Tide": 90, "Rhythmic": 65, "Flowing": 60},
       {"mod.seq2.rate": 0, "mod.seq2.length": 8, "mod.seq2.glide": 60, "mod.seq2.mode": TRANSPORT, "mod.seq2.scope": GLOBAL},
       both("seq2", "filter.cutoff", 0.08) + both("seq2", "level", 0.03),
       {"seqs": [{"index": 2, "steps": [[0.6, 1, 0], [-0.2, 1, 0], [0.9, 1, 0], [0.1, 1, 0], [0.5, 1, 0], [-0.6, 1, 0], [0.3, 1, 0], [-0.9, 1, 0]]}]})
preset("Rise", "A rising sweep every four bars, locked to the tempo.",
       {"Rise": 90, "Build": 70, "Rhythmic": 40},
       lfo(1, sync=1, division=D_4BARS, shape=SAW), both("lfo1", "filter.cutoff", 0.1))
preset("Morph", "A slow morph of the oscillator shapes: VA mix, wavetable position and FM colour.",
       {"Morph": 90, "Evolving": 80, "Character": 60},
       lfo(1, rate=0.08, shape=TRI),
       # va.mix 0.15 barely changed a VA pad's spectrum; 0.3 peaked at -2.9 dBFS -> 0.22
       both("lfo1", "va.mix", 0.22) + both("lfo1", "wt.position", 0.15) + [route("lfo1", "layer.c.wt.position", 0.15), route("lfo1", "layer.b.fm.op2.index", 0.08)])

# Phase 7-4: the 20th preset (SPEC §12 "Motion 20"; SPEC §9.2 names 19). Only the upper layer moves: each
# note's FM shine and level glint slowly and out of step, the body (layer A) stays still. Depths set so the
# difference from Still on Warm Linen is -14 dB (Breathe -12, Stardust -9): a little subtler than the others.
preset("Glimmer", "Only the shine moves: each note's upper layer glints softly and out of step; the body stays still.",
       {"Glimmer": 90, "Sparkling": 70, "Gentle": 60},
       {**rnd(1, RS_SMOOTH, rate=0.35, scope=POLY, mode=NOTE, seed=7201), **rnd(2, RS_SMOOTH, rate=0.22, scope=POLY, mode=NOTE, seed=7202)},
       [route("random1", "layer.b.fm.op2.index", 0.15), route("random2", "layer.b.level", 0.08), route("random1", "layer.b.filter.cutoff", 0.1)])

# human listening results (Warm Linen as the test sound, headphones), kept across regeneration
_R = lambda c: [{"date": "2026-11-26", "by": "user", "comment": c, "action": "status -> listened"}]
LISTENED = {n: _R("\u826f\u3044\u611f\u3058\uff08\u30d8\u30c3\u30c9\u30d5\u30a9\u30f3\u30011.6x\u3001Ocean\u306f\u6d45\u304f\u3057\u305f\u5f8c\uff09")
            for n in ("Breathe", "Drift", "Ocean")}
LISTENED["Stardust"] = _R("\u826f\u3044\u3067\u3059\uff082\u56de\u76ee\u3001\u660e\u308b\u3055\u3092\u8ffd\u52a0\uff09")
LISTENED["Storm"] = _R("\u826f\u3044\u3067\u3059")
LISTENED["Pulse"] = _R("\u826f\u3044\u3067\u3059\uff082\u56de\u76ee\u3001\u6d45\u304f\u3057\u305f\u5f8c\uff09")
for n in ("Ascend", "Dissolve", "Gravity"):
    LISTENED[n] = _R("\u826f\u3044\u611f\u3058\uff01\uff082\u56de\u76ee\u3001\u6642\u9593\u3092\u77ed\u304f\u30fb\u6df1\u304f\u3057\u305f\u5f8c\uff09")
for n in ("Chaos", "Orbit", "Morph"):
    LISTENED[n] = _R("\u554f\u984c\u306a\u3057")
for n in ("Tide", "Rise", "Seasons"):
    LISTENED[n] = _R("\u826f\u3044\u3068\u601d\u3044\u307e\u3059" + ("\uff084\u5c0f\u7bc0\u5468\u671f\u306e\u8a66\u8074\u7248\uff09" if n == "Seasons" else ""))
LISTENED["Still"] = _R("\u554f\u984c\u306a\u3057\uff08\u5168\u30d0\u30c3\u30c1\u306e\u6bd4\u8f03\u57fa\u6e96\uff09")
LISTENED["Bloom"] = _R("\u826f\u3044\u3068\u601d\u3044\u307e\u3059")
LISTENED["Flutter"] = _R("\u826f\u3044\u3068\u601d\u3044\u307e\u3059\uff083\u56de\u76ee\u3001\u7d04\u00b119 ct\uff09")
LISTENED["Aurora"] = _R("\u826f\u3044\u3068\u601d\u3044\u307e\u3059\uff083\u56de\u76ee\u3001VA PWM\u30fb\u660e\u308b\u3055\u3092\u8ffd\u52a0\uff09")
for f in out.glob("*.json"): f.unlink()
out.mkdir(parents=True, exist_ok=True)
assert len(P) == 20
for i, (name, desc, tags, params, routes, mod_data) in enumerate(P, 1):
    doc = {"schemaVersion": 1, "uuid": str(uuid.uuid5(uuid.NAMESPACE_URL, "sonoveil/motion/" + name)), "kind": "motion",
           "name": name, "author": "SONOVEIL Factory", "status": "candidate", "description": desc, "tags": tags,
           "familyId": None, "familyName": None, "variantRole": None,
           "payload": {"parameters": params, "routes": routes}}
    if mod_data: doc["payload"]["modData"] = mod_data
    if name in LISTENED:
        doc["status"] = "listened"; doc["review"] = LISTENED[name]
    json.dump(doc, open(out / f"M{i:02d} {name}.json", "w"), indent=2, ensure_ascii=False)
    print(f"M{i:02d} {name}: {len(routes)} routes")
