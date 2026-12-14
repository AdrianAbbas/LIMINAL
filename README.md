# VACANCY and VACANCY FX

A cinematic environmental **instrument** by **Windward Audio** (AU / VST3 on macOS, GarageBand and
Logic Pro; VST3 on Windows 10 / 11 x64): playable, unsettling instruments placed inside liminal spaces.

**VACANCY FX**, also by **Windward Audio**: the audio **effect** built from the same
repository - any sound (guitar, vocals, synths, drums, a whole mix) through VACANCY's ten places
(their rooms with the captured spaces, signatures, Characters, the cross-fade between places) and
its LIMINALITY stage adapted for audio (Detune, Drift, Wow & Flutter, Warble, Ghost, Wear, Timing,
Unevenness, Sour Notes, Fade), with Mix, Intensity, Input, Output and a click-free Bypass, the same
viewfinder, 26 presets, A/B and undo. AU `aufx Tpfx Wnwd`, VST3 effect; level-matched in every
room; 20 ms reported latency. See [`docs/VACANCY_FX.md`](docs/VACANCY_FX.md).

*VACANCY was called LIMINAL until 2026-11-06, then TAPEWORN until 2026-11-07; VACANCY FX was
TAPEWORN FX. Songs and presets made under the old names open in VACANCY and VACANCY FX unchanged
(same Audio Unit codes, same parameters); the installer removes the old copies.*

**Status: Milestones 0–6 and 8 done (7 to come), plus the instrument library.** Twenty
instruments in six slots (each slot plays any of them, with its own Liminality, effects and room):
Forgotten Piano, Faded Synth, Glass Memories, Empty Choir, Lost Music Box, Hollow Drone, Old Guitar,
Faded Strings, Hallway Pizzicato, Toy Piano, Lounge E-Piano, Elevator Vibraphone, Mall Chimes, Solo
Voice, Distant Radio, Cassette Strings, Arcade Lead, Basement Bass, Warped Organ, Bowed Glass — most
playing the developer's own recordings (prepared in CI from a private repository; synthesised
stand-ins without them), level-matched in every place
([`docs/INSTRUMENT_NOTES.md`](docs/INSTRUMENT_NOTES.md)); Elevator Vibraphone and Lounge E-Piano can
blend in a soft, distant flute or clarinet (samples from the free CC0 library VSCO 2 Community
Edition by Versilian Studios, http://vis.versilstudios.net/vsco-community.html, fetched in CI from
its official source: [`docs/LICENSES/`](docs/LICENSES/README.md)) — in ten places that each reshape
every instrument and have their own room and sounds ([`docs/ENVIRONMENTS.md`](docs/ENVIRONMENTS.md)),
each with three Characters, evolution, four macros and Scene A/B morphing
([`docs/CHARACTERS.md`](docs/CHARACTERS.md)); per-instrument effects with the place's defaults
([`docs/EFFECTS.md`](docs/EFFECTS.md)); 116 factory presets plus INIT (no preset), undoable
preset loads, ambience export to WAV,
Eco/Standard/High quality. The interface is the "viewfinder": every place as its own scene,
graded per Character, lights that answer the music ([`docs/snapshots/`](docs/snapshots/)).

**Direction Update 2 (in progress):** the places are *still* now — steady hums and room tone,
rare distant events, the room's acoustics carrying the instrument. The hospital, the pool and
the office are photographic: scripted Blender/Cycles scenes rendered as separate light passes
and composited live, so the lights flicker with the hum and swell with the notes
([`tools/scenes/`](tools/scenes/README.md)); the other seven are still painted.

- Brief (written under the old name): [`LIMINAL_CLAUDE_BRIEF.md`](LIMINAL_CLAUDE_BRIEF.md), spec:
  [`LIMINAL_DIRECTION_UPDATE_1.md`](LIMINAL_DIRECTION_UPDATE_1.md),
  [`LIMINAL_DIRECTION_UPDATE_2.md`](LIMINAL_DIRECTION_UPDATE_2.md) (overrides the others)
