#!/usr/bin/env python3
"""Licensing (1.0.1): checks the Moonbase key set the plug-ins embed (config/moonbase_keyset.json).

It must parse as JSON and hold exactly the account's two public license-verification keys, by key id
(an RS256 RSA key and an ML-DSA-65-ES384 key), each a public signing key. Exit code 0 when it does.
Usage: scripts/ci-check-keyset.py config/moonbase_keyset.json
"""
import json
import sys

EXPECTED = {
    "39xBHdlLkCBbZ1cqHL_sPePOg7RZ58w9QY-9hVA719w": ("RSA", "RS256"),
    "_bGBlVZ4HglIeKdFgtk1f1TzjgWzWAscXUKGtxL-5wI": ("AKP", "ML-DSA-65-ES384"),
}
PRIVATE = {"d", "p", "q", "dp", "dq", "qi", "priv", "seed"}   # members only a private key has


def fail(message):
    print(f"::error title=Licensing key set::{message}")
    sys.exit(1)


def main(path):
    try:
        with open(path, encoding="utf-8") as f:
            data = json.load(f)
    except (OSError, ValueError) as e:
        fail(f"{path} does not parse as JSON ({e})")
    keys = data.get("keys") if isinstance(data, dict) else None
    if not isinstance(keys, list):
        fail(f"{path} has no 'keys' list")
    kids = [k.get("kid") for k in keys if isinstance(k, dict)]
    if len(kids) != len(keys) or sorted(kids) != sorted(EXPECTED):
        fail(f"{path} must hold exactly the keys {sorted(EXPECTED)}; it holds {kids}")
    for k in keys:
        kty, alg = EXPECTED[k["kid"]]
        if k.get("kty") != kty or k.get("alg") != alg or k.get("use") != "sig":
            fail(f"key {k['kid']}: expected kty {kty}, alg {alg}, use sig; found {k.get('kty')}, {k.get('alg')}, {k.get('use')}")
        if PRIVATE & set(k):
            fail(f"key {k['kid']} carries private key material ({sorted(PRIVATE & set(k))}): only public keys belong here")
    print(f"{path}: parses, and holds exactly the two expected public keys: " + ", ".join(f"{k['kid']} ({k['alg']})" for k in keys))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1])
