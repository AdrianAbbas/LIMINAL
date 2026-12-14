# Signs one file with Azure Artifact Signing (Windows build): SHA-256, RFC 3161 timestamp.
# Inno Setup calls it for the uninstaller it embeds and for the installer it writes (SignTool "azure",
# scripts/build-installer-windows.sh), because Inno signs the uninstaller while it compiles.
# 2026-12-14: it runs the same invocation that signs the VST3 binaries in the azure/artifact-signing-action
# step (signtool.exe sign /fd SHA256 /tr http://timestamp.acs.microsoft.com /td SHA256 /dlib
# Azure.CodeSigning.Dlib.dll /dmdf metadata.json), with the signtool and the dlib that action installed
# under %LOCALAPPDATA%\TrustedSigning earlier in the same job. (It used to import a PowerShell module by a
# name the action does not install, so every Inno signing call failed with exit code 1.)
# metadata.json is written here, to the runner's temporary folder (never uploaded), from the AZURE_*
# variables; the dlib authenticates with AZURE_TENANT_ID, AZURE_CLIENT_ID and AZURE_CLIENT_SECRET
# (EnvironmentCredential). Nothing secret is printed: the output goes to a log in the temporary folder
# and is shown only on failure (GitHub masks the secret values in the job log).
# Usage: pwsh -NoProfile -File scripts/windows/sign-file.ps1 <file>
param([Parameter(Mandatory = $true)][string]$File)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false   # (signtool's exit code is checked below)
$tmp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [IO.Path]::GetTempPath() }
function Fail([int]$code, [string]$text) {
    [Console]::Error.WriteLine($text)
    Add-Content -LiteralPath (Join-Path $tmp 'azure-sign-failures.txt') -Value $text
    exit $code
}
foreach ($name in 'AZURE_TENANT_ID', 'AZURE_CLIENT_ID', 'AZURE_CLIENT_SECRET', 'AZURE_SIGNING_ENDPOINT', 'AZURE_SIGNING_ACCOUNT', 'AZURE_CERT_PROFILE') {
    if ([string]::IsNullOrWhiteSpace([Environment]::GetEnvironmentVariable($name))) {
        Fail 2 "sign-file.ps1: $name is not set"
    }
}
$root = Join-Path $env:LOCALAPPDATA 'TrustedSigning'
function Find-Newest([string]$filter, [string]$under) {
    Get-ChildItem -Path (Join-Path $root $under) -Recurse -Filter $filter -File -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match '\\x64\\' } | Sort-Object FullName -Descending | Select-Object -First 1
}
$signtool = Find-Newest 'signtool.exe' 'Microsoft.Windows.SDK.BuildTools'
$dlib = Find-Newest 'Azure.CodeSigning.Dlib.dll' 'Microsoft.Trusted.Signing.Client'
if (-not $signtool -or -not $dlib) {
    Fail 3 "sign-file.ps1: signtool.exe or Azure.CodeSigning.Dlib.dll not found under $root (the azure/artifact-signing-action step must run first in the same job)"
}
$metadata = Join-Path $tmp 'azure-signing-metadata.json'
[ordered]@{
    Endpoint               = $env:AZURE_SIGNING_ENDPOINT
    CodeSigningAccountName = $env:AZURE_SIGNING_ACCOUNT
    CertificateProfileName = $env:AZURE_CERT_PROFILE
    ExcludeCredentials     = @('WorkloadIdentityCredential', 'ManagedIdentityCredential', 'SharedTokenCacheCredential',
                               'VisualStudioCredential', 'VisualStudioCodeCredential', 'AzureCliCredential',
                               'AzurePowerShellCredential', 'AzureDeveloperCliCredential', 'InteractiveBrowserCredential')
} | ConvertTo-Json | Set-Content -LiteralPath $metadata -Encoding utf8NoBOM

$target = (Resolve-Path -LiteralPath $File).Path
$log = Join-Path $tmp ('azure-sign-' + [IO.Path]::GetFileName($target) + '.log')
$status = 1
foreach ($attempt in 1..3) {
    & $signtool.FullName sign /v /fd SHA256 /tr http://timestamp.acs.microsoft.com /td SHA256 `
        /dlib $dlib.FullName /dmdf $metadata /d 'Windward Audio' $target *> $log
    $status = $LASTEXITCODE
    if ($status -eq 0) { break }
    $msg = @("sign-file.ps1: signtool exited with $status on attempt $attempt for $target") + @(Get-Content -LiteralPath $log -Tail 30)
    $msg | ForEach-Object { [Console]::Error.WriteLine($_) }
    # (Inno Setup's quiet mode hides this output: scripts/build-installer-windows.sh prints this file on failure.)
    Add-Content -LiteralPath (Join-Path $tmp 'azure-sign-failures.txt') -Value $msg
    Start-Sleep -Seconds (10 * $attempt)
}
if ($status -ne 0) { exit $status }
Write-Output "sign-file.ps1: signed $target"
exit 0
