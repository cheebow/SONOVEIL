#!/usr/bin/env python3
"""Generates the factory FX Chain templates (Resources/Presets/Chains) and FX presets (Resources/Presets/FX)
from compact specs with physical values (Phase 5-8, D-054). Slot P1..P8 are stored normalised, so the
values are converted by a small helper built from the core library (tools/fxnorm, target sonoveil_fxnorm).

usage: cmake --build build/Release --target sonoveil_fxnorm
       FXNORM=build/Release/sonoveil_fxnorm python3 tools/make_fx_presets.py [--out DIR]
Re-running overwrites the generated files; review notes live in the files' "review" lists, which this
script keeps (merged by file name).
"""
import json, os, subprocess, sys, uuid

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NS = uuid.UUID('5c0e7e11-0000-4000-8000-000000000058')

# type ids -> index in the slot type choice list (from the helper)
TYPES = {}

def load_types():
    out = subprocess.run([os.environ['FXNORM'], '--types'], capture_output=True, text=True, check=True).stdout
    for line in out.splitlines():
        index, type_id = line.split()
        TYPES[type_id] = int(index)

def norm(type_id, k, value):
    r = subprocess.run([os.environ['FXNORM']], input=f'{type_id} {k} {value}\n', capture_output=True, text=True).stdout.strip()
    if r == 'ERR': sys.exit(f'{type_id} p{k}={value}: out of range')
    return round(float(r), 6)

def slot_params(prefix, slot):
    """slot = (typeId, mix%, {k: physical}, extra) -> parameter dict"""
    type_id, mix, values = slot[0], slot[1], slot[2]
    extra = slot[3] if len(slot) > 3 else {}
    p = {f'{prefix}.type': TYPES[type_id], f'{prefix}.on': 1, f'{prefix}.mix': mix}
    for k, v in values.items(): p[f'{prefix}.p{k}'] = norm(type_id, k, v)
    for key, v in extra.items(): p[f'{prefix}.{key}'] = v
    return p

def route(source, dest, amount, via=None):
    r = {'source': source, 'destination': dest, 'amount': amount, 'polarity': 'bipolar', 'curve': 'linear', 'enabled': True}
    if via: r['via'] = via
    return r

def document(kind, name, description, tags, parameters, routes, old):
    return {
        'schemaVersion': 1,
        'uuid': str(uuid.uuid5(NS, kind + '/' + name)),
        'kind': kind, 'name': name, 'author': 'SONOVEIL Factory',
        'status': (old or {}).get('status', 'candidate'),
        'description': description, 'tags': tags,
        'familyId': None, 'familyName': None, 'variantRole': None,
        'payload': {'parameters': parameters, 'routes': routes},
        **({'review': old['review']} if old and 'review' in old else {}),
    }

