# Releasing VACANCY and VACANCY FX (macOS signing and notarisation; Windows signing)

The Windows build (VST3, Azure Artifact Signing, Inno Setup installer) is described in
[Windows](#windows) at the end.

VACANCY (the instrument) and VACANCY FX (the effect) are signed with the Developer ID of
**LJP Records Inc.** (team ID **YYZP4W7G7D**, brand Windward Audio), notarised by Apple and shipped
as a signed installer package, **VACANCY.pkg**. The zip with `install-mac.sh` stays available as a
secondary download. All of it happens in CI (`.github/workflows/build.yml`, job `macos`, on `macos-15`).

## What CI does

| Step | Script | When |
| --- | --- | --- |
| Decide whether the run signs (event, fork, all seven secrets present) | inline in the workflow | always |
| Temporary keychain with both certificates and Apple's Developer ID G2 intermediate; API key file | `scripts/ci-signing-setup.sh` | signing runs |
| Sign `VACANCY.component`, `VACANCY.vst3`, `VACANCY FX.component`, `VACANCY FX.vst3` inside out (nested binaries first, then the bundle): Developer ID Application, hardened runtime, secure timestamp, no entitlements | `scripts/sign-mac.sh` | signing runs |
| Ad-hoc signing of whatever is not Developer ID signed, zip `VACANCY-macOS-Universal.zip` | `scripts/package-mac.sh` | always |
| Notarise the zip; staple the tickets to the four bundles; re-package the zip with the stapled bundles | `scripts/notarize-mac.sh` | signing runs |
| Build `VACANCY.pkg` with `pkgbuild` + `productbuild`, signed with Developer ID Installer | `scripts/build-pkg.sh` | always (unsigned without signing) |
| Notarise `VACANCY.pkg`, staple and validate the ticket | `scripts/notarize-mac.sh --staple` | signing runs |
| `codesign --verify --deep --strict`, `spctl --assess` for the bundles (`--type open`) and the installer (`--type install`): each must say `accepted` and `source=Notarized Developer ID` | `scripts/ci-verify-signing.sh` | signing runs |
| Zip path: quarantined download, `install-mac.sh --ci`, auval and AU harnesses (unchanged) | `scripts/ci-user-install-test.sh` | always |
| Package path: Gatekeeper on the quarantined `.pkg`, `sudo installer -pkg`, receipts, old copies removed, registry, codesign / Gatekeeper on the installed copies, auval and AU harnesses arm64 + x86_64 on the installed copies | `scripts/ci-pkg-install-test.sh` | always (Gatekeeper parts only when notarised) |
| Delete the keychain and the key file, restore the keychain search list | `scripts/ci-signing-cleanup.sh` | always, last step |

Artifacts: `VACANCY-dev-macOS` (the developer zip with the bundles and install scripts, every run,
for testing only) and `VACANCY-1.0-macOS` (the customer download, to the
[installer standard](INSTALLER_STANDARD.md): only `VACANCY Installer.pkg` and `VACANCY - Read Me.pdf`,
only signed and notarised runs; tagged releases publish it as `VACANCY-1.0-macOS.zip`). Notarisation logs are in the
`VACANCY-macOS-diagnostics` artifact under `notary/`; on a rejection the log is also printed in the step.

### When it signs

Only **pushes to `main`** and **manual runs** (Actions > Native build > Run workflow, which only people
with write access can start) of this repository, never pull requests and never forks. Every other run,
and any run where one of the secrets is missing, is the ad-hoc build: a notice titled "Ad-hoc build"
says why, the bundles are signed ad hoc exactly as before, `VACANCY.pkg` is built unsigned so the
installer is still tested, and it is not uploaded. CI never fails because the secrets are absent.

### Releases

Tag pushes (`v*`) are not signing runs. To publish a signed release, push the tag, then start
**Run workflow** on that tag: the run signs and notarises, and the `release` job (which runs for
`refs/tags/v*`) attaches `VACANCY-1.0-macOS.zip` (`VACANCY Installer.pkg` and the Read Me) to the GitHub Release.

## Licensing and test builds (1.0.1)

Every release, signed or packaged build is configured **without** `WINDWARD_TEST_LICENSE_BYPASS` (the
default, OFF). That option opens the license gate for test builds only. In CI:

- macOS and Windows build, check, sign, package, install, auval / pluginval and upload the shipped
  (licensed) plug-ins first. `scripts/ci-check-no-license-bypass.py` fails the job if any shipped
  bundle, the developer zip, the expanded `VACANCY.pkg` or the installed Windows VST3s carry the test
  build's marker, or do not contain Moonbase's licensing code.
- Then the same tree is reconfigured with the option ON (it changes only
  `Source/Licensing/Licensing.cpp`) and only the test programs (and, on Windows, the VST3s for the
  cross-platform renders, artifact `VACANCY-ci-plugins-windows`, never shipped) are rebuilt and run.
- The Linux job ships nothing and is a test build throughout.
- auval, the AU host harnesses (`--unlicensed`) and pluginval run on the shipped builds with no license
  on the runner: VACANCY is silent and VACANCY FX passes its input through, which they accept.

No secret is needed for licensing: `config/moonbase_keyset.json` holds only public verification keys.

## Secrets (Settings > Secrets and variables > Actions)

| Secret | Contents |
| --- | --- |
| `MACOS_APP_CERT_P12` | base64 of the **Developer ID Application** certificate and its private key (.p12) |
| `MACOS_APP_CERT_PASSWORD` | password of that .p12 |
| `MACOS_INSTALLER_CERT_P12` | base64 of the **Developer ID Installer** certificate and its private key (.p12) |
| `MACOS_INSTALLER_CERT_PASSWORD` | password of that .p12 |
| `ASC_KEY_ID` | App Store Connect API key ID (10 characters) |
| `ASC_ISSUER_ID` | App Store Connect issuer ID (a UUID) |
| `ASC_KEY_P8` | base64 of the API key file `AuthKey_<KEYID>.p8` |

Secrets are passed only to the steps that use them, as environment variables, and never echoed; the
.p12 files are deleted right after import, the keychain password is random and masked. The team ID is
not a secret and is set in the workflow (`APPLE_TEAM_ID`). The setup script finds the identities by
team ID and fails clearly if a .p12 holds a different team's certificate.

Encode files for a secret without line breaks:

```bash
base64 -i DeveloperIDApplication.p12 | pbcopy
```

## Entitlements

None. A plug-in is a library loaded into its host's process (GarageBand, Logic Pro, a DAW, or Apple's
AUHostingService for out-of-process Audio Units): the host's entitlements apply and a library's own
are ignored. VACANCY and VACANCY FX need no JIT, no unsigned executable memory, no library-validation
exception and no microphone, network or file access of their own. `scripts/sign-mac.sh` fails if a
bundle ends up carrying entitlements. (The standalone `VACANCY.app`, built for development and not
shipped, stays ad-hoc signed.)