- Progress, audit and decisions: [`docs/DEVLOG.md`](docs/DEVLOG.md)
- The earlier draft is kept, unbuilt, in [`legacy/`](legacy/)

## Install (macOS)

Download `VACANCY-macOS-Universal` from the latest successful **Native build**
Actions run, unzip it, and follow `INSTALL.txt` (run `bash install-mac.sh`): it installs both
plug-ins, VACANCY and VACANCY FX, side by side.

## Install (Windows)

Download `VACANCY-1.0.1-Windows` (served as `VACANCY-1.0.1-Windows.zip`) from the latest successful
**Native build** run on `main`, unzip it and run `VACANCY Installer.exe`. It installs both plug-ins,
as VST3, to `C:\Program Files\Common Files\VST3`, with an uninstaller listed in Apps as
"Windward Audio VACANCY". Presets you save go to `%APPDATA%\Windward Audio\VACANCY\Presets` (and
`VACANCY FX\Presets`), the same files as `~/Library/Windward Audio/...` on a Mac; songs and presets
open on either platform. Paths, signing and CI: [`docs/RELEASING.md`](docs/RELEASING.md#windows);
hand checks in REAPER: [`MANUAL_TEST.md`](MANUAL_TEST.md); changes: [`CHANGELOG.md`](CHANGELOG.md).

## Licensing (1.0.1)

Both plug-ins are activated with Moonbase (`https://ljprecords.moonbase.sh`, product `vacancy`): one
license or one 7-day trial unlocks VACANCY and VACANCY FX together, on up to 3 computers, with offline
activation for computers without internet and Deactivate to move a license. The code is in
[`Source/Licensing/`](Source/Licensing/): the processor owns one `windward::Licensing` (Moonbase's JUCE
module `moonbase_licensing`, fetched by CMake and pinned to a commit), which checks the license on the
message thread and the module's own threads; the audio thread only reads a lock-free flag. Not
licensed, VACANCY is silent and VACANCY FX a clean, latency-compensated bypass; parameters and saved
state are never touched, and the editor shows Moonbase's activation overlay in VACANCY's colours, with
the license line at the top right. The license lives in the module's device-bound file
(`Windward Audio/VACANCY/license.mb` in the user's application data), never in a song.

The account's public verification keys are `config/moonbase_keyset.json`, embedded at build time (CI
checks it holds exactly the two expected keys).

**Test builds.** The suites and renders need sound, so they need a test build:
`-DWINDWARD_TEST_LICENSE_BYPASS=ON` opens the license gate (it changes only
`Source/Licensing/Licensing.cpp`). It is OFF by default, and every released, signed or packaged build
is built with it OFF: CI checks the shipped bundles, packages and installed copies for the test build's
marker (`scripts/ci-check-no-license-bypass.py`) and fails if it is there. pluginval and auval run on
the shipped builds (silent without a license, which they accept).

## Build

```bash
# a test build (the suites need sound without a license); for a release, leave the option out (OFF)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DWINDWARD_TEST_LICENSE_BYPASS=ON   # add -DJUCE_PATH=... to use a local JUCE 8.0.16
cmake --build build --parallel 4
bash scripts/run-tests-parallel.sh build/LiminalTests_artefacts/Release/LiminalTests
build/TapewornFXTests_artefacts/Release/TapewornFXTests          # VACANCY FX's suite
```

On Linux the licensing module needs libcurl (`libcurl4-openssl-dev`).

On Windows (Visual Studio 2022 or later, x64 Developer Command Prompt or `ilammy/msvc-dev-cmd` in CI):

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl
cmake --build build --parallel 4
bash scripts/build-installer-windows.sh build/LIMINAL_artefacts/Release/VST3/VACANCY.vst3 "build/TapewornFX_artefacts/Release/VST3/VACANCY FX.vst3" dist-windows
```

(The CMake targets and test binaries keep their internal names, `LIMINAL` and `TapewornFX`.)

Licence: AGPL-3.0 (see `LICENSE`).
