# ASR-10 source audit and compatibility notes

The supplied *Ensoniq ASR-10 Musician’s Manual* describes the instrument's controls and messages. Page references below are **one-based PDF pages**, not the section-relative numbers printed in the footer. The manual is the behavioral reference; disk-format notes and independent tools help interpret bytes on disk. Neither the notes nor a successful software round trip establish hardware compatibility.

## Panel and performance

| Manual pages | What to try | Implementation boundary |
| --- | --- | --- |
| 65–66, 68 | Assign and recall a macro, dial `1201`, use `1000` then Enter, or browse by file number. | Direct dialing locates instruments, not banks. The first two digits are directory slots, not list positions. `x000` enters directory `x` with its parent selected. Ordinary bookmarks use the volume label when available and numbered paths. `.asrm` is a local format, not an Ensoniq macro file. |
| 72–74 | Store a performance preset, alter track selection and MIDI settings, then recall it. | Eight presets are part of the native bank. They refer to the current track contents; recalling a preset does not restore a replaced sample. |
| 75–80 | Edit the four switch combinations, key-down and key-up layers, MIDI output channel, program, pressure and status. | The editor and panel share layer masks. Computer digits select tracks in steady Load; panel page digits recall presets there. |
| 283–284, 288 | Select a bar/beat or song step, confirm GOTO, then use Stop/Continue. Edit the song number on Sequencer Information. | Step location includes repetitions of earlier steps. The internal timeline uses 96 ticks per quarter. |
| 317 | Select a bank file with Enter. | The hardware can request other disks and load more than instruments. This implementation restores **only the same-volume instrument map**. Save a native `.asrbank` for a full project. |

## MIDI mapping

The manual (pp. 47–52, 354–355, 382–383) uses **1–128** for displayed program changes. A MIDI program byte is **0–127**. Song Select values are already **0–127**; do not subtract one from those.

| Receive mode | Displayed programs | Wire values | Action when program reception is enabled |
| --- | --- | --- | --- |
| OMNI, POLY, MONO A | 1–8 / 9–16 / 17–24 | 0–7 / 8–15 / 16–23 | Select or deselect tracks / stack tracks / recall presets. MONO A accepts programs on the base channel only. |
| MULTI, MONO B | 1 | 0 | Go to the parent of the current directory in Load mode. |
| MULTI, MONO B | 2–39 | 1–38 | In Load mode, resolve the literal slot on the mounted disk. The first matching track input channel supplies the single-instrument destination. A folder opens; a bank uses its own map. |
| MULTI, MONO B | 101–128 | 100–127 | Invoke macro 0–27. Macro 28 is available locally but has no program byte in this range. |

- **CC 70:** 0–31 = neither switch, 32–63 = right, 64–95 = left, 96–127 = both. Outgoing representative values are 0, 32, 64 and 127. Standard MIDI file export inserts a switch change before a note when needed; import retains the controller event and associates its state with subsequent notes. See also the [mirrored manual's MIDI applications section](https://www.yumpu.com/en/document/view/46506447/asr-10-operators-manual-mpcstoragesolution/355).
- **Registered parameters:** CC 100/101 select the parameter and CC 6/38 carry the data. RPN 0 is a 0–12 semitone bend range here. RPN 1 uses the manual's eight-bit tuning convention: seven high bits via CC 6, low bit via bit 6 of CC 38. The workstation converts to its integer −99…+99 setting, so this is not a lossless 14-bit tuning store. Reference: [MIDI Association control change table](https://midi.org/midi-1-0-control-change-messages).
- **Position and song number:** F2 Song Position Pointer units are six MIDI clocks, or 24 local ticks. Incoming position does not require external clock mode. GOTO sends F2 for positions in range. F3 Song Select is **outgoing**, on song load or selection if enabled, not a remote file loader. Reference: [MIDI Association message summary](https://midi.org/summary-of-midi-1-0-messages).

## Disk sources and interpretation

- Gary Giebler, [*Ensoniq Floppy Diskette Formats*](https://deepsonic.ch/deep/docs_manuals/ensoniq_floppy_diskette_formats.pdf): device ID and logical block count, 39 directory records of 26 bytes, `DR` and `FB` signatures, type 8 parent entries and 170 three-byte allocation pointers per FAT sector. Slot numbers survive filtering; a file at 07 stays at 07 even if slots 01–06 are empty.
- [EpsLinNeo, EpsLin v1.53 source](https://github.com/handsthatstrike/EpsLinNeo/blob/master/EpsLin_v1.53.c): `MakeID_Block`, directory and allocation layout, bank types 4/23/30 and path records. The reader interprets 16-byte older records and 28-byte ASR records, follows directory numbers and resolves references to copies of other tracks before committing the bank.
- [ensoniqfs](https://github.com/thoralt/ensoniqfs): independent filesystem and reference-based bank descriptions. [epstool](https://github.com/mikewolak/epstool) and [Ensoniq disk format notes](https://old-file-viewer.bobpritchett.com/docs/ensoniq-disk-format) provide additional context for image and instrument interchange. These are implementation references, not a manufacturer guarantee for every format variant.

Raw volumes are opened read-only and read by sector. The maximum is 2²⁴ × 512 bytes (8 GiB); wrapped floppy inputs are unpacked in memory and limited to 4 MiB. Directory traversal is limited to 16 levels and uses the actual ancestry for **Exit**, not an untrusted on-disk parent pointer. The browser lists directories, type 3 instruments and supported bank references, not arbitrary disk objects. Copies, missing files, mismatched nonempty labels and loops are checked before committing the instrument map. A disk label is not a unique disk identifier.

**Folder instruments → IMG** repacks the immediate folder's instruments into a new floppy layout. It does not preserve source slot numbers, directory structure, system tracks or references. Never use it as archival imaging. There is no raw-device, physical SCSI or floppy access, partition parser, ISO 9660 browser, multi-volume prompt or OEM bank writer.

## What is verified

`tests/instrument.cpp` exercises live internal resampling, UI navigation, the software voice engine, native persistence and MIDI event handling. The disk fixture creates a temporary 12,000-sector image with nested folders, sparse slots, a fragmented instrument ending at the last sector, three bank record types, a bad copy and circular paths. It checks panel and MIDI selection, undo and failed loads. These are synthetic cases, not tests on commercial media. The [README](../README.md#build-and-check) gives the test command.

The [sampled library](Sounds.md) tests render the drum keys and aliases, check hat choking and reload native instrument saves. A synthetic indexed instrument checks a linked sample, a sparse layer, loop addresses, PCM, rate and malformed references. With the separate 30-file in-box set installed in disk order, run `ASR_TEST_INBOX=1 ctest --test-dir build --output-on-failure` to also render middle C and verify native saves for each local instrument.

No original hardware, external MIDI loopback, physical disk drive or firmware was used to validate the results. DSP sound, timing, all parameter conversions and full manual coverage remain unverified.
