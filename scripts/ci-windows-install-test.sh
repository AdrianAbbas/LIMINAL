#!/usr/bin/env bash
# The Windows installer on the runner, as a customer runs it (Windows build, 2026-12-07). Git Bash.
#   install   <installer.exe> <log dir> [--signed]
#       silent install; both bundles in C:\Program Files\Common Files\VST3 with their binary (and the
#       recordings when the build has them); one "Windward Audio <PRODUCT>" entry in Apps / Add or Remove
#       Programs with publisher Windward Audio; with --signed, the installed uninstaller's signature.
#   uninstall <log dir>
#       a preset saved by a user first; silent uninstall through the registered uninstaller; the bundles,
#       the uninstaller and the Apps entry are gone; the user's preset is still there.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
product="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1], encoding="utf-8"))["product"])' "$here/installer/product.json" | tr -d '\r')"
mapfile -t plugins < <(python3 -c 'import json,sys; [print(p["name"]) for p in json.load(open(sys.argv[1], encoding="utf-8"))["plugins"]]' "$here/installer/product.json" | tr -d '\r')
vst3="/c/Program Files/Common Files/VST3"
status=0

uninstall_entry() {   # prints DisplayName|Publisher|UninstallString|InstallLocation of our entry, if any
    pwsh -NoProfile -Command "\$k = Get-ItemProperty 'HKLM:\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\*' -ErrorAction SilentlyContinue | Where-Object { \$_.DisplayName -eq 'Windward Audio $product' }; foreach (\$e in @(\$k)) { if (\$e) { '{0}|{1}|{2}|{3}' -f \$e.DisplayName, \$e.Publisher, \$e.UninstallString, \$e.InstallLocation } }" | tr -d '\r'
}

case "${1:?install or uninstall}" in
install)
    exe="${2:?installer}"
    logs="${3:?log dir}"
    signed="${4:-}"
    mkdir -p "$logs"
    MSYS_NO_PATHCONV=1 "$exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART "/LOG=$(cygpath -w "$logs/install.log")"
    for p in "${plugins[@]}"; do
        bin="$vst3/$p.vst3/Contents/x86_64-win/$p.vst3"
        if [[ -f "$bin" ]]; then echo "Installed: $vst3/$p.vst3 ($(du -sh "$vst3/$p.vst3" | cut -f1))"
        else echo "::error title=Install::$bin is missing after installing"; status=1; fi
        [[ -f "$vst3/$p.vst3/Contents/Resources/moduleinfo.json" ]] || { echo "::error title=Install::$p.vst3 has no moduleinfo.json"; status=1; }
    done
    if [[ -f "$here/build/samples/index.json" ]]; then
        [[ -f "$vst3/$product.vst3/Contents/Resources/Samples/index.json" ]] && echo "Installed: the recordings ($(du -sh "$vst3/$product.vst3/Contents/Resources/Samples" | cut -f1))" \
            || { echo "::error title=Install::the recordings are not in the installed $product.vst3"; status=1; }
    fi
    entries="$(uninstall_entry)"
    echo "Apps entry: ${entries:-none}"
    [[ "$(grep -c . <<< "$entries")" == 1 ]] || { echo "::error title=Install::expected exactly one Apps entry 'Windward Audio $product'"; status=1; }
    [[ "$(cut -d'|' -f2 <<< "$entries")" == "Windward Audio" ]] || { echo "::error title=Install::the Apps entry's publisher is not Windward Audio"; status=1; }
    if [[ "$signed" == "--signed" ]]; then
        un="$(cut -d'|' -f3 <<< "$entries" | tr -d '"')"
        MSYS_NO_PATHCONV=1 signtool verify /pa /v "$un" > "$logs/uninstaller-signature.txt" 2>&1 \
            && echo "Uninstaller signature: valid ($(grep -m1 'Issued to' "$logs/uninstaller-signature.txt" | sed 's/^ *//'))" \
            || { tail -20 "$logs/uninstaller-signature.txt"; echo "::error title=Signing::the installed uninstaller is not validly signed"; status=1; }
    fi
    ;;
