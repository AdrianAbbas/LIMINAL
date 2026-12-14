# Manual tests

Checks a person does by hand before a release, beyond what CI runs. Note the date, the CI run and
the result of each step.

## Windows (REAPER)

On a Windows 10 or 11 PC (x64), with REAPER installed, and a Mac with REAPER (or Logic Pro / GarageBand
for the macOS part) for the round trip.

### 1. Install

1. From the latest green **Native build** run on `main`, download the artifact `VACANCY-1.0.1-Windows`
   (GitHub serves it as `VACANCY-1.0.1-Windows.zip`) and unzip it. It holds exactly two files:
   `VACANCY Installer.exe` and `VACANCY - Read Me.pdf`.
2. Right-click `VACANCY Installer.exe` > Properties > Digital Signatures: one SHA-256 signature by
   the Windward Audio certificate, with a timestamp. (A run without signing secrets gives an unsigned
   installer: SmartScreen then warns; use only for testing.)
3. Double-click the installer. Check: the title "VACANCY by Windward Audio"; Welcome, License (must
   be accepted), Information (what gets installed, requirements, where to find it), Ready, Finished
   ("VACANCY is installed."). No other names than VACANCY, VACANCY FX and Windward Audio anywhere.
4. Afterwards `C:\Program Files\Common Files\VST3` has `VACANCY.vst3` and `VACANCY FX.vst3`, and
   Settings > Apps > Installed apps lists **Windward Audio VACANCY** (publisher Windward Audio).
5. Open the Read Me PDF: the Windows section's paths match what was installed.

### 2. Load both plug-ins

1. Open REAPER; Options > Preferences > Plug-ins > VST: the VST3 path includes
   `C:\Program Files\Common Files\VST3`; click **Re-scan**.
2. Track > Insert virtual instrument on new track > **VST3i: VACANCY (Windward Audio)**. The editor
   opens, the place on screen moves, the room bed plays. Play notes (a MIDI keyboard, or View > Virtual
   MIDI keyboard with the track armed and monitoring on): the Forgotten Piano is the recorded piano,
   not a synthesised stand-in (it sounds like the macOS build).
3. On an audio track (any audio file), FX > Add > **VST3: VACANCY FX (Windward Audio)**: the audio is
   heard in the place on screen; Bypass is click-free.
4. Display scaling: in Windows Settings > System > Display, set the scale to 100, 125, 150 and 200 %
   in turn (or move the window to a monitor with another scale). Each time, close and reopen both
   editors: nothing is cut off, text is sharp, the knobs and lists work. Resize the VACANCY window
   from its corner: it scales from 85 to 150 %.

### 3. Presets

1. In VACANCY, open PRESETS: the factory list (116 plus INIT) is there; load a few (undo works).
2. Save a preset ("Windows test"). It appears in `%APPDATA%\Windward Audio\VACANCY\Presets` as
   `Windows test.vacancypreset`. Do the same in VACANCY FX (`%APPDATA%\Windward Audio\VACANCY FX\Presets`).
3. Copy a preset saved on the Mac (`~/Library/Windward Audio/VACANCY/Presets/*.vacancypreset`) into
   the Windows folder: it is listed and loads with the same sound. Copy the "Windows test" preset to
   the Mac folder: the same there.
4. REAPER's own preset menu (the "+" in the FX window, "Save preset"): saving and recalling works.

### 4. Project round trip with the Mac

1. On Windows, make a REAPER project with VACANCY (a place other than the first, a Character, a
   factory preset changed by hand, a short MIDI phrase) and VACANCY FX on an audio item. Save it, with
   the media, and render it to WAV.
2. Copy the project folder to the Mac and open it in REAPER for macOS (VST3 versions): both plug-ins
   load with the same place, Character, settings and preset name, and the render sounds the same.
   (Evolution and the rooms' slow motion make the renders differ sample for sample; listen, and compare
   loudness.)
3. The other way: a project saved on the Mac with both plug-ins opens on Windows the same way.

### 5. Uninstall

1. Quit REAPER. Settings > Apps > Installed apps > **Windward Audio VACANCY** > Uninstall.
2. `C:\Program Files\Common Files\VST3` no longer has `VACANCY.vst3` or `VACANCY FX.vst3`;
   `C:\Program Files\Windward Audio` is gone; the Apps entry is gone.
3. The saved presets in `%APPDATA%\Windward Audio` are still there.
4. REAPER, after a re-scan, no longer lists the plug-ins; a project using them opens with them offline.
5. Reinstall: everything works again, and the saved presets are listed.

## Licensing (1.0.1, macOS and Windows)

On a Mac (Logic Pro or GarageBand, and one VST3 host) and a Windows PC (REAPER), with the 1.0.1
installers from a green signed run, a Moonbase test customer with a VACANCY license (3 activations),
and a second, new free account for the trial. Start with no license on either computer: delete
`~/Library/Windward Audio/VACANCY/license.mb` (macOS) or `%APPDATA%\Windward Audio\VACANCY\license.mb`
(Windows) if it exists.

### 1. Not activated

1. Open a song saved with 1.0.0 that uses both plug-ins. Both load; the activation overlay covers
   each window (VACANCY's colours, its font), with Activate online, the offline link,
   **START 7-DAY TRIAL** and **BUY VACANCY**. The header line says NOT ACTIVATED.
2. Play: VACANCY is silent; VACANCY FX passes the track through unchanged and in time (no click when
   it starts). Every parameter shows its saved value; save the song, reopen it: still the same.
3. **BUY VACANCY** opens https://windwardaudio.ca/vacancy in the browser.

### 2. Trial

1. Click **START 7-DAY TRIAL**. Without an account the browser asks you to sign in or create a free
   account (Moonbase requires it); with the new free account, the trial starts.
2. Within a few seconds both plug-ins (and every other open instance) unlock; the header says
   TRIAL: 7 DAYS LEFT (or 6, by the time of day). Sound comes back without a click.
3. The same account cannot start a second trial on this computer after deactivating (Moonbase refuses).
4. Trial end: in the Moonbase dashboard, shorten the test trial (or wait); when it ends the plug-in
   locks while open, shows the "trial has ended" screen, and goes silent / bypassed.

### 3. Activate online

1. From the trial (or NOT ACTIVATED), click ACTIVATE in the header or **Activate online** on the overlay;
   sign in with the licensed test customer in the browser and confirm.
2. The plug-ins unlock; the header says LICENSED TO and the customer's email, with DEACTIVATE.
   VACANCY FX in another track, and the other format (AU / VST3), are unlocked too, with no reload.
3. Quit and reopen the host, offline (Wi-Fi off): still licensed (validated on the computer).
4. Copy the license file and a song to another computer: it does not unlock there (the license is bound
   to the computer it was activated on).

### 4. Offline activation

1. On a computer with the network off and no license: overlay > "No internet? Activate offline" >
   save the activation request file.
2. On another computer with internet: open the activation page the overlay names, sign in, upload the
   file, download the license file.
3. Back on the offline computer, drop the license file on the overlay (or choose it): it unlocks, says
   LICENSED TO ... (OFFLINE), and stays unlocked across restarts with no network.

### 5. Deactivate and move

1. Click DEACTIVATE in the header, confirm. Both plug-ins lock (silent / bypassed) and the overlay comes
   back; the song keeps its settings. In the Moonbase dashboard the activation is gone (2 of 3 used
   becomes 1).
2. Activate on the second computer (the other platform). Activate a third and a fourth computer: the
   fourth is refused until one is deactivated.
