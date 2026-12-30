# Sound library

## Ensoniq ASR-10 in-box instruments

Ensoniq's [1997 in-box listing](https://web.archive.org/web/19971009074237/http://www.ensoniq.com/html/asrbox.htm) describes the ASR-10 and ASR-10 Rack set: **30 instruments on eight HD disks**. The [manufacturer's archive](https://web.archive.org/web/19971009063620/http://www.ensoniq.com/html/binary.htm) listed the disk files for users. This is a documented bundle, not a claim that every production year or regional package was identical. The instrument names below follow the disk labels, including their abbreviations. Numbers assume only this set is installed, in disk order.

| Disk | Library | Instruments |
| --- | --- | --- |
| AD-001 | 133–134 | GRND PIANO 1, REVELATION |
| AD-002 | 135–136 | ORCH STRINGS, ASR FLUTE |
| AD-003 | 137–139 | ROADS KEYS 2, CLEAN GUITAR, PERCUSSION 1 |
| AD-004 | 140–142 | FRENCH HORNS, AIR CHOIR, ROADS KEYS 1 |
| AD-005 | 143–148 | TENOR SAX, MUTED TRMPET, ASR ORGAN, JAZZ BASS, SOLITUDE, MIST |
| AD-006 | 149–153 | STEEL STRING, NYLON GTR 1, SLAP BASS, REZ BASS 1, ELECTRC BASS |
| AD-007 | 154 | STEREO DRUMS |
| AD-008 | 155–162 | DEMO-KIT-ASR, VERSA BASS, DEMO PERCS, DEMO SYNTH, DEMO FLUTE, DEMO P5-B3, DEMO EFFECTS, ASR LEAD GTR |

The private local set uses type 3 instrument data only: the Ensoniq media for AD-001/002/004/006/007 and [archived disk images](https://archive.org/details/ensoniq-asr-10-essential-sound-disk-demos) for AD-003/005/008. The AD-008 names beginning with “DEMO” are individual playable instruments, **not** performances. No factory songs, sequences, demo recordings or operating system are part of this set. The original recordings are not licensed here for redistribution and are not included in the source or application. Use only media you have the right to use. See [local installation](../README.md#drum-machines-and-factory-sounds).

The importer reads the indexed keyboard zones, velocity ranges, patch masks, linked sample data, sample rates, tuning, pan, amplitude breakpoints and playback pointers. Try `[` and `]` for alternate layer combinations. Transwave movement is approximated with whole-frame wheel shifts. The software does not run Ensoniq DSP code or reproduce every filter, pitch table, modulation route, envelope curve or effect. Keep your original files. Format reference: [asrepstool's EFE reader](https://github.com/alfnot/asrepstool/blob/main/asrepstool/efe.py).

## Drum machines

The three kits use 77 isolated one-shots, not loops or patterns. They share a core mapping on MIDI 35–58, repeated two octaves higher on 59–82 using the same sample memory. LinnDrum adds five hits on 84–88. **A W S E D F T G Y H U J K O L P ;** play 60–76 by default. Hits ring after a short tap; playing another hat cuts the previous hat. The **808 BASS** instrument retunes the long BD5010 kick close to G1 (MIDI 31) and follows the keyboard, with note-off release.

### Credits and licenses

- **129 TR-808 KIT / 132 808 BASS:** Michael Fischer, [TR-808 recordings](https://github.com/tidalcycles/sounds-tr808-fischer/tree/85fbecf1bec32553395625ea659e2a56dfd7c0e1), [CC0](https://creativecommons.org/publicdomain/zero/1.0/).
- **130 TR-909 KIT:** [TR-909 JGB](https://freesound.org/people/altemark/packs/1643/), recorded by Janne G:son Berg (2005), edited by altemark (2006), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The 23 linked hits below were verified against the [mirror's source and checksum manifest](https://raw.githubusercontent.com/Electro-Dig/tr909-replica/3d1a8f1ee7656e50860664e9b6a27230e06cc664/public/audio-jgb/manifest.json). Retain attribution and license information when sharing them.
- **TR-909 crash:** [3nderium, sound 743638](https://freesound.org/people/3nderium/sounds/743638/), [CC0](https://creativecommons.org/publicdomain/zero/1.0/), decoded from Ogg.
- **131 LINNDRUM LM2:** [Oramics Sampled, LinnDrum LM-2](https://oramics.github.io/sampled/DM/LM-2/), marked public domain; [source files](https://github.com/oramics/sampled/tree/84d3405e107ad52986e7ca99af6a4ed3efe205de/DM/LM-2/samples).

Changes: converted to native `.asri` instruments with mono 44.1 kHz 16-bit PCM, assigned keys, output levels, envelopes and a shared hi-hat choke layer. No endorsement by any manufacturer, author or archive is implied.

### Hit map

| MIDI | 808 | 909 | LinnDrum |
| --- | --- | --- | --- |
| 35 / 59 | BD2500 | [bd32](https://freesound.org/s/26518/) | kick-alt |
| 36 / 60 | BD5010 | [bd12](https://freesound.org/s/26498/) | kick |
| 37 / 61 | RS | [rs02](https://freesound.org/s/26671/) | stick-m |
| 38 / 62 | SD5050 | [sn05](https://freesound.org/s/26678/) | snare-m |
| 39 / 63 | CP | [clp07](https://freesound.org/s/26558/) | clap |
| 40 / 64 | SD7510 | [sn25](https://freesound.org/s/26698/) | snare-h |
| 41 / 65 | LT25 | [lt02](https://freesound.org/s/26597/) | tom-ll |
| 42 / 66 | CH | [ch03](https://freesound.org/s/26522/) | hihat-closed |
| 43 / 67 | LT75 | [lt16](https://freesound.org/s/26611/) | tom-l |
| 44 / 68 | OH25 | [ch28](https://freesound.org/s/26547/) | hihat-closed-short |
| 45 / 69 | MT25 | [mt02](https://freesound.org/s/26621/) | tom-m |
| 46 / 70 | OH75 | [oh06](https://freesound.org/s/26648/) | hihat-open |
| 47 / 71 | MT75 | [mt16](https://freesound.org/s/26635/) | tom-h |
| 48 / 72 | HT25 | [ht06](https://freesound.org/s/26579/) | tom-hh |
| 49 / 73 | CY5050 | crash | crash |
| 50 / 74 | HT75 | [ht19](https://freesound.org/s/26592/) | snare-l |
| 51 / 75 | CY1010 | [ride04](https://freesound.org/s/26661/) | ride |
| 52 / 76 | CL | [ride10](https://freesound.org/s/26667/) | tamb |
| 53 / 77 | CB | [rs04](https://freesound.org/s/26673/) | cabasa |
| 54 / 78 | MC50 | [clp15](https://freesound.org/s/26566/) | cowb |
| 55 / 79 | HC50 | [bd03](https://freesound.org/s/26488/) | conga-l |
| 56 / 80 | LC50 | [oh13](https://freesound.org/s/26655/) | conga-m |
| 57 / 81 | MA | [sn34](https://freesound.org/s/26707/) | conga-h |
| 58 / 82 | BD7575 | [bd22](https://freesound.org/s/26508/) | hihat-closed-long |
| 84 | — | — | stick-l |
| 85 | — | — | stick-h |
| 86 | — | — | conga-ll |
| 87 | — | — | conga-lll |
| 88 | — | — | conga-hh |
