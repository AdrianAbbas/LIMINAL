#!/usr/bin/env python3
"""Checks that built VST3 bundles carry the committed class IDs (packaging/vst3-class-ids.json).

The IDs are read from each bundle's Contents/Resources/moduleinfo.json (written by JUCE's VST3
manifest helper on every platform; it is JSON5 with trailing commas, so it is read loosely). The
same file is checked on macOS, Windows and Linux, so the three builds are known to be one plug-in
to a host: a song saved on one platform finds the plug-in on the other.
Usage: python3 scripts/ci-check-vst3-ids.py <bundle.vst3> [<bundle.vst3> ...]
"""
import json
import os
import re
import sys

here = os.path.dirname(os.path.abspath(__file__))
expected = json.load(open(os.path.join(here, "..", "packaging", "vst3-class-ids.json"), encoding="utf-8"))
failed = False
for bundle in sys.argv[1:]:
    info = os.path.join(bundle, "Contents", "Resources", "moduleinfo.json")
    if not os.path.isfile(info):
        print(f"::error title=VST3 class IDs::{info} is missing")
        failed = True
        continue
    text = open(info, encoding="utf-8").read()
    name = re.search(r'"Name"\s*:\s*"([^"]*)"', text).group(1)
    found = {cat: cid.upper() for cid, cat in re.findall(r'"CID"\s*:\s*"([0-9A-Fa-f]{32})"\s*,\s*"Category"\s*:\s*"([^"]+)"', text)}
    want = expected.get(name)
    if want is None:
        print(f"::error title=VST3 class IDs::{bundle}: no expected IDs for a plug-in called {name!r}")
        failed = True
        continue
    for cat, cid in want.items():
        got = found.get(cat)
        if got != cid:
            print(f"::error title=VST3 class IDs::{name} ({bundle}): {cat} is {got}, expected {cid}")
            failed = True
        else:
            print(f"{name}: {cat} {got} (as on every platform)")
sys.exit(1 if failed else 0)
