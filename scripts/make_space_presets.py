#!/usr/bin/env python3
"""Writes the 10 factory Space presets (widths tuned 2026-11-26 so a wide sound such as Frozen Glass keeps
L/R correlation >= ~0.1: measured with sonoveil_render + SONOVEIL_RENDER_SET).
The 10 factory Space presets (SPEC §7) to Resources/Presets/Space. kind "space": only space.*
parameters (D-031); loading one never changes the sound, Motion or FX. Missing space.* ids take their
neutral defaults when loaded. Uniform band gains level-match Floating / Grounded / Cloud on a pad (rough K-weighting, 2026-11-26).
Status stays "candidate" until a person has listened (PRESET_DESIGN §6)."""
import json, uuid, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
out = root / "Resources/Presets/Space"
P = [
 ("Intimate", "Close and narrow, a little dry: the pad sits right behind the vocal.",
  {"Intimate": 90, "Near": 85, "Narrow": 70, "Verse": 60},
  {"space.width": 55, "space.depth": -90, "space.elevation": -10, "space.lowMono": 60, "space.band4.width": 90}),
 ("Wide", "Wider image with mono lows: opens the chorus without losing the centre.",
  {"Wide": 90, "Open": 75, "Chorus": 70},
  {"space.width": 130, "space.diffusion": 20, "space.lowMono": 80, "space.band1.width": 60, "space.band3.width": 120, "space.band4.width": 125}),
 ("Horizon", "Wide and a little distant, like a far landscape.",
  {"Wide": 80, "Distant": 70, "Cinematic": 60, "Open": 60},
  {"space.width": 110, "space.depth": 85, "space.elevation": 45, "space.diffusion": 30, "space.size": 100, "space.lowMono": 70}),
 ("Floating", "Lighter lows, more air and wider highs: an airy, weightless impression (not a height position).",
  {"Floating": 90, "Airy": 80, "Light": 70, "Ethereal": 55},
  {"space.elevation": 90, "space.width": 120, "space.diffusion": 35, "space.motion": 25, "space.lowMono": 60, "space.band1.gain": 2, "space.band2.gain": 2, "space.band3.gain": 2, "space.band4.gain": 2}),
 ("Grounded", "More weight, less air, steady centre.",
  {"Grounded": 90, "Warm": 65, "Full": 60, "Near": 50},
  {"space.elevation": -90, "space.width": 75, "space.lowMono": 100, "space.depth": -30, "space.band1.gain": 2.5, "space.band2.gain": 2.5, "space.band3.gain": 2.5, "space.band4.gain": 2.5}),
 ("Cloud", "Diffuse and soft-edged, slowly moving.",
  {"Dreamy": 85, "Hazy": 80, "Soft": 70, "Floating": 55},
  {"space.diffusion": 90, "space.width": 88, "space.depth": 75, "space.motion": 90, "space.size": 100, "space.elevation": 10, "space.lowMono": 60, "space.band1.gain": -1, "space.band2.gain": -1, "space.band3.gain": -1, "space.band4.gain": -1}),
 ("Deep", "Far behind the mix: darker, with early reflections and more Hall.",
  {"Deep": 90, "Distant": 85, "Dark": 55, "Background": 70},
  {"space.depth": 80, "space.size": 85, "space.width": 110, "space.elevation": -15, "space.diffusion": 30}),
 ("Surrounding", "As wide as the stereo field allows, mono-safe lows.",
  {"Wide": 95, "Open": 75, "Swirling": 50, "Cinematic": 55},
  {"space.width": 135, "space.diffusion": 45, "space.motion": 80, "space.lowMono": 100, "space.band4.width": 125}),
 ("Dreamscape", "Airy, diffuse and drifting: for bridges and intros.",
  {"Dreamy": 90, "Evolving": 70, "Airy": 70, "Bridge": 60},
  {"space.elevation": 85, "space.diffusion": 75, "space.motion": 75, "space.depth": 70, "space.size": 90, "space.width": 105, "space.lowMono": 60}),
 ("Mix Ready", "Mono lows, a little less low-mid and top: leaves room for vocal and bass.",
  {"Background": 85, "Support": 80, "Clear": 60},
  {"space.width": 90, "space.lowMono": 100, "space.xover1": 150, "space.xover2": 500, "space.xover3": 4000, "space.depth": -35, "space.band1.gain": -4, "space.band2.gain": -5, "space.band4.gain": -4}),
]
# human listening results (Frozen Glass as the test sound), kept across regeneration
_R = lambda c: [{"date": "2026-11-26", "by": "user", "comment": c, "action": "status -> listened"}]
LISTENED = {"Intimate": _R("OK（2回目、Width 55・Depth -90に強めた後）"), "Wide": _R("OK"), "Deep": _R("OK"),
            "Floating": _R("良い感じ（2回目、D-035の後）"), "Grounded": _R("良い感じ（2回目、D-035の後）"),
            "Cloud": _R("良い感じ（3回目、D-036の後）"), "Horizon": _R("良いと思います（3回目）"),
            "Surrounding": _R("良いと思います（2回目）"), "Dreamscape": _R("良いと思います（2回目）"),
            "Mix Ready": _R("良いと思います（3回目）")}
for f in out.glob("*.json"): f.unlink()
for i, (name, desc, tags, params) in enumerate(P, 1):
    doc = {"schemaVersion": 1, "uuid": str(uuid.uuid5(uuid.NAMESPACE_URL, "sonoveil/space/" + name)), "kind": "space",
           "name": name, "author": "SONOVEIL Factory", "status": "candidate", "description": desc, "tags": tags,
           "familyId": None, "familyName": None, "variantRole": None, "payload": {"parameters": params, "routes": []}}
    if name in LISTENED:
        doc["status"] = "listened"; doc["review"] = LISTENED[name]
    json.dump(doc, open(out / f"S{i:02d} {name}.json", "w"), indent=2, ensure_ascii=False)
    print(f"S{i:02d} {name}")
