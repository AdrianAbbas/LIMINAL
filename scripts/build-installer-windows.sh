#!/usr/bin/env bash
# Builds the Windows installer, "<PRODUCT> Installer.exe", with Inno Setup 6 (Windows build, 2026-12-07),
# to the Windward Audio installer standard (docs/INSTALLER_STANDARD.md): installer/render.py renders the
# Inno Setup script, its Read Me page and the Read Me PDF (the same document as on macOS) from
# installer/templates and installer/product.json. Installs both VST3 bundles, whole (with the recordings
# in VACANCY.vst3/Contents/Resources/Samples), to C:\Program Files\Common Files\VST3, and an uninstaller
# listed in Apps / Add or Remove Programs as "Windward Audio <PRODUCT>".
# With --sign, Inno Setup signs the uninstaller it embeds and the installer it writes through
# scripts/windows/sign-file.ps1 (Azure Artifact Signing: the signtool and dlib that the
# azure/artifact-signing-action step installed earlier in the job, and the AZURE_* variables).
# Writes <out>/<PRODUCT> Installer.exe and <out>/<PRODUCT> - Read Me.pdf. Runs in Git Bash on Windows.
# Usage: scripts/build-installer-windows.sh [--sign] <VACANCY.vst3> <VACANCY FX.vst3> <out dir>
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
sign=0
if [[ "${1:-}" == "--sign" ]]; then sign=1; shift; fi
out="${*: -1}"
bundles=("${@:1:$#-1}")
[[ ${#bundles[@]} -ge 1 ]] || { echo "usage: $0 [--sign] <bundle.vst3>... <out dir>"; exit 2; }
product="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1], encoding="utf-8"))["product"])' "$here/installer/product.json" | tr -d '\r')"
version="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1], encoding="utf-8"))["version"])' "$here/installer/product.json" | tr -d '\r')"
work="$here/build/win-installer"
stage="$work/stage"
rm -rf "$work"
mkdir -p "$stage" "$out"
for b in "${bundles[@]}"; do
    [[ -d "$b" ]] || { echo "::error::$b is not a VST3 bundle"; exit 1; }
    cp -R "$b" "$stage/"
done
# The size the installation takes, rounded up to 10 MB (shown on the Read Me page and in the PDF).
mb=$(du -sm "$stage" | cut -f1)
disk="$(( (mb + 9) / 10 * 10 )) MB"
python3 "$here/installer/render.py" --pkg-version "$version" --disk-space "$disk" --disk-space-windows "$disk" \
    --inno "$work/$product.iss" --readme-pdf "$stage/$product - Read Me.pdf"

# Customer-facing text names Windward Audio and the product only (docs/INSTALLER_STANDARD.md).
python3 - "$work" "$stage" <<'PY'
import os, re, sys, zlib
work, stage = sys.argv[1], sys.argv[2]
bad = re.compile(r"veil|liminal|tapeworn|elsewhere|install-mac", re.I)
found = []
for f in os.listdir(work):
    p = os.path.join(work, f)
    if os.path.isfile(p) and f.endswith((".iss", ".txt", ".rtf")):
        text = open(p, encoding="cp1252", errors="replace").read()
        text = "\n".join(l for l in text.splitlines() if not l.startswith(";"))   # (comments are not shown)
        if bad.search(text):
            found.append(f)
pdf = open(os.path.join(stage, [f for f in os.listdir(stage) if f.endswith(".pdf")][0]), "rb").read()
for m in re.finditer(rb"stream\n(.*?)\nendstream", pdf, re.S):
    try:
        if bad.search(zlib.decompress(m.group(1)).decode("latin-1")):
            found.append("Read Me PDF")
    except zlib.error:
        pass
for d, dirs, files in os.walk(stage):
    for n in dirs + files:
        if bad.search(n):
            found.append(os.path.relpath(os.path.join(d, n), stage))
if found:
    print("::error title=Installer text::an earlier or internal name appears in: " + ", ".join(sorted(set(found))))
    sys.exit(1)
print("Installer text, Read Me and file names: Windward Audio and the product names only")
PY

iscc=""
for c in "$(command -v iscc 2>/dev/null || true)" "/c/Program Files (x86)/Inno Setup 6/ISCC.exe" "/c/Program Files/Inno Setup 6/ISCC.exe"; do
    if [[ -n "$c" && -f "$c" ]]; then iscc="$c"; break; fi
done
if [[ -z "$iscc" ]]; then
    echo "Inno Setup 6 is not installed: installing it with Chocolatey"
    choco install innosetup -y --no-progress > "$work/choco.log" 2>&1 || { tail -20 "$work/choco.log"; exit 1; }
    iscc="/c/Program Files (x86)/Inno Setup 6/ISCC.exe"
fi
echo "Inno Setup: $iscc"
# (An absolute output folder: Inno Setup reads a relative OutputDir against the .iss file's own folder.)
mkdir -p "$out"
out="$(cd "$out" && pwd)"
args=(/Q "/DStage=$(cygpath -w "$stage")" "/DOutput=$(cygpath -w "$out")")
if [[ $sign == 1 ]]; then
    args+=("/Sazure=pwsh.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File \$q$(cygpath -w "$here/scripts/windows/sign-file.ps1")\$q \$f" /DSign)
fi
# (MSYS must not rewrite the /D... and /S... switches as paths.)
failures="$(cygpath -u "${RUNNER_TEMP:-${TEMP:-/tmp}}")/azure-sign-failures.txt"
rm -f "$failures"
if ! MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*' "$iscc" "${args[@]}" "$(cygpath -w "$work/$product.iss")"; then
    if [[ $sign == 1 ]]; then
        [[ -f "$failures" ]] && { echo "Signing output (scripts/windows/sign-file.ps1):"; cat "$failures"; }
        echo "::error title=Installer::Inno Setup failed. If it says 'Sign Tool command failed', scripts/windows/sign-file.ps1 could not sign the uninstaller or the installer (its signtool output is above)."
    else
        echo "::error title=Installer::Inno Setup failed (unsigned build)"
    fi
    exit 1
fi
[[ -f "$out/$product Installer.exe" ]] || { echo "::error title=Installer::Inno Setup did not write $out/$product Installer.exe"; exit 1; }
cp "$stage/$product - Read Me.pdf" "$out/"
ls -la "$out"
echo "Built $out/$product Installer.exe ($([[ $sign == 1 ]] && echo signed || echo unsigned)), installs $disk"