## The installer package

Pages, wording, background, licence and Read Me follow the Windward Audio
[installer standard](INSTALLER_STANDARD.md). `VACANCY.pkg` (shipped as `VACANCY Installer.pkg`) installs for all users:

- `/Library/Audio/Plug-Ins/Components/VACANCY.component` and `VACANCY FX.component` (choice "Audio Units")
- `/Library/Audio/Plug-Ins/VST3/VACANCY.vst3` and `VACANCY FX.vst3` (choice "VST3")

The recordings ship inside the instrument's bundles (`Contents/Resources/Samples`); the factory
presets of both plug-ins are compiled into their binaries, so they install with the bundles. Users'
own presets (`~/Library/Windward Audio/...`) are never touched.

Before installing, the preinstall scripts (`packaging/pkg/remove-copies.sh`) remove, system-wide and
in every user's `~/Library`:

- LIMINAL, TAPEWORN and TAPEWORN FX `.component` / `.vst3`, by name and by their old bundle IDs
  (`audio.veil.liminal`, `com.elsewhereaudio.tapeworn`, `com.windwardaudio.tapewornfx`)
- per-user copies of VACANCY / VACANCY FX (e.g. from the zip and `install-mac.sh`) and renamed copies
  with their bundle IDs, which would otherwise be listed twice by hosts

