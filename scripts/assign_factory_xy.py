#!/usr/bin/env python3
"""Adds the standard XY pad assignments to every factory Full Sound (D-073).
  XY 1 (the sound)  X Brightness: the targets of the Brightness macro (every layer's cutoff)
                    Y Blend: the first enabled layer's level down, the other layers' level up
                      (a sound with one layer: the targets of the Character macro, named Character)
  XY 2 (the space)  X Width: the targets of the Width FX macro (Imager width) + the Space Designer's width
                    Y Distance: the targets of the Space FX macro (reverb sends) up, the reverb tone
                      darker (the Depth FX macro's tone target), the Space Designer's depth (near /
                      far: damping, early reflections, hall scale). Not the pre-delay: moving a delay
                      time bends the pitch of the reverb while the pad moves (user, 2026-11-30)
All routes are bipolar around the pads' 50 % default, so the sound at the centre is unchanged.
Targets are copied from the file's own macro routes (no fixed FX ids). Routes written by a previous
run (sources xy.*) are replaced; everything else is kept. Run this again after make_factory_p*.py."""
import json, glob, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
defaults = {"a": 1, "b": 0, "c": 0, "d": 0}  # layer enabled by default
BLEND = 0.12
# XY 2 moves further than the FX macros (Width 0.25, Space 0.3): at the macros' amounts the pad was not
# heard in a dry sound (Drifting Oscillators, user and measurement 2026-11-30)
WIDTH = 0.4
SEND = 0.5
# the Space Designer's own width / depth on top (measured: the pad was still faint without them, user 2026-11-30).
# These are not fx.* routes: they stay when an FX preset replaces the FX assignments.
SPACE_WIDTH = 0.4
SPACE_DEPTH = 0.5

def route(src, dest, amount):
    return {"source": src, "destination": dest, "amount": round(amount, 3), "polarity": "bipolar", "curve": "linear"}

def targets(routes, source, sign=0):
    seen = []
    for r in routes:
        if r["source"] == source and r["destination"] not in seen and (sign == 0 or r["amount"] * sign > 0):
            seen.append(r["destination"])
    return seen

for f in sorted(glob.glob(str(root / "Resources/Presets/Factory/*.json"))):
    d = json.load(open(f))
    if d.get("kind", "fullSound") != "fullSound":
        continue
    pl = d["payload"]
    p = pl["parameters"]
    keep = [r for r in pl.get("routes", []) if not r["source"].startswith("xy.")]
    layers = [s for s in "abcd" if p.get(f"layer.{s}.enabled", defaults[s]) >= 0.5]
    R = [route("xy.1.x", t, 0.25) for t in targets(keep, "macro.sound.1")]
    if len(layers) >= 2:
        y_name = "Blend"
        R.append(route("xy.1.y", f"layer.{layers[0]}.level", -BLEND))
        R += [route("xy.1.y", f"layer.{s}.level", BLEND) for s in layers[1:]]
    else:
        y_name = "Character"
        R += [route("xy.1.y", r["destination"], r["amount"]) for r in keep if r["source"] == "macro.sound.4"]
    R += [route("xy.2.x", t, WIDTH) for t in targets(keep, "macro.fx.3")]
    R.append(route("xy.2.x", "space.width", SPACE_WIDTH))
    R += [route("xy.2.y", t, SEND) for t in targets(keep, "macro.fx.1")]
    R.append(route("xy.2.y", "space.depth", SPACE_DEPTH))
    R += [route("xy.2.y", t, -0.2) for t in targets(keep, "macro.fx.4", sign=-1)]
    missing = [a for a in ("xy.1.x", "xy.1.y", "xy.2.x", "xy.2.y") if not any(r["source"] == a for r in R)]
    if missing:
        raise SystemExit(f"{pathlib.Path(f).name}: no targets for {missing}")
    pl["routes"] = keep + R
    pl["xyNames"] = ["Brightness", y_name, "Width", "Distance"]
    json.dump(d, open(f, "w"), indent=2, ensure_ascii=False)
    print(f"{pathlib.Path(f).name}: {len(R)} XY routes ({y_name}), {len(keep)} other")
