#!/usr/bin/env python3
"""Adds the standard macro assignments (PRESET_DESIGN §4) to every factory preset.
Macros are bipolar around their 50 % default, so the factory sound at default macro values is
unchanged. Routes written by a previous run (sources macro.*) are replaced; other routes are kept.
Motion (macro.sound.7) scales the existing modulator routes (LFO, MSEG, Random, Step) through `via`
(amount doubled so the depth at 50 % equals the original depth)."""
import json, glob, pathlib, re, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import fxmap
root = pathlib.Path(__file__).resolve().parent.parent
defaults = {"a": (1, 0), "b": (0, 1), "c": (0, 2), "d": (0, 3)}  # enabled, engine defaults per slot

def route(src, dest, amount, curve="linear", via=None):
    r = {"source": src, "destination": dest, "amount": round(amount, 3), "polarity": "bipolar", "curve": curve}
    if via: r["via"] = via
    return r

for f in sorted(glob.glob(str(root / "Resources/Presets/Factory/*.json"))):
    d = json.load(open(f))
    p = d["payload"]["parameters"]
    old = d["payload"].get("routes", [])
    keep = [r for r in old if not r["source"].startswith("macro.")]
    layers = []
    for s in "abcd":
        en, eng = defaults[s]
        if p.get(f"layer.{s}.enabled", en) >= 0.5:
            layers.append((s, int(p.get(f"layer.{s}.engine", eng))))
    if not layers:
        continue
    # the routes below target the prototype FX ids; fxmap.migrate() retargets them (D-038)
    proto = fxmap.to_proto(p); fxmap.strip_fx(p); p.update(proto)
    rhythm = [s for s, _ in layers if p.get(f"layer.{s}.arp.enabled", 0) >= 0.5 or p.get(f"layer.{s}.gate.enabled", 0) >= 0.5]
    pads = [(s, e) for s, e in layers if s not in rhythm]
    fm = [s for s, e in layers if e == 1]
    R = []
    for s, e in layers:
        R.append(route("macro.sound.1", f"layer.{s}.filter.cutoff", 0.25))           # Brightness
        R.append(route("macro.sound.2", f"layer.{s}.amp.attack", 0.25))              # Attack
        R.append(route("macro.sound.3", f"layer.{s}.amp.release", 0.25))             # Release
    for s, e in pads:                                                                 # Character
        if e == 0: R.append(route("macro.sound.4", f"layer.{s}.va.detune", 0.3))
        elif e == 1: R.append(route("macro.sound.4", f"layer.{s}.fm.op2.index", 0.15))
        elif e == 2: R.append(route("macro.sound.4", f"layer.{s}.wt.position", 0.3))
        elif e == 4: R.append(route("macro.sound.4", f"layer.{s}.add.tilt", 0.25))
        elif e == 3: R.append(route("macro.sound.4", f"layer.{s}.noise.color", 0.3))
    # Presence: background <-> foreground (PRESET_DESIGN §4): level, attack, FM overtones, hall
    for s, e in pads:
        R.append(route("macro.sound.5", f"layer.{s}.level", 0.08))
        R.append(route("macro.sound.5", f"layer.{s}.amp.attack", -0.12))
    for s in fm:
        R.append(route("macro.sound.5", f"layer.{s}.fm.op2.index", 0.08))
    R.append(route("macro.sound.5", "proto.hall.mix", -0.12))
    # Sparkle: the instrument's own shine, independent of the reverb (FX bypass-safe)
    if fm:
        for s in fm:
            R.append(route("macro.sound.6", f"layer.{s}.level", 0.12))
            R.append(route("macro.sound.6", f"layer.{s}.fm.op2.index", 0.15))
    else:
        s = layers[0][0]
        R.append(route("macro.sound.6", f"layer.{s}.filter.cutoff", 0.12))
    # Motion: depth of the existing motion (LFO / sequencer routes via the macro, rhythm layers' level)
    new_keep = []
    for r in keep:
        if re.fullmatch(r"(lfo|mseg|random|seq)\d", r["source"]) and not r.get("via"):
            r = dict(r, via="macro.sound.7", amount=max(-1.0, min(1.0, r["amount"] * 2.0)))
        new_keep.append(r)
    keep = new_keep
    for s in rhythm:
        R.append(route("macro.sound.7", f"layer.{s}.level", 0.12))
    # Air: hall and width
    R.append(route("macro.sound.8", "proto.hall.mix", 0.25))
    R.append(route("macro.sound.8", "proto.imager.width", 0.15))
    # FX macros (Space, Width, Movement, Depth) on the migrated prototype chain (Hall, Imager, Ensemble)
    R.append(route("macro.fx.1", "proto.hall.mix", 0.3))
    R.append(route("macro.fx.3", "proto.imager.width", 0.25))
    R.append(route("macro.fx.5", "proto.ensemble.mix", 0.3))
    # Depth: a longer, darker hall. Not the pre-delay: moving a delay time bends the reverb's pitch (user, 2026-11-30, D-073)
    R.append(route("macro.fx.4", "proto.hall.decay", 0.15))
    R.append(route("macro.fx.4", "proto.hall.tone", -0.2))
    routes = keep + R
    fxmap.migrate(p, routes)
    d["payload"]["routes"] = routes
    json.dump(d, open(f, "w"), indent=2, ensure_ascii=False)
    print(f"{pathlib.Path(f).name}: {len(R)} macro routes, {len(keep)} other")
