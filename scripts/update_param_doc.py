#!/usr/bin/env python3
"""Regenerates the table in docs/PARAMETER_IDS.md from the registry (sonoveil_tests --dump-params).
Usage: scripts/update_param_doc.py [path to sonoveil_tests]"""
import pathlib, subprocess, sys
root = pathlib.Path(__file__).resolve().parent.parent
exe = sys.argv[1] if len(sys.argv) > 1 else str(root / "build/Debug/sonoveil_tests_artefacts/Debug/sonoveil_tests")
rows = [l for l in subprocess.run([exe, "--dump-params"], capture_output=True, text=True, check=True).stdout.splitlines() if l.startswith("| `")]
doc_path = root / "docs/PARAMETER_IDS.md"
doc = doc_path.read_text()
sep = "|---|---|---|---|---|---|---|\n"
a = doc.index(sep) + len(sep)
b = doc.index("\n\n### ", a)
doc_path.write_text(doc[:a] + "\n".join(rows) + doc[b:])
print(f"{len(rows)} parameters written to {doc_path}")
