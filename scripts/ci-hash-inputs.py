#!/usr/bin/env python3
"""Fingerprints of the prepared recordings and captures a build used (Windows build, 2026-12-07).

  python3 scripts/ci-hash-inputs.py <out file> <dir> [<dir> ...]

Writes one line per file: SHA-256, then the path relative to its directory. JSON files are hashed
as parsed data (keys sorted), so line endings or key order do not count; audio and other files
byte for byte. scripts/ci-compare-renders.py --inputs compares two platforms' lists, to tell a
difference in the plug-in from a difference in what the sample preparation produced.
"""
import hashlib
import json
import os
import sys

out, dirs = sys.argv[1], sys.argv[2:]
lines = []
for root in dirs:
    if not os.path.isdir(root):
        lines.append(f"{'-' * 64}  {os.path.basename(os.path.normpath(root))}/ (absent)")
        continue
    base = os.path.basename(os.path.normpath(root))
    for d, subdirs, files in os.walk(root):
        subdirs.sort()
        for f in sorted(files):
            if f in ("report.json",) or f.endswith(".log"):
                continue
            path = os.path.join(d, f)
            rel = base + "/" + os.path.relpath(path, root).replace(os.sep, "/")
            data = open(path, "rb").read()
            if f.endswith(".json"):
                try:
                    data = json.dumps(json.loads(data.decode("utf-8")), sort_keys=True).encode("utf-8")
                except ValueError:
                    pass
            lines.append(f"{hashlib.sha256(data).hexdigest()}  {rel}")
os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
with open(out, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines) + "\n")
print(f"{len(lines)} input files fingerprinted to {out}")
