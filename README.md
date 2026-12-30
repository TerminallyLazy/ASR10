# ASR-10 — software sampling workstation

A standalone Qt instrument inspired by the keyboard Ensoniq ASR-10. It runs its own sampler, synthesizer, effects and sequencer. The front panel and the larger editing views operate on the same bank. The keyboard case, recessed controls, blue display, gold ASR mark and printed legends were drawn using the four supplied photographs as references.

![Running ASR-10 workstation with the hardware-style panel and playable keyboard](share/studio.png)

## Play now

**Apple Silicon Mac:** use the [local Mac builder](#apple-silicon-macos). **Linux:** run `./build/ASR10` from the project directory. You can also pass a file on the command line, for example `./build/ASR10 /path/to/session.asrbank`.

On macOS, use **Command** instead of Ctrl for shortcuts, **Control+Command+F** for fullscreen, and **Fn/Globe** with the function keys if macOS uses them for media controls. **Command** on the instrument panel is a separate on-screen button.

If an older copy is running, save your bank and any macros before closing it. Relaunch the app to pick up the new build.

1. Start with your listening level low. Check that the display shows **AUDIO** rather than **SILENT**. Choose devices in **I/O** if needed.
2. Click the keyboard or press **A** for middle C. Use **1–8** to select an instrument. Shift-select or double-click instrument buttons to stack sounds.
3. Open **Disk** and choose **Studio** (001–128), **808 / 909 / LinnDrum** (129–132) or **ASR-10 / Local** (133 onward). Double-click a sound to replace the selected track.
4. To hear the sequencer, choose **Sequence → Demo**, then **F5** to play *Blue Hour*. **F6** stops or continues. Save your work before loading a different bank or a demo.

| Keys | Action |
| --- | --- |
| `A W S E D F T G Y H U J K O L P ;` | Chromatic keys from C4 |
| `C V B N M , . /` | Chromatic keys from C3 |
| `Z` / `X`, Shift, Space | Octave down/up, harder strike, sustain |
| `[` / `]` | Patch selects |
| F5, F6, Shift+F6, F7 | Play, stop/continue, rewind, arm record |
| F8, F9, F12 | Sample, programmable footswitch, panic (silence notes) |
| Ctrl+1 / 2 / 3 / 4 | Panel / Edit / Sequence / Sample |
| Ctrl+S, Ctrl+O, Ctrl+Z | Save, open, undo |
| F1, F10, F11 | Help, hardware-only view, fullscreen |

## Use the panel

Use **F10** to hide the software controls and **F11** to go fullscreen. Choose **150%** in the studio to magnify the panel, then scroll to reach the control you want. Hover for a description. Click the blue display to open the matching editor. **Edit** or **Command**, a page button, and the four arrows give access to parameters or operations. Enter confirms; on most Edit pages it plays the assigned **ENTER PLAYS KEY** at full velocity.

- **Patch selects:** hold `[` and/or `]` while playing, or Shift-click a switch to latch it. To lock a combination for one instrument, hold its patch switches while clicking that track. Repeat to return to LIVE. In HELD mode, the first key played with the switches down remembers the combination; tap and release a switch before the next note to clear it.
- **Layer assignments:** in **Edit → Instrument**, type `0` (patch), `1` (key down) or `2` (key up) on the computer keyboard. Hold the desired patch switches. Left/right chooses a layer, up enables it and down disables it. Esc returns.
- **Performance presets:** hold **Command** and press **Instrument**, release Command, choose 1–8 with the arrows and press Enter to store. Use **Load + Instrument** to recall. Holding Command or Load and pressing a track is a shortcut. With Load steady, the panel's numbered **page** buttons 1–8 recall presets; computer keys `1`–`8` still select tracks. A native bank keeps the presets, including track priority, mix, ranges, transpose, patch mode, volume, MIDI channel, program, pressure and status. Recall can send program and volume changes.
- **Locate:** press **Edit**, then **Seq•Song**. Right selects the bar; Right again selects the beat. In a song with steps, use Right to select the step instead. Up/down or Data Entry sets the destination; **Enter** locates. **F6** continues from there; **F5** starts at the beginning. Set the song's outgoing MIDI number in **Song**, or select the song and go to **Command → Seq•Song → Sequencer Information → Enter → Left**.
- **MIDI:** OMNI listens on all channels, POLY on the base channel and MULTI uses each track's input assignment. MONO A uses the selected stack across eight channels starting at the base channel; MONO B uses the track assignments. In either MONO mode the channel just below the base carries global controllers (16 if the base is 1).

## Drum machines and factory sounds

**129 TR-808 KIT**, **130 TR-909 KIT** and **131 LINNDRUM LM2** contain 77 individual drum hits. Try **A** for kick, **S** for snare, **E** for clap, **T** for closed hat and **U** for open hat. **132 808 BASS** plays the long 808 kick chromatically; try MIDI 31–48. See the [key map, sources and recording credits](docs/Sounds.md).

The ASR-10 was a sampler. [Ensoniq's in-box listing](https://web.archive.org/web/19971009074237/http://www.ensoniq.com/html/asrbox.htm) describes **30 sampled instruments on eight high-density floppies**, not a playable preset ROM. The recordings are separate from the application and repository. To use your own instruments:

1. **Disk → Open / mount** a copy of an Ensoniq disk, then load an instrument. Use **Disk → Write → Instrument** to save an editable `.asri` copy. Existing `.efa` and `.efe` instruments work directly.
2. Put the individual files in `ASR10 Sounds` next to the `ASR10` executable or `ASR10.app`, or in your Music folder (`~/Music/ASR10 Sounds`) if there is no adjacent folder. The adjacent folder takes priority.
3. Relaunch, eject any mounted image, and choose **Disk → ASR-10 / Local**. Files are listed by filename. An optional prefix such as `001_` sets the sort order without appearing in the browser. Only the selected instrument loads into sample RAM.

See the [eight-disk inventory and import limitations](docs/Sounds.md#ensoniq-asr-10-in-box-instruments). A saved bank includes its samples; keep banks with private recordings private too.

## Browse an Ensoniq image

Use **Ctrl+O** to open a copy of an image. **Disk** shows the current folder and the original file numbers, including gaps. Choose **Load into**, highlight an entry, then click **Open folder**, **Load selected** or **Load bank instruments**. **Up** and **Root** move between folders. **Eject** returns to the studio library.

- **Panel:** with Load flashing, type the two-digit disk number or use up/down. Left/right switches between the name and size in 512-byte blocks. Enter opens a directory or loads a bank's instrument map. For an instrument, press Enter, then the destination track (1–8). Slot `00` goes up one level inside folders.
- **Bookmarks:** select an entry and use **Assign selected** for macro 1–28. **Locate** only highlights it. Alternatively, hold Load, type a macro number and release; press Enter before releasing to assign. Save these separately with **Save macros** (`.asrm`). Macro `0` opens Disk and identifies the last macro file; it does not overwrite it.
- **Direct macros:** hold Load, type four digits, release. `1201` locates file `01` in root directory `1`, subdirectory `2`, if present. `1000` enters root directory `1` and highlights **EXIT TO ROOT**; press Enter to return to the root. These numbers are disk addresses, not built-in sounds. The Disk tab also has a **Direct macro** control.
- **Bank import is partial.** Only referenced instruments and copies on this image load. Unreferenced tracks, song, mix and presets remain; the active effect can follow instrument selection in INST mode. A missing or invalid reference cancels the import. Use **Ctrl+Z** to undo a load. **Folder instruments → IMG** creates a new floppy-sized image of that folder's instruments only, not a disk backup.

## Make a sample

For a first take, use **MAIN-OUT** to resample the workstation itself. For a microphone or line input, select the input in **I/O**. **Use headphones before enabling input monitoring** to avoid feedback. Open **Sample** for the direct controls, or press **F8** and follow the panel prompts for the destination instrument, sample context and VU meter. Check the level, press **Enter** to start, play the sound, and use **Cancel/Esc** or **Stop** to end the capture. At the root-key prompt, play the original pitch or press Enter for the displayed default. Cancel at that prompt discards the take.

Use **Edit** to change a wavesample's playback, loop points, key range, pitch, filters, envelopes and modulation. The panel returns to **Edit → Wave** after root assignment. Set **MODE** to LOOP FORWARD to sustain a sample. With **AUTO LOOP FIND** on, the loop arrows move to matching zero crossings; disable it for single-frame moves. Stereo-linked layers use unsnapped pointers. On a sample or loop boundary, Enter copies the address and Esc pastes it onto another boundary. **LOOPPOS** moves the loop without changing its length. **TRANSWAV** moves in whole loop lengths, with MOD AMT setting the jump count.

Save a **bank** to keep instruments, sequences, effects and audio together; render a mixdown or separate buses for use outside the workstation.

## Engine and files

- 16-bit sample storage, up to 16 MB of modeled sample memory. Voice budgets: 31 at 29,762 Hz or 23 at 44,100 Hz. Eight instrument slots, eight layers per instrument and up to 127 wavesamples per instrument.
- 50 effect programs plus 12 for 44.1 kHz, with four editable variations. These are software interpretations of the algorithms, not the original ESP code. The ASR-10 manual describes ROM **effects**; playable instruments load into sample memory. The included studio bank is not a conversion of an OEM waveform ROM.
- 80 sequence locations at 96 PPQ, eight instrument tracks, eight song overlay tracks, 99 song steps and audio tracks A/B. Offline rendering supports the main bus and three auxiliary buses.
- Native project formats: `.asrbank` (bank), `.asri` (instrument), `.asrq` (sequence), `.asrs` (song), `.asrf` (effect), `.asrg` (global settings), `.asrm` (macro locations). Keep native banks as masters. Native format v5 reads v1–4 with defaults for missing fields. Save a new copy for use with this build; older builds cannot read v5.
- Audio: mono/stereo WAV, AIFF and FLAC. MIDI file and SysEx tools are also available.
- **Experimental interchange:** Ensoniq EFA/EFE/INS, wrapped EDA/EDE/GKH floppies and raw Ensoniq IMG/DSK/EDM/ISO/HDA volumes. ISO and HDA are filename conventions here, not support for ISO 9660 or partitioned drives. Wrapped input is limited to 4 MiB; raw images use 512-byte sectors and up to 24-bit block addresses. Work on copies. A successful round trip within this program does not guarantee compatibility with hardware or preservation of every disk object.

## Build and check

### Apple Silicon macOS

Build on the Mac itself (macOS 15+ recommended). No GitHub Actions, cloud runner or GitHub login is needed with the **ASR10-Mac.zip** kit. The source stays on your Mac; the first setup needs internet access for dependencies.

1. Transfer **ASR10-Mac.zip** to the Mac and double-click it to extract the whole folder. Do not run the builder by itself.
2. Double-click **Build Mac.command**. If the Apple Command Line Tools or [Apple Silicon Homebrew](https://brew.sh/) are missing, follow the message in Terminal, finish setup and run the builder again.
3. Review any missing packages (CMake, pkgconf, audio libraries and Qt). Type `y` and press Return to let Homebrew install them, or press Return alone to cancel.
4. After compilation, tests and a UI startup check, Finder selects **build-mac/ASR10.app**. Double-click the app to play. On subsequent launches just open the app. Keep Homebrew and its libraries installed; this copy is for this Mac.

To run from Terminal instead, open Terminal in the extracted folder and run `bash "Build Mac.command"`. The build log is **build-mac/build.log**. If using an existing Qt 6.11+ macOS SDK with Multimedia and Shader Tools, run `QT_ROOT_DIR="$HOME/Qt/6.11.3/macos" bash "Build Mac.command"` with your own SDK path. If Homebrew Qt is older than 6.11, update the Qt packages before rebuilding.

**Optional portable image:** after the local build passes, run `cmake --build build-mac --target dmg` from the extracted folder with Python 3.9+ and `macdeployqt` available. This stages a separate app, audits bundled libraries, verifies the ad-hoc signature, checks UI startup and creates **build-mac/ASR10-arm64.dmg** and its SHA-256 checksum. The original app is left intact even if packaging fails. The image is not Developer ID signed or notarized; see [Apple's guidance](https://support.apple.com/en-us/102445). The automated checks do not test physical audio or MIDI devices.

In **I/O**, select Core Audio devices and CoreMIDI sources/destinations, or use **ASR-10 In** and **ASR-10 Out** from a DAW. Microphone permission is requested on first external input use, not for playback or MAIN-OUT. After granting it, retry sampling or monitoring. If denied, review **System Settings → Privacy & Security → Microphone**. Test monitoring at low volume with headphones. To check MIDI, send notes and CC 70 from a separate MIDI application and monitor output on a different port to avoid feedback.

### Linux

Linux build requirements: CMake 3.22+, a C++20 compiler, Qt 6.11+ (Core, Gui, Quick, QuickControls2, Quick Dialogs, DBus, Concurrent, Multimedia and Test), pkg-config, ALSA, libsamplerate, libsndfile and Rubber Band development files.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/ASR10
```

Run `ctest --test-dir build --output-on-failure` for the standard checks, including the MIDI packet conversion used by the Mac backend. The full local run also exercises live audio, capture and a recorded speech file. Start at low volume; substitute an existing mono WAV if the ALSA example is unavailable.

```sh
ASR_LIVE=1 ASR_CAPTURE=1 ASR_TEST_SAMPLE=/usr/share/sounds/alsa/Front_Center.wav \
  ctest --test-dir build --output-on-failure
```

Checks cover playing and routing, glide and pedal behavior, mono-channel controllers, patch selection, loop-point editing and modulation, capture, sample import and resampling, effect responses, both panel views, keyboard interaction, arrangement, recording, presets and macros, bank save/reload, MIDI files, mixdown, disk self-round-trips and a synthetic nested volume with fragmented data, bank references and invalid chains. Live MAIN-OUT capture tests the internal signal path, not an external microphone, MIDI controller or physical ASR-10.

## Fidelity and references

The supplied **Ensoniq ASR-10 Musician's Manual** is the reference for the panel, operating procedures and limits. The PDF is not redistributed here. See the [source audit and compatibility notes](docs/Fidelity.md) for page references, online sources, MIDI numbering, storage limits and what the tests establish.

This is an independent playable implementation, not firmware emulation. The 128 studio sounds and DSP are original; the panel is drawn in code, without bundling the reference photos. No proprietary firmware, Ensoniq factory recordings, physical floppy/SCSI subsystem or DI-10 hardware is bundled. Exact sound, timing, peripheral behavior and interchange with a hardware unit have not been verified.
