#!/usr/bin/env python3
"""Licensing (1.0.1): checks that shipped binaries were built WITHOUT WINDWARD_TEST_LICENSE_BYPASS.

A build configured with -DWINDWARD_TEST_LICENSE_BYPASS=ON (CI's test and render trees only) opens the
license gate, and its license code carries a marker string that no other build contains
(Source/Licensing/Licensing.cpp). This script searches every file under the given paths (bundles,
folders, single files, and the members of .zip archives) for that marker:

  ci-check-no-license-bypass.py <path>...                  fail if any file carries the marker, and
                                                           also unless the paths hold Moonbase's
                                                           licensing code (so a wrong path cannot pass)
  ci-check-no-license-bypass.py --expect-bypass <path>...  the opposite, for a test build: fail unless
                                                           the marker is found (proves the check works)

Exit code 0 when the paths are as expected, 1 otherwise. Standard library only.
"""
import sys
import zipfile
from pathlib import Path

MARKER = b"WINDWARD_TEST_" + b"LICENSE_BYPASS_BUILD"   # (split, so this script never matches itself)
LICENSING = b"moonbase-juce/"                          # the module's User-Agent segment: licensing is linked in


def scan_bytes(data):
    return MARKER in data, LICENSING in data


def scan(path):
    """Yields (name, has_marker, has_licensing) for every file under path."""
    if path.is_dir():
        for f in sorted(p for p in path.rglob("*") if p.is_file() and not p.is_symlink()):
            yield from scan(f)
        return
    if path.suffix.lower() == ".zip":
        with zipfile.ZipFile(path) as z:
            for info in z.infolist():
                if not info.is_dir():
                    yield (f"{path}:{info.filename}", *scan_bytes(z.read(info)))
        return
    yield (str(path), *scan_bytes(path.read_bytes()))


def main(argv):
    expect_bypass = "--expect-bypass" in argv
    paths = [Path(a) for a in argv if a != "--expect-bypass"]
    if not paths:
        print(__doc__)
        return 1
    marked, licensed, files = [], [], 0
    for p in paths:
        if not p.exists():
            print(f"::error title=License bypass check::{p} does not exist")
            return 1
        for name, has_marker, has_licensing in scan(p):
            files += 1
            if has_marker:
                marked.append(name)
            if has_licensing:
                licensed.append(name)
    if expect_bypass:
        if not marked:
            print(f"::error title=License bypass check::no test-bypass marker in {files} files of a build that should be a test build: the check would miss one")
            return 1
        print(f"Test build as expected: the bypass marker is in {len(marked)} of {files} files ({', '.join(marked[:4])}{', ...' if len(marked) > 4 else ''}).")
        return 0
    if marked:
        for name in marked:
            print(f"::error title=License bypass in a shipped binary::{name} was built with WINDWARD_TEST_LICENSE_BYPASS=ON (a test build that plays without a license). Ship only builds configured without it.")
        return 1
    if not licensed:
        print(f"::error title=License bypass check::none of the {files} files holds Moonbase's licensing code: wrong paths, or a build without licensing")
        return 1
    print(f"No test bypass: {files} files checked, licensing linked in {len(licensed)} of them ({', '.join(licensed[:4])}{', ...' if len(licensed) > 4 else ''}).")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
