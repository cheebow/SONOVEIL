"""Phase 4A FX helpers for the preset scripts (mirrors Source/Core/FxMigration.cpp and Core/FxTypes.cpp).

The family / macro scripts were written against the Phase 1 prototype FX ids (proto.*). They keep that
vocabulary: `to_proto(params)` reads the prototype-equivalent values out of a Phase 4A preset and
`migrate(params, routes)` writes them back as FX slots (Send A 1 = Hall, Master 1 = Ensemble,
Master 2 = Stereo Imager), exactly like the plug-in does for old states (D-038)."""
import math

# type indices (Core/FxTypes.h, append-only)
OFF, HALL, ENSEMBLE, IMAGER = 0, 1, 7, 12

def _norm(v, lo, hi, centre=None):
    x = (min(max(v, lo), hi) - lo) / (hi - lo)
    if centre is None: return x
    skew = math.log(0.5) / math.log((centre - lo) / (hi - lo))
    return x ** skew

def _phys(n, lo, hi, centre=None):
    n = min(max(n, 0.0), 1.0)
    if centre is None: return lo + (hi - lo) * n
    skew = math.log(0.5) / math.log((centre - lo) / (hi - lo))
    return lo + (hi - lo) * n ** (1.0 / skew)

# (lo, hi, centre) of the parameters used by the migration
HALL_P = [(0, 100, None), (0.5, 15, 3.0), (0, 200, None), (0, 100, None), (0, 100, None), (0.05, 2.0, 0.37), (0, 200, None)]
HALL_DEF = [60, 4, 20, 50, 50, 0.37, 100]
ENS_P = [(0.05, 2.0, 0.4), (0, 100, None), (0, 100, None)]
IMG_P = [(0, 200, None), (0, 1, None)]

SEND_A1, MASTER1, MASTER2 = "fx.sendA.1", "fx.master.1", "fx.master.2"
def send_id(layer): return f"fx.sendA.from{layer.upper()}"
LAYER_DEFAULT_ON = {"a": 1, "b": 1, "c": 0, "d": 0}

def round6(x): return round(x, 6)

PROTO_DEF = {"proto.hall.size": 60, "proto.hall.decay": 4, "proto.hall.predelay": 20, "proto.hall.tone": 50, "proto.hall.mix": 0,
             "proto.ensemble.mix": 0, "proto.ensemble.rate": 0.4, "proto.ensemble.depth": 50, "proto.imager.width": 100, "proto.imager.monoBass": 0}

def to_proto(p):
    """Prototype-equivalent values of a Phase 4A preset, sparse like the original files (values at the
    prototype default are left out, so the variant rules see the same defaults as before)."""
    out = {}
    hp = [p.get(f"{SEND_A1}.p{k+1}", _norm(HALL_DEF[k], *HALL_P[k])) for k in range(4)]
    out["proto.hall.size"], out["proto.hall.decay"], out["proto.hall.predelay"], out["proto.hall.tone"] = \
        [round(_phys(hp[k], *HALL_P[k]), 3) for k in range(4)]
    out["proto.hall.mix"] = p.get(send_id("a"), 0)
    if p.get(f"{MASTER1}.type", OFF) == ENSEMBLE:
        out["proto.ensemble.mix"] = p.get(f"{MASTER1}.mix", 100)
        out["proto.ensemble.rate"] = round(_phys(p.get(f"{MASTER1}.p1", 0.5), *ENS_P[0]), 4)
        out["proto.ensemble.depth"] = round(_phys(p.get(f"{MASTER1}.p2", 0.5), *ENS_P[1]), 3)
    if p.get(f"{MASTER2}.type", OFF) == IMAGER:
        out["proto.imager.width"] = round(_phys(p.get(f"{MASTER2}.p1", 0.5), *IMG_P[0]), 3)
        out["proto.imager.monoBass"] = 1 if p.get(f"{MASTER2}.p2", 0) >= 0.5 else 0
    return {k: v for k, v in out.items() if abs(v - PROTO_DEF[k]) > 1e-3}

def strip_fx(p):
    """Removes the slots / sends the migration writes (other FX slots are kept)."""
    pre = (SEND_A1 + ".", MASTER1 + ".", MASTER2 + ".", "fx.sendA.from", "proto.")
    for k in [k for k in p if k.startswith(pre)]: del p[k]

def migrate(p, routes):
    """In place: proto.* values / route destinations -> Phase 4A FX (see Core/FxMigration.cpp)."""
    # like the plug-in: slots only when prototype values are present (Init stays "all defaults")
    any_entry = any(k.startswith("proto.") for k in p)
    g = lambda k, d: p.get(k, d)
    on = {l: g(f"layer.{l}.enabled", LAYER_DEFAULT_ON[l]) >= 0.5 for l in "abcd"}
    routed = lambda prefix: any(r["destination"].startswith(prefix) for r in routes)
    if any_entry:
        ens_mix, ens_rate, ens_depth = g("proto.ensemble.mix", 0), g("proto.ensemble.rate", 0.4), g("proto.ensemble.depth", 50)
        hall = [g("proto.hall.size", 60), g("proto.hall.decay", 4), g("proto.hall.predelay", 20), g("proto.hall.tone", 50)]
        hall_mix = g("proto.hall.mix", 0)
        width, mono = g("proto.imager.width", 100), g("proto.imager.monoBass", 0)
        for k in [k for k in p if k.startswith("proto.")]: del p[k]
        def slot(base, t, mix, vals, ranges, defaults):
            p[f"{base}.type"] = t; p[f"{base}.on"] = 1; p[f"{base}.mix"] = mix
            for k in range(len(ranges)):
                v = vals[k] if k < len(vals) else defaults[k]
                p[f"{base}.p{k+1}"] = round6(_norm(v, *ranges[k]))
        slot(SEND_A1, HALL, 100, hall, HALL_P, HALL_DEF)
        for l in "abcd": p[send_id(l)] = hall_mix
        if ens_mix > 0 or routed("proto.ensemble.") or routed(MASTER1 + "."): slot(MASTER1, ENSEMBLE, ens_mix, [ens_rate, ens_depth, 100], ENS_P, [0.4, 50, 100])
        if abs(width - 100) > 1e-6 or mono >= 0.5 or routed("proto.imager.") or routed(MASTER2 + "."):
            slot(MASTER2, IMAGER, 100, [width, 1 if mono >= 0.5 else 0], IMG_P, [100, 0])
    dest = {"proto.ensemble.mix": [f"{MASTER1}.mix"], "proto.ensemble.rate": [f"{MASTER1}.p1"], "proto.ensemble.depth": [f"{MASTER1}.p2"],
            "proto.hall.mix": [send_id(l) for l in "abcd" if on[l]], "proto.hall.size": [f"{SEND_A1}.p1"],
            "proto.hall.decay": [f"{SEND_A1}.p2"], "proto.hall.predelay": [f"{SEND_A1}.p3"], "proto.hall.tone": [f"{SEND_A1}.p4"],
            "proto.imager.width": [f"{MASTER2}.p1"]}
    out = []
    for r in routes:
        if not r["destination"].startswith("proto."): out.append(r); continue
        for d in dest.get(r["destination"], []): out.append(dict(r, destination=d))
    routes[:] = out