uninstall)
    logs="${2:?log dir}"
    mkdir -p "$logs"
    presets="$(cygpath -u "$APPDATA")/Windward Audio/$product/Presets"
    mkdir -p "$presets"
    keep="$presets/CI keep me.vacancypreset"
    echo '<VACANCY_PRESET name="CI keep me"/>' > "$keep"
    entries="$(uninstall_entry)"
    un="$(cut -d'|' -f3 <<< "$entries" | tr -d '"')"
    [[ -n "$un" ]] || { echo "::error title=Uninstall::no Apps entry to uninstall from"; exit 1; }
    echo "Uninstalling with $un"
    # Started as Windows starts it (Start-Process, waited for). Exit 1 is Inno Setup's "failed to
    # initialise": the variants below are tried in turn and every exit code is reported.
    ulog="$(cygpath -wa "$logs/uninstall.log")"   # absolute: the uninstaller runs from a temporary copy
    run_uninstaller() {   # arguments as one PowerShell list, e.g. "'/VERYSILENT','/NORESTART'"
        pwsh -NoProfile -Command "\$p = Start-Process -FilePath '$un' -ArgumentList $1 -Wait -PassThru; \$p.ExitCode" | tr -d '\r' | tail -1
    }
    gone() { [[ ! -e "$vst3/${plugins[0]}.vst3" && -z "$(uninstall_entry)" ]]; }
    for args in "'/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/LOG=$ulog'" \
                "'/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART'" \
                "'/SILENT','/SUPPRESSMSGBOXES','/NORESTART'"; do
        code="$(run_uninstaller "$args")"
        echo "Uninstaller with $args returned ${code:-unknown}"
        for _ in $(seq 1 30); do gone && break; sleep 2; done
        gone && break
    done
    if ! gone; then
        echo "--- diagnostics"
        echo "TEMP=$TEMP"
        grep -iE "uninst|error|fail" "$logs/install.log" 2>/dev/null | tr -d '\r' | tail -15 || true
        pwsh -NoProfile -Command "Get-ChildItem \$env:TEMP -Force -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 8 | Format-Table -AutoSize Name,LastWriteTime | Out-String -Width 200;
            Get-WinEvent -FilterHashtable @{LogName='Application'; StartTime=(Get-Date).AddMinutes(-10)} -MaxEvents 12 -ErrorAction SilentlyContinue | Format-List TimeCreated,ProviderName,Id,Message | Out-String -Width 300" | tr -d '\r' | head -80 || true
    fi
    # The uninstaller hands over to a copy of itself and returns at once: wait for it.
    for _ in $(seq 1 90); do
        left=0
        for p in "${plugins[@]}"; do [[ -e "$vst3/$p.vst3" ]] && left=1; done
        [[ $left == 0 && -z "$(uninstall_entry)" ]] && break
        sleep 2
    done
    for p in "${plugins[@]}"; do
        [[ -e "$vst3/$p.vst3" ]] && { echo "::error title=Uninstall::$vst3/$p.vst3 is still there"; status=1; }
    done
    [[ -z "$(uninstall_entry)" ]] || { echo "::error title=Uninstall::the Apps entry is still there"; status=1; }
    [[ -e "$(cygpath -u "$un")" ]] && { echo "::error title=Uninstall::the uninstaller is still there"; status=1; }
    if [[ -f "$keep" ]]; then echo "The user's own preset is kept: $keep"; rm -f "$keep"
    else echo "::error title=Uninstall::the uninstaller removed a preset the user saved"; status=1; fi
    if [[ $status == 0 ]]; then echo "Uninstalled: both bundles, the uninstaller and the Apps entry are gone; user presets kept"
    else
        for f in "$logs"/uninstall*.log; do [[ -f "$f" ]] && { echo "--- $f"; tail -40 "$f" | tr -d '\r'; }; done
    fi
    ;;
*) echo "usage: $0 install <installer.exe> <log dir> [--signed] | uninstall <log dir>"; exit 2 ;;
esac
exit $status