The bundles are marked non-relocatable, so the installer always writes to `/Library`. The AU
postinstall restarts `AudioComponentRegistrar`. Everything the scripts do is logged to
`/var/log/install.log` (lines starting with `VACANCY installer:`).

To uninstall a package installation:

```bash
sudo rm -rf "/Library/Audio/Plug-Ins/Components/VACANCY.component" "/Library/Audio/Plug-Ins/Components/VACANCY FX.component" "/Library/Audio/Plug-Ins/VST3/VACANCY.vst3" "/Library/Audio/Plug-Ins/VST3/VACANCY FX.vst3"
```

```bash
sudo pkgutil --forget com.windwardaudio.pkg.vacancy.au; sudo pkgutil --forget com.windwardaudio.pkg.vacancy.vst3
```

## Renewing the certificates

The current certificates expire on **12 December 2027** (both). The setup step prints each expiry
date on every signing run and warns when fewer than 60 days remain. Code signed and notarised before expiry keeps working: the
secure timestamp proves when it was signed. Only new builds need the new certificate.

1. On a Mac, in **Keychain Access > Certificate Assistant > Request a Certificate From a Certificate
   Authority**, create a certificate signing request (saved to disk). Do this twice if you renew both.
2. As the Account Holder of LJP Records Inc., go to
   [developer.apple.com/account/resources/certificates](https://developer.apple.com/account/resources/certificates),
   click **+**, choose **Developer ID Application** (G2 Sub-CA), upload the request and download the
   certificate; repeat for **Developer ID Installer**. (Apple limits how many Developer ID
   certificates a team can have; revoke a certificate only if its key was compromised: revoking
   invalidates what it signed.)
3. Double-click each downloaded `.cer` so it joins its private key in the login keychain. In
   **Keychain Access > My Certificates**, select "Developer ID Application: LJP Records Inc.
   (YYZP4W7G7D)" (with its key), **File > Export Items**, format .p12, set a strong password. Same for
   "Developer ID Installer: LJP Records Inc. (YYZP4W7G7D)".
4. Replace the secrets `MACOS_APP_CERT_P12` / `MACOS_APP_CERT_PASSWORD` and
   `MACOS_INSTALLER_CERT_P12` / `MACOS_INSTALLER_CERT_PASSWORD` (base64 as above).
5. Start **Run workflow** on `main` and check that the run is green and the "Import the Developer ID
   certificates" step prints the new expiry date.

### Renewing or rotating the App Store Connect API key

API keys do not expire, but rotate one if it may have leaked or its owner leaves:

1. [appstoreconnect.apple.com/access/integrations/api](https://appstoreconnect.apple.com/access/integrations/api)
   > Team Keys > **+**, access **Developer** (enough for notarisation). Download `AuthKey_<KEYID>.p8`
   (only possible once).
2. Replace `ASC_KEY_ID`, `ASC_ISSUER_ID` (shown above the key list) and `ASC_KEY_P8`
   (`base64 -i AuthKey_<KEYID>.p8`).
3. Run the workflow, then revoke the old key in App Store Connect.

## Troubleshooting

- **"could not import the ... certificate (wrong password?)"**: the password secret does not match the
  .p12, or the secret is not base64 of the .p12. (A .p12 exported by OpenSSL 3 is re-packed
  automatically.)
- **"no valid 'Developer ID Application' identity of team YYZP4W7G7D"**: the .p12 holds another
  certificate, lacks its private key, or the certificate expired or was revoked.
- **Notarisation "Invalid"**: the step prints Apple's log; each issue names the file and the reason
  (typically a binary without hardened runtime or timestamp). The log is also in the diagnostics
  artifact (`notary/*.notary-log.json`).
- **Notarisation "unauthorized"**: `ASC_KEY_ID`, `ASC_ISSUER_ID` and `ASC_KEY_P8` do not belong
  together, or the key was revoked.
- Check a downloaded package on any Mac:

  ```bash
  spctl --assess --type install -vvv VACANCY.pkg
  ```

  ```bash
  pkgutil --check-signature VACANCY.pkg
  ```

## Windows

VACANCY and VACANCY FX are also built for Windows in CI (job `windows`, on `windows-2025`): VST3 only,
x64, MSVC, Release, the static runtime (no Visual C++ redistributable needed). Same sources, same
recordings (fetched with `SAMPLES_TOKEN` as on macOS), same parameter IDs and the same VST3 class IDs
as the macOS VST3s (`packaging/vst3-class-ids.json`, checked on macOS, Windows and Linux by
`scripts/ci-check-vst3-ids.py`), so a song saved on one platform finds the plug-in, with its state, on
the other. Version, AU codes and parameter IDs are not changed by the Windows build.

### What CI does on Windows

| Step | Script | When |
| --- | --- | --- |
| Build (Ninja, `cl`, ccache), `VacancyHost` (a minimal VST3 host, `tools/vst3-host`) | workflow | always |
| Bundle gate: x64 DLL, no Visual C++ runtime imports, version resource says Windward Audio and the product name | `scripts/ci-windows-check-binaries.sh` | always |
| VST3 class IDs identical to macOS / Linux | `scripts/ci-check-vst3-ids.py` | always |
| The instrument's full suite (parallel shards) and VACANCY FX's suite; one re-run for timing misses | `scripts/run-tests-parallel.sh` | always |
| Host render of the test phrase (INIT and three factory presets) and the saved states | `VacancyHost render` | always |
| Editor at 100, 125, 150 and 200 % through the VST3 view's content scale, captured to PNG | `VacancyHost editor` | always |
| Sign the two VST3 binaries (SHA-256, timestamp), `signtool verify /pa /v`, back into the bundles | `azure/artifact-signing-action@v1` | signing runs |
| Installer `VACANCY Installer.exe` (Inno Setup 6); Inno signs the uninstaller and the installer | `scripts/build-installer-windows.sh`, `scripts/windows/sign-file.ps1` | always (signed on signing runs) |
| `signtool verify /pa /v` on the installer, and on the installed uninstaller | workflow, `scripts/ci-windows-install-test.sh` | signing runs |
| Silent install on the runner; bundles, recordings and the Apps entry checked | `scripts/ci-windows-install-test.sh install` | always |
| pluginval, strictness 8, on the installed VACANCY and VACANCY FX | workflow | always |
| Silent uninstall; bundles, uninstaller and Apps entry gone, a user's preset kept | `scripts/ci-windows-install-test.sh uninstall` | always |

Then two small jobs compare the platforms (`crosscheck-windows`, `crosscheck-linux`): the Windows
renders are null-tested against the Linux renders of the same commit (`scripts/ci-compare-renders.py`:
identical, float noise at or below -60 dB, or numerical drift with the same loudness and spectrum pass;
anything else fails), and the states each platform saved are loaded and rendered by the other's build
(the parameters must match, and the render must match the saving platform's own render). The prepared
recordings of both builds are fingerprinted (`scripts/ci-hash-inputs.py`) so a difference in sample
preparation is told apart from a difference in the plug-in.

Artifacts: `VACANCY-1.0-Windows` (the customer download: only `VACANCY Installer.exe` and
`VACANCY - Read Me.pdf`, the same Read Me as macOS with its Windows section; GitHub serves it as
`VACANCY-1.0-Windows.zip`), `VACANCY-dev-Windows` (the two `.vst3` bundles, for testing only), and
`VACANCY-windows-diagnostics` (test logs, pluginval logs, editor captures, install logs, the rendered
Inno Setup script). A run without signing still produces the customer artifact, with an unsigned
installer, and a notice titled "Unsigned customer download" says so: do not give that one to
customers (Windows SmartScreen warns about it). Tagged releases attach `VACANCY-1.0-Windows.zip` only
when the run signed it.

### When it signs

As on macOS: only **pushes to `main`** and **manual runs**, never pull requests or forks, and only when
all six secrets below exist. Otherwise the build is unsigned and a notice titled "Unsigned Windows build"
says why; CI never fails because the secrets are absent.

Signing order: the VST3 binaries (`Contents/x86_64-win/<name>.vst3`, copied under a `.dll` name for the
action, signed, verified, copied back) before packaging; then Inno Setup signs the uninstaller it embeds
and the installer it writes, through `scripts/windows/sign-file.ps1`, which calls `Invoke-ArtifactSigning`
from the `ArtifactSigning` PowerShell module the action installed (same account, profile and
credentials). Everything is SHA-256 with an RFC 3161 timestamp from `http://timestamp.acs.microsoft.com`,
so signatures stay valid after Artifact Signing's short-lived certificates expire.

### Secrets (Settings > Secrets and variables > Actions)

| Secret | Contents |
| --- | --- |
| `AZURE_TENANT_ID` | the Microsoft Entra tenant (directory) ID of the app registration |
| `AZURE_CLIENT_ID` | the app registration's application (client) ID |
| `AZURE_CLIENT_SECRET` | a client secret of that app registration (the secret's value, not its ID) |
| `AZURE_SIGNING_ENDPOINT` | the Artifact Signing account's endpoint for its region, e.g. `https://eus.codesigning.azure.net/` |
| `AZURE_SIGNING_ACCOUNT` | the Artifact Signing account name |
| `AZURE_CERT_PROFILE` | the certificate profile name (Public Trust) |

The app registration needs the role **Artifact Signing Certificate Profile Signer** on the certificate
profile (or the account). Secrets reach only the signing steps, as inputs or environment variables, and
are never printed. A client secret expires (at most 24 months): renew it in Microsoft Entra ID > App
registrations > Certificates & secrets, replace `AZURE_CLIENT_SECRET`, then start **Run workflow** on
`main` and check that the Windows job's signing steps pass.

Check a downloaded installer on any Windows PC (Developer Command Prompt):

```bat
signtool verify /pa /v "VACANCY Installer.exe"
```

### Where things go on Windows

| What | macOS | Windows |
| --- | --- | --- |
| VST3 plug-ins (installer) | `/Library/Audio/Plug-Ins/VST3/VACANCY.vst3`, `VACANCY FX.vst3` | `C:\Program Files\Common Files\VST3\VACANCY.vst3`, `VACANCY FX.vst3` (the VST3 standard folder) |
| The recordings | inside `VACANCY.vst3` (`Contents/Resources/Samples`) | the same, inside `VACANCY.vst3` |
| Factory presets | compiled into the binaries | the same |
| Users' presets | `~/Library/Windward Audio/VACANCY/Presets`, `~/Library/Windward Audio/VACANCY FX/Presets` | `%APPDATA%\Windward Audio\VACANCY\Presets`, `%APPDATA%\Windward Audio\VACANCY FX\Presets` |
| Scene photographs (optional) | `~/Library/Windward Audio/<product>/Scenes` | `%APPDATA%\Windward Audio\<product>\Scenes` |
| Host presets (`.vstpreset`) | `~/Library/Audio/Presets/Windward Audio/<product>` | `%USERPROFILE%\Documents\VST3 Presets\Windward Audio\<product>` (the host writes them) |
| Uninstaller | (none; see above) | `C:\Program Files\Windward Audio\VACANCY\unins000.exe`, listed in Apps as "Windward Audio VACANCY" |

The users' folders are JUCE's `userApplicationDataDirectory` (`~/Library` on macOS, `%APPDATA%` on
Windows) plus `Windward Audio\<product>`, so the same code finds them on both. Preset files are the
same format on both and can be copied across. The uninstaller never removes users' presets.