# ---------------------------------------------------------------------------------------------- chains
# A chain lists its effects in processing order; it is written as Master slots 1..n (canonical place).
LFO8 = 'mod.lfo8.'
CHAINS = [
    ('C01 Bloom', 'Bloom', 'Harmonics and an octave shimmer rise slowly out of the chord.',
     {'Bloom': 90, 'Shimmer': 70, 'Airy': 60, 'Bright': 40},
     [('tex.exciter', 100, {1: 3500, 2: 18, 3: 0}),
      ('reverb.shimmer', 24, {1: 75, 2: 7, 3: 60, 4: 50, 5: 30, 6: 0, 7: 100}),
      ('spatial.imager', 100, {1: 120, 2: 1})],
     {}, [('macro.fx.1', 2, 'mix', 0.3), ('macro.fx.2', 2, 'p5', 0.4)]),
    ('C02 Dissolve', 'Dissolve', 'The chord melts into a soft, diffuse haze; changes blur into each other.',
     {'Dissolve': 90, 'Hazy': 80, 'Dreamy': 70, 'Soft': 50},
     # D-076: Spectral Blur removed (no latency). The haze now comes from a more diffuse echo and a denser,
     # longer Cloud; Texture (macro.fx.6, Spectral Blur's Time before) moves the echo's Diffusion. Out -1 dB:
     # the same loudness as before on Open Horizon (stabs, -26.2 dBFS RMS)
     [('delay.diffusion', 16, {1: 375, 2: 500, 3: 0, 4: 45, 5: 90, 6: 200, 7: 5000, 8: 25}),
      ('reverb.cloud', 22, {1: 85, 2: 8, 3: 10, 4: 42, 5: 90, 6: 0.3, 7: 100}, {'out': -1.0})],
     {}, [('macro.fx.1', 2, 'mix', 0.3), ('macro.fx.6', 1, 'p5', 0.3)]),
    ('C03 Halo', 'Halo', 'A faint detuned double, a touch of air and a quiet octave glow around the pad.',
     {'Halo': 90, 'Glassy': 60, 'Shimmer': 50, 'Wide': 50},
     [('mod.microPitch', 30, {1: 7, 2: 12, 3: 100}),
      ('tex.exciter', 100, {1: 5000, 2: 14, 3: 0}),
      ('reverb.shimmer', 18, {1: 65, 2: 5, 3: 30, 4: 60, 5: 20, 6: 0, 7: 100}),
      ('spatial.imager', 100, {1: 115, 2: 1})],
     {}, [('macro.fx.3', 1, 'p3', 0.3), ('macro.fx.2', 3, 'p5', 0.4)]),
    ('C04 Drift', 'Drift', 'Slow ensemble movement and a soft modulated echo that wander over half a minute.',
     {'Drift': 90, 'Warm': 60, 'Floating': 60, 'Analog': 40},
     [('mod.ensemble', 40, {1: 0.25, 2: 45, 3: 100}),
      ('delay.modulated', 15, {1: 420, 2: 610, 3: 0, 4: 35, 5: 0.15, 6: 50, 7: 200, 8: 4500}),
      ('reverb.hall', 22, {1: 65, 2: 4.5, 3: 25, 4: 45, 5: 50, 6: 0.37, 7: 100}),
      ('spatial.imager', 100, {1: 115, 2: 1})],
     {LFO8 + 'rate': 0.04, LFO8 + 'shape': 0, LFO8 + 'sync': 0, LFO8 + 'mode': 0, LFO8 + 'scope': 0},
     [('lfo8', 1, 'p2', 0.25), ('lfo8', 2, 'p6', 0.2), ('macro.fx.5', 1, 'p2', 0.3)]),
    ('C05 Freeze', 'Freeze', 'A long held wash under the chord; press Freeze on the reverb to hold it.',
     {'Freeze': 90, 'Ambient': 70, 'Endless': 60, 'Dark': 30},
     [('reverb.freeze', 20, {1: 80, 2: 30, 3: 45, 4: 0, 5: 100}),
      ('mod.ensemble', 25, {1: 0.3, 2: 30, 3: 100}, {'out': -1.5}),
      ('spatial.imager', 100, {1: 115, 2: 1})],
     {}, [('macro.fx.1', 1, 'mix', 0.3), ('macro.fx.4', 1, 'p2', 0.2)]),
]

