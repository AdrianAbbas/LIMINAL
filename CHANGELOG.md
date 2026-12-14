# Changelog

## 1.0.1 - 2026-12-14

Licensing, for VACANCY and VACANCY FX on macOS and Windows.

- Activation with a Windward Audio account (Moonbase): click **Activate online** on the activation
  screen, sign in in the browser, and the plug-in unlocks. One license unlocks both VACANCY and
  VACANCY FX, on up to 3 computers; the collection bundles that include VACANCY unlock it the same way.
- A free **7-day trial** (with a free account), **offline activation** for a computer without internet
  (an activation request file out, a license file back), and **Deactivate**, to move a license to
  another computer.
- The license line at the top right of the window: "TRIAL: 6 DAYS LEFT", "LICENSED TO" your email
  (with DEACTIVATE), or "NOT ACTIVATED" (with ACTIVATE). Click it for the license details.
- Not activated (or after the trial): both plug-ins still load, songs open with every setting kept,
  and the window shows the activation screen (activate, start the trial, activate offline, buy).
  VACANCY is silent and VACANCY FX passes the sound through unchanged and in time, so a mix never
  breaks. Nothing about the license is saved in songs: a license is tied to the computer it was
  activated on.
- Unchanged: the Audio Unit codes, the VST3 identities, every parameter and the saved state, so every
  existing song and preset opens as before.
- Installers and the Read Me: version 1.0.1, with a new **Activate** section (activating, the trial,
  offline activation, moving a license).

## 1.0.0 (Windows) - 2026-12-07

VACANCY and VACANCY FX for Windows, matching the macOS release 1.0.0 in sound, features, presets and state.

- VST3 plug-ins for Windows 10 and 11 (x64), both instrument and effect, with the same recordings,
  rooms, Characters, LIMINALITY, factory presets, A/B and undo as on macOS.
- Songs and presets move between macOS and Windows: the same VST3 identity and the same saved state, so
  a project saved on one opens on the other with the same settings and sound.
- `VACANCY Installer.exe`: installs both plug-ins to `C:\Program Files\Common Files\VST3`, with an
  uninstaller in Apps listed as "Windward Audio VACANCY". Download `VACANCY-1.0-Windows.zip` (the
  installer and the Read Me, which now has a Windows section).
- Presets you save are kept in `%APPDATA%\Windward Audio\VACANCY` and `...\VACANCY FX`, the same files as
  on macOS.
- The interface uses Segoe UI on Windows and follows Windows display scaling (100 to 200 %).
- On/off controls come back exactly as saved when a host restores a project, even if the host left an
  in-between value on them.

The macOS build is unchanged.

## 1.0.0 (macOS)

First release of VACANCY and VACANCY FX by Windward Audio: Audio Unit and VST3, Apple Silicon and Intel,
signed and notarised installer `VACANCY Installer.pkg`.
