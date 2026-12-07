#!/usr/bin/env bash
# Gate for the Windows VST3 bundles (Windows build, 2026-12-07), like ci-check-bundles.sh on macOS.
# For each bundle: the x64 binary at Contents/x86_64-win/<name>.vst3; built with the static MSVC runtime
# (no Visual C++ redistributable needed: no VCRUNTIME / MSVCP / api-ms-win-crt imports); its version
# resource says Windward Audio and the product's name, with no earlier name. Needs dumpbin (MSVC
# developer environment) and pwsh. Git Bash.
# Usage: scripts/ci-windows-check-binaries.sh <bundle.vst3>...
set -euo pipefail
status=0
for bundle in "$@"; do
    name="$(basename "$bundle" .vst3)"
    bin="$bundle/Contents/x86_64-win/$name.vst3"
    if [[ ! -f "$bin" ]]; then echo "::error title=Windows bundle::$bin is missing"; status=1; continue; fi
    headers="$(MSYS_NO_PATHCONV=1 dumpbin /nologo /headers "$(cygpath -w "$bin")" | tr -d '\r')"
    grep -q 'machine (x64)' <<< "$headers" || { echo "::error title=Windows bundle::$name is not an x64 binary"; status=1; }
    grep -q 'DLL' <<< "$headers" || { echo "::error title=Windows bundle::$name is not a DLL"; status=1; }
    deps="$(MSYS_NO_PATHCONV=1 dumpbin /nologo /dependents "$(cygpath -w "$bin")" | tr -d '\r' | grep -iE '^\s+\S+\.dll$' | sed 's/^ *//' | sort -f | tr '\n' ' ')"
    echo "$name imports: $deps"
    if grep -qiE 'vcruntime|msvcp|api-ms-win-crt|ucrtbase' <<< "$deps"; then
        echo "::error title=Windows bundle::$name needs the Visual C++ runtime ($deps): it must be built with the static runtime"
        status=1
    fi
    info="$(pwsh -NoProfile -Command "\$v = (Get-Item -LiteralPath '$(cygpath -w "$bin")').VersionInfo; '{0}|{1}|{2}|{3}' -f \$v.CompanyName, \$v.ProductName, \$v.FileDescription, \$v.FileVersion" | tr -d '\r')"
    echo "$name version resource: $info"
    IFS='|' read -r company product description version <<< "$info"
    [[ "$company" == "Windward Audio" ]] || { echo "::error title=Windows bundle::$name's company is '$company', not Windward Audio"; status=1; }
    [[ "$product" == "$name" ]] || { echo "::error title=Windows bundle::$name's product name is '$product'"; status=1; }
    if grep -qiE 'veil|liminal|tapeworn|elsewhere' <<< "$company|$product|$description"; then
        echo "::error title=Windows bundle::$name's version resource shows an earlier name"; status=1
    fi
    echo "$name: x64, static runtime, $(du -sh "$bundle" | cut -f1)"
done
exit $status