def build_chains(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    for file, name, desc, tags, slots, mods, routes in CHAINS:
        params = {}
        for i, s in enumerate(slots): params.update(slot_params(f'fx.master.{i + 1}', s))
        params.update(mods)
        rs = [route(src, f'fx.master.{pos}.{key}', amt) for src, pos, key, amt in routes]
        path = os.path.join(out_dir, file + '.json')
        old = json.load(open(path)) if os.path.exists(path) else None
        json.dump(document('fxChain', name, desc, tags, params, rs, old), open(path, 'w'), indent=2, ensure_ascii=False)
        print('wrote', path)

# ---------------------------------------------------------------------------------------------- whole FX
# A whole-FX preset (kind fx) sets every bus: unset slots / sends take their defaults, so each preset lists
# Send A, Send B and Master in full. 'sends': level from every layer (%). Routes: (source, parameter, amount).
HALL = 'reverb.hall'
GATE_DEPTH, GATE_LENGTH, GATE_SMOOTH = (float(x) for x in os.environ.get('PS_GATE', '20,60,60').split(','))
IMAGER = lambda w: ('spatial.imager', 100, {1: w, 2: 1})
FX = [
    ('F01 Frozen Air', 'Frozen Air', 'Cold, clear air: an octave shimmer far behind and a glassy sheen.',
     {'Cold': 85, 'Airy': 80, 'Glassy': 70, 'Shimmer': 50},
     {'sendA': [('reverb.shimmer', 100, {1: 75, 2: 6, 3: 40, 4: 60, 5: 25, 6: 0, 7: 100})], 'sendB': [],
      'master': [('tex.exciter', 100, {1: 4500, 2: 15, 3: 0}), ('mod.ensemble', 30, {1: 0.35, 2: 40, 3: 100}), IMAGER(125)],
      'sends': {'A': 30}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.2', 'fx.sendA.1.p5', 0.4), ('macro.fx.3', 'fx.master.3.p1', 0.2)]),
    ('F02 Velvet Cloud', 'Velvet Cloud', 'Soft and warm: rounded highs, gentle chorus and a dense, dark cloud.',
     {'Warm': 85, 'Soft': 80, 'Hazy': 60, 'Dreamy': 50},
     {'sendA': [('reverb.cloud', 100, {1: 80, 2: 6, 3: 15, 4: 35, 5: 85, 6: 0.3, 7: 100})], 'sendB': [],
      'master': [('tex.tape', 100, {1: 4, 2: 9000, 3: 1.0}), ('mod.chorus', 35, {1: 0.5, 2: 40, 3: 100}), ('eq.tilt', 100, {1: -1.5, 2: 1000}), IMAGER(110)],
      'sends': {'A': 32}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.7', 'fx.master.3.p1', -0.15), ('macro.fx.5', 'fx.master.2.mix', 0.3)]),
    ('F03 Endless Sky', 'Endless Sky', 'Vast and open: a long cathedral and a diffuse echo that keep going.',
     {'Wide': 85, 'Endless': 80, 'Open': 70, 'Floating': 60},
     {'sendA': [('reverb.cathedral', 100, {1: 85, 2: 9, 3: 60, 4: 45, 5: 60, 6: 0.3, 7: 100})],
      'sendB': [('delay.diffusion', 100, {1: 500, 2: 750, 3: 10, 4: 45, 5: 80, 6: 250, 7: 5000, 8: 25})],
      'master': [('mod.ensemble', 30, {1: 0.3, 2: 40, 3: 100}), IMAGER(130)],
      'sends': {'A': 30, 'B': 14}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.8', 'fx.sendB.from*', 0.3), ('macro.fx.3', 'fx.master.2.p1', 0.2)]),
    ('F04 Neon Dream', 'Neon Dream', 'City-night gloss: bright chorus, a short plate and a ping-pong echo on the eighths.',
     {'Bright': 80, 'Retro': 70, 'Glossy': 70, 'Wide': 50},
     {'sendA': [('reverb.plate', 100, {1: 55, 2: 2.5, 3: 15, 4: 65, 5: 60, 6: 0.4, 7: 100})],
      'sendB': [('delay.pingPong', 100, {1: 375, 2: 500, 3: 7, 4: 30, 5: 300, 6: 6000, 7: 0.5, 8: 10})],
      'master': [('mod.chorus', 45, {1: 0.6, 2: 55, 3: 100}), ('tex.exciter', 100, {1: 3000, 2: 18, 3: 0}), IMAGER(120)],
      'sends': {'A': 25, 'B': 14}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.8', 'fx.sendB.from*', 0.3), ('macro.fx.5', 'fx.master.1.mix', 0.3)]),
    ('F05 Old Memories', 'Old Memories', 'A worn tape: soft wobble, faint hiss, a warm tape echo and a small dark room.',
     {'Nostalgic': 85, 'Lo-Fi': 80, 'Warm': 60, 'Vintage': 60},
     {'sendA': [('reverb.room', 100, {1: 45, 2: 1.4, 3: 10, 4: 35, 5: 50, 6: 0.3, 7: 100})],
      'sendB': [('delay.tape', 100, {1: 420, 2: 560, 3: 0, 4: 35, 5: 3000, 6: 35, 7: 20, 8: 30})],
      'master': [('tex.lofi', 100, {1: 7000, 2: 25, 3: 6, 4: 4}), ('tex.tape', 100, {1: 5, 2: 8000, 3: 1.5}), IMAGER(95)],
      'sends': {'A': 22, 'B': 12}},
     [('macro.fx.6', 'fx.master.1.p2', 0.3), ('macro.fx.8', 'fx.sendB.from*', 0.3), ('macro.fx.1', 'fx.sendA.from*', 0.3)]),
    ('F06 Ocean Floor', 'Ocean Floor', 'Deep and dark: the highs fall away into a long, low reverb far below.',
     {'Dark': 85, 'Deep': 80, 'Calm': 60, 'Underwater': 50},
     {'sendA': [('reverb.dark', 100, {1: 75, 2: 7, 3: 30, 4: 25, 5: 60, 6: 0.2, 7: 120})], 'sendB': [],
      'master': [('eq.tilt', 100, {1: -3, 2: 800}), ('mod.ensemble', 30, {1: 0.15, 2: 45, 3: 100}), ('spatial.depth', 100, {1: 45, 2: 60, 3: 70, 4: 40}), ('spatial.bassMono', 100, {1: 150, 2: 0})],
      'sends': {'A': 36}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.4', 'fx.master.3.p1', 0.25), ('macro.fx.7', 'fx.master.1.p1', -0.15)]),
    ('F07 Crystal Garden', 'Crystal Garden', 'Sparkling: bright edges, a light shimmer and scattered echoes left and right.',
     {'Sparkle': 85, 'Glassy': 75, 'Bright': 70, 'Shimmer': 60},
     {'sendA': [('reverb.shimmer', 100, {1: 60, 2: 4.5, 3: 25, 4: 70, 5: 35, 6: 0, 7: 100})],
      'sendB': [('delay.multiTap', 100, {1: 250, 2: 60, 3: -70, 4: 500, 5: 45, 6: 70, 7: 25, 8: 7000})],
      'master': [('tex.exciter', 100, {1: 6000, 2: 22, 3: 0}), ('mod.chorus', 25, {1: 0.7, 2: 35, 3: 100}), IMAGER(125)],
      'sends': {'A': 24, 'B': 12}},
     [('macro.fx.2', 'fx.sendA.1.p5', 0.4), ('macro.fx.8', 'fx.sendB.from*', 0.3), ('macro.fx.1', 'fx.sendA.from*', 0.3)]),
    ('F08 Silent Prayer', 'Silent Prayer', 'Still and reverent: a quiet stone space a little away, no movement.',
     {'Calm': 85, 'Sacred': 75, 'Still': 70, 'Intimate': 40},
     {'sendA': [('reverb.cathedral', 100, {1: 75, 2: 6, 3: 35, 4: 40, 5: 70, 6: 0.1, 7: 30})], 'sendB': [],
      'master': [('eq.tilt', 100, {1: -1, 2: 1200}), ('spatial.depth', 100, {1: 30, 2: 55, 3: 60, 4: 45}), IMAGER(105)],
      'sends': {'A': 30}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.4', 'fx.master.2.p1', 0.25), ('macro.fx.3', 'fx.master.3.p1', 0.15)]),
    ('F09 Pulsing Stars', 'Pulsing Stars', 'A soft sixteenth pulse in the pad, a plate and eighth-note echoes twinkling around it.',
     {'Rhythmic': 85, 'Pulse': 80, 'Bright': 50, 'Twinkle': 50},
     # an even ripple on every 1/16 (all steps open, short gaps, heavy smoothing): the default gate pattern's
     # rests pumped like a sidechained bass (user review 2026-11-27)
     {'sendA': [('reverb.plate', 100, {1: 55, 2: 2.8, 3: 15, 4: 60, 5: 60, 6: 0.4, 7: 100})],
      'sendB': [('delay.pingPong', 100, {1: 375, 2: 500, 3: 6, 4: 35, 5: 300, 6: 6000, 7: 0.5, 8: 10})],
      'master': [('dyn.tranceGate', 100, {1: 2, 2: 16, 3: GATE_DEPTH, 4: GATE_LENGTH, 5: GATE_SMOOTH}), ('mod.chorus', 30, {1: 0.6, 2: 45, 3: 100}), IMAGER(120)],
      'sends': {'A': 22, 'B': 14}, 'patterns': {'master.1': [1.0]}},
     [('macro.fx.5', 'fx.master.1.p3', 0.3), ('macro.fx.8', 'fx.sendB.from*', 0.3), ('macro.fx.1', 'fx.sendA.from*', 0.3)]),
    ('F10 Behind the Vocal', 'Behind the Vocal', 'Mix-ready: leaves room around 2.5 kHz in the centre, mono lows, a modest hall.',
     {'Mix Ready': 90, 'Background': 85, 'Clean': 60, 'Supportive': 60},
     {'sendA': [(HALL, 100, {1: 60, 2: 3.5, 3: 25, 4: 45, 5: 50, 6: 0.3, 7: 100})], 'sendB': [],
      'master': [('eq.vocalSpace', 100, {1: -5, 2: 2500, 3: 1.5, 4: 1}), ('eq.midSide', 100, {1: 200, 2: 0, 3: 0, 4: 5000, 5: -1.5, 6: 1, 7: 10, 8: 0}),
                 ('spatial.bassMono', 100, {1: 150, 2: 0}), IMAGER(110)],
      'sends': {'A': 25}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.3', 'fx.master.4.p1', 0.2), ('macro.fx.4', 'fx.master.1.p1', -0.25)]),
    # ---- Phase 7-4: ten more, practical spaces that the first ten do not cover (candidates until heard)
    ('F11 Morning Light', 'Morning Light', 'Fresh and clear: a short bright plate, a faint echo and a little air on top.',
     {'Bright': 80, 'Fresh': 80, 'Airy': 60, 'Clear': 50},
     {'sendA': [('reverb.plate', 100, {1: 45, 2: 2.2, 3: 10, 4: 70, 5: 60, 6: 0.4, 7: 100})],
      'sendB': [('delay.stereo', 100, {1: 375, 2: 500, 3: 0, 4: 20, 5: 300, 6: 6000, 7: 0.5, 8: 10})],
      'master': [('tex.exciter', 100, {1: 5000, 2: 12, 3: 0}), IMAGER(120)],
      'sends': {'A': 24, 'B': 8}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.8', 'fx.sendB.from*', 0.3), ('macro.fx.3', 'fx.master.2.p1', 0.2)]),
    ('F12 Soft Focus', 'Soft Focus', 'Gently out of focus: softened highs, a slow dimension and a diffuse wash.',
     {'Soft': 85, 'Hazy': 75, 'Dreamy': 60, 'Smooth': 50},
     {'sendA': [(HALL, 100, {1: 70, 2: 5, 3: 30, 4: 35, 5: 80, 6: 0.3, 7: 120})],
      'sendB': [('delay.diffusion', 100, {1: 300, 2: 450, 3: 0, 4: 30, 5: 85, 6: 200, 7: 4000, 8: 30})],
      'master': [('eq.tilt', 100, {1: -2, 2: 1500}), ('mod.dimension', 50, {1: 3, 2: 80}), ('spatial.imager', 100, {1: 110, 2: 1}, {'out': -2.0})],  # dimension at 50 % adds ~2 dB
      'sends': {'A': 30, 'B': 15}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.7', 'fx.master.1.p1', -0.15), ('macro.fx.5', 'fx.master.2.mix', 0.3)]),
    ('F13 Small Room', 'Small Room', 'Close and intimate: a short room just around the sound, slightly narrower.',
     {'Intimate': 85, 'Near': 80, 'Dry': 60, 'Verse': 50},
     {'sendA': [('reverb.room', 100, {1: 35, 2: 0.9, 3: 5, 4: 50, 5: 60, 6: 0.3, 7: 60})], 'sendB': [],
      'master': [('spatial.depth', 100, {1: -30, 2: 30, 3: 50, 4: 40}), IMAGER(95)],
      'sends': {'A': 18}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.4', 'fx.master.1.p1', 0.25), ('macro.fx.3', 'fx.master.2.p1', 0.2)]),
    ('F14 Golden Hour', 'Golden Hour', 'Warm glow: a soft tube colour, gentle ensemble and a wooden chamber.',
     {'Warm': 85, 'Glowing': 75, 'Soft': 55, 'Analog': 50},
     {'sendA': [('reverb.chamber', 100, {1: 55, 2: 2.5, 3: 15, 4: 40, 5: 65, 6: 0.3, 7: 100})], 'sendB': [],
      'master': [('tex.tube', 100, {1: 5, 2: 15, 3: 10000}), ('mod.ensemble', 35, {1: 0.4, 2: 50, 3: 100}), ('eq.tilt', 100, {1: -1, 2: 1000}), IMAGER(110)],
      'sends': {'A': 24}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.7', 'fx.master.3.p1', -0.15), ('macro.fx.5', 'fx.master.2.mix', 0.3)]),
    ('F15 Distant Hills', 'Distant Hills', 'Far away and calm: the pad steps back behind a long, soft hall; lows stay centred.',
     {'Distant': 85, 'Deep': 75, 'Calm': 65, 'Floating': 50},
     {'sendA': [(HALL, 100, {1: 85, 2: 6.5, 3: 50, 4: 40, 5: 70, 6: 0.25, 7: 100})], 'sendB': [],
      'master': [('spatial.depth', 100, {1: 60, 2: 70, 3: 70, 4: 60}), ('spatial.bassMono', 100, {1: 150, 2: 0}), ('spatial.imager', 100, {1: 115, 2: 1}, {'out': 1.5})],  # the far distance costs ~3 dB
      'sends': {'A': 32}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.4', 'fx.master.1.p1', 0.25), ('macro.fx.3', 'fx.master.3.p1', 0.2)]),
    ('F16 Glass Hall', 'Glass Hall', 'Cold and clear: a bright, long plate, a faint detuned double and a fine sheen.',
     {'Glassy': 85, 'Clear': 75, 'Cold': 65, 'Bright': 50},
     {'sendA': [('reverb.plate', 100, {1: 70, 2: 4, 3: 20, 4: 80, 5: 70, 6: 0.3, 7: 80})], 'sendB': [],
      'master': [('mod.microPitch', 25, {1: 8, 2: 10, 3: 100}), ('tex.exciter', 100, {1: 7000, 2: 10, 3: 0}), IMAGER(125)],
      'sends': {'A': 26}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.3', 'fx.master.3.p1', 0.2), ('macro.fx.5', 'fx.master.1.mix', 0.3)]),
    ('F17 Slow Swirl', 'Slow Swirl', 'A very slow phaser and a slight drift from side to side, inside a medium hall.',
     {'Swirling': 85, 'Evolving': 70, 'Dreamy': 60, 'Wide': 45},
     {'sendA': [(HALL, 100, {1: 65, 2: 4.5, 3: 25, 4: 45, 5: 60, 6: 0.3, 7: 100})], 'sendB': [],
      'master': [('mod.phaser', 30, {1: 0.06, 2: 0, 3: 60, 4: 30, 5: 1, 6: 900, 7: 120}), ('mod.autoPan', 100, {1: 0.08, 2: 0, 3: 15, 4: 0}), IMAGER(115)],
      'sends': {'A': 26}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.5', 'fx.master.1.mix', 0.3), ('macro.fx.3', 'fx.master.3.p1', 0.2)]),
    ('F18 Echo Valley', 'Echo Valley', 'Open and wide: a dotted-eighth ping-pong echo floating over a hall.',
     {'Echo': 85, 'Open': 70, 'Wide': 60, 'Chorus': 45},
     {'sendA': [(HALL, 100, {1: 70, 2: 4, 3: 20, 4: 50, 5: 60, 6: 0.3, 7: 100})],
      'sendB': [('delay.pingPong', 100, {1: 375, 2: 500, 3: 7, 4: 30, 5: 300, 6: 5000, 7: 0.4, 8: 15})],
      'master': [IMAGER(120)],
      'sends': {'A': 24, 'B': 16}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.8', 'fx.sendB.from*', 0.3), ('macro.fx.3', 'fx.master.1.p1', 0.2)]),
    ('F19 Wide Chorus', 'Wide Chorus', 'For the chorus: a rich dimension spread and extra width, with the lows kept mono.',
     {'Wide': 85, 'Chorus': 80, 'Bright': 55, 'Open': 55},
     {'sendA': [(HALL, 100, {1: 60, 2: 3.5, 3: 20, 4: 55, 5: 60, 6: 0.35, 7: 100})], 'sendB': [],
      'master': [('mod.dimension', 70, {1: 3, 2: 100}), ('spatial.decorrelator', 100, {1: 30, 2: 300, 3: 0}), ('spatial.bassMono', 100, {1: 150, 2: 0}), IMAGER(125)],
      'sends': {'A': 22}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.3', 'fx.master.4.p1', 0.2), ('macro.fx.5', 'fx.master.1.mix', 0.3)]),
    ('F20 Cinematic Air', 'Cinematic Air', 'Large and airy: a long cathedral with a faint octave shimmer behind it.',
     {'Cinematic': 85, 'Airy': 70, 'Floating': 60, 'Ethereal': 55},
     {'sendA': [('reverb.cathedral', 100, {1: 80, 2: 7, 3: 45, 4: 55, 5: 70, 6: 0.25, 7: 100})],
      'sendB': [('reverb.shimmer', 100, {1: 70, 2: 5, 3: 30, 4: 55, 5: 15, 6: 0, 7: 100})],
      'master': [('eq.tilt', 100, {1: 1, 2: 2000}), IMAGER(130)],
      'sends': {'A': 26, 'B': 10}},
     [('macro.fx.1', 'fx.sendA.from*', 0.3), ('macro.fx.2', 'fx.sendB.1.p5', 0.4), ('macro.fx.3', 'fx.master.2.p1', 0.2)]),
]

def build_fx(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    for file, name, desc, tags, buses, routes in FX:
        params = {}
        for bus, count in (('sendA', 4), ('sendB', 4), ('master', 8)):
            slots = buses[bus]
            for i in range(count):
                if i < len(slots): params.update(slot_params(f'fx.{bus}.{i + 1}', slots[i]))
                else: params[f'fx.{bus}.{i + 1}.type'] = 0
        for send in ('A', 'B'):
            for layer in 'ABCD': params[f'fx.send{send}.from{layer}'] = buses['sends'].get(send, 0)
        rs = []
        for src, dest, amt in routes:
            for d in ([dest.replace('*', l) for l in 'ABCD'] if dest.endswith('*') else [dest]): rs.append(route(src, d, amt))
        path = os.path.join(out_dir, file + '.json')
        old = json.load(open(path)) if os.path.exists(path) else None
        doc = document('fx', name, desc, tags, params, rs, old)
        if buses.get('patterns'):  # Trance Gate / Volume Shaper steps (FxData, D-051); a shorter list repeats
            doc['payload']['fxData'] = {'slots': [{'slot': k, 'steps': v} for k, v in buses['patterns'].items()]}
        json.dump(doc, open(path, 'w'), indent=2, ensure_ascii=False)
        print('wrote', path)

if __name__ == '__main__':
    load_types()
    out = sys.argv[sys.argv.index('--out') + 1] if '--out' in sys.argv else os.path.join(ROOT, 'Resources/Presets')
    build_chains(os.path.join(out, 'Chains'))
    build_fx(os.path.join(out, 'FX'))
