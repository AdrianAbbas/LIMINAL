# Changelog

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
