# Signs one file with Azure Artifact Signing (Windows build, 2026-12-07): SHA-256, RFC 3161 timestamp.
# Inno Setup calls it for the uninstaller it embeds and for the installer it writes (SignTool "azure",
# scripts/build-installer-windows.sh), because Inno signs the uninstaller while it compiles. It uses the
# ArtifactSigning PowerShell module that azure/artifact-signing-action installed earlier in the same job,
# with the same account, profile and credentials (environment variables; nothing is printed).
# Usage: pwsh -NoProfile -File scripts/windows/sign-file.ps1 <file>
param([Parameter(Mandatory = $true)][string]$File)
$ErrorActionPreference = 'Stop'
foreach ($name in 'AZURE_TENANT_ID', 'AZURE_CLIENT_ID', 'AZURE_CLIENT_SECRET', 'AZURE_SIGNING_ENDPOINT', 'AZURE_SIGNING_ACCOUNT', 'AZURE_CERT_PROFILE') {
    if ([string]::IsNullOrWhiteSpace([Environment]::GetEnvironmentVariable($name))) { throw "sign-file.ps1: $name is not set" }
}
Import-Module ArtifactSigning
$params = @{
    Endpoint                           = $env:AZURE_SIGNING_ENDPOINT
    CodeSigningAccountName             = $env:AZURE_SIGNING_ACCOUNT
    CertificateProfileName             = $env:AZURE_CERT_PROFILE
    Files                              = (Resolve-Path -LiteralPath $File).Path
    FileDigest                         = 'SHA256'
    TimestampRfc3161                   = 'http://timestamp.acs.microsoft.com'
    TimestampDigest                    = 'SHA256'
    Description                        = 'Windward Audio'
    ExcludeEnvironmentCredential       = $false
    ExcludeWorkloadIdentityCredential  = $true
    ExcludeManagedIdentityCredential   = $true
    ExcludeSharedTokenCacheCredential  = $true
    ExcludeVisualStudioCredential      = $true
    ExcludeVisualStudioCodeCredential  = $true
    ExcludeAzureCliCredential          = $true
    ExcludeAzurePowerShellCredential   = $true
    ExcludeAzureDeveloperCliCredential = $true
    ExcludeInteractiveBrowserCredential = $true
}
Invoke-ArtifactSigning @params
if ($LASTEXITCODE -and $LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
