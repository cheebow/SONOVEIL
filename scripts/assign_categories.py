#!/usr/bin/env python3
"""Main category (PRESET_DESIGN §5, Search.h soundCategories) of the factory sounds 01-20, which are not
written by a generator script. Sounds 21-40 / 41-60 get theirs from make_factory_p7.py / make_factory_p8.py.
Init has no category. usage: python3 scripts/assign_categories.py"""
import json, glob, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
CATEGORY = {
    "Frozen Glass": "sparkle", "Warm Linen": "warm", "Morning Dew": "sparkle", "Distant Memory": "lyrical", "Paper Moon": "airy",
    "Open Horizon": "analog", "Starlit Arp": "rhythm", "Golden Dust": "warm", "Velvet Stars": "sparkle", "Silent Snow": "airy",
    "Raindrop Steps": "rhythm", "Pulse Garden": "rhythm", "Fading Aurora": "motion", "Glass Chords": "rhythm", "Quiet Bloom": "motion",
    "Blue Veil": "special", "Tide Sequence": "rhythm", "First Light": "sparkle", "Music Box Dream": "rhythm", "Heartbeat Glow": "rhythm",
}
for f in sorted(glob.glob(str(root / "Resources/Presets/Factory/*.json"))):
    d = json.load(open(f))
    if d["name"] not in CATEGORY: continue
    out = {}
    for k, v in d.items():  # keep the key order, "category" after "description"
        if k == "category": continue
        out[k] = v
        if k == "description": out["category"] = CATEGORY[d["name"]]
    json.dump(out, open(f, "w"), indent=2, ensure_ascii=False)
    print(f"{pathlib.Path(f).name}: {CATEGORY[d['name']]}")
