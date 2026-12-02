#!/usr/bin/env python3
"""Phase 7-3 loudness calibration: reads a sonoveil_render summary (bright_100, wet) and updates TRIM_DB in
scripts/make_factory_p7.py so each new sound's steady RMS lands on the factory median (-19.3 dBFS).
usage: python3 scripts/calibrate_p7_levels.py <summary.md> [generator.py]   then re-run the generator + assign_factory_macros.py
(the generator defaults to scripts/make_factory_p7.py; scripts/make_factory_p8.py has the same TRIM_DB line)"""
import pathlib, re, sys, ast
TARGET = -19.3
root = pathlib.Path(__file__).resolve().parent.parent
gen = pathlib.Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else root / "scripts/make_factory_p7.py"
src = gen.read_text()
names = re.findall(r'^\s*\(\d+, "([^"]+)",', src, re.M)
trim = ast.literal_eval(re.search(r"^TRIM_DB = (\{.*?\})$", src, re.M | re.S).group(1))
for line in open(sys.argv[1]):
    c = [x.strip() for x in line.split("|")]
    if len(c) > 6 and c[1] in names and c[2] == "bright_100" and c[3] == "wet":
        delta = TARGET - float(c[5])
        trim[c[1]] = round(trim.get(c[1], 0.0) + delta, 1)
        print(f"{c[1]}: rms {c[5]} -> trim {trim[c[1]]:+.1f} dB")
src = re.sub(r"^TRIM_DB = \{.*?\}$", "TRIM_DB = " + repr(trim), src, flags=re.M | re.S)
gen.write_text(src)
