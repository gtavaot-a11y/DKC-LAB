# DKC CHORDS — Audio → MIDI + Chords

Put **DKC CHORDS** on any audio track (piano, guitar, a sample, a full loop) and it:

- turns what it hears into **polyphonic MIDI notes** in real time,
- shows the **chord name** live (C, Am7, Fmaj7, G/B, Bdim, sus, 9ths…) plus the **song key**,
- can play the chord itself as **clean MIDI chord voicings** (with an optional bass note) to drive any synth,
- records a take you can **drag straight into the FL Studio piano roll** — chord names come along as markers.

![formats](https://img.shields.io/badge/format-VST3%20%7C%20AU-00e5a8) ![os](https://img.shields.io/badge/Windows%20%7C%20macOS%20%7C%20Linux-x64%20%2F%20arm64-0b0d12)

## Download

Every push builds the plugin on GitHub Actions — open the **Actions** tab → *Build DKC CHORDS* → latest run → **Artifacts**.
Pushing a tag like `chords-v1.0.0` also publishes a **Release** with:

| File | For |
|---|---|
| `DKC-CHORDS-Windows-VST3.zip` | FL Studio, Ableton, Reaper… on Windows (64-bit) |
| `DKC-CHORDS-macOS-VST3.zip` / `DKC-CHORDS-macOS-AU.zip` | FL Studio / Ableton / Logic on Mac (Intel + Apple Silicon) |
| `DKC-CHORDS-Linux-VST3.zip` | Bitwig / Reaper on Linux |

## Install (Windows)

1. Unzip `DKC-CHORDS-Windows-VST3.zip`.
2. Copy the **`DKC CHORDS.vst3`** folder into `C:\Program Files\Common Files\VST3\`.
3. FL Studio: **Options → Manage plugins → Find installed plugins**, star *DKC CHORDS*.

Mac: unzip into `~/Library/Audio/Plug-Ins/VST3/` (or `Components/` for the AU). The build is ad-hoc signed — if macOS blocks it,
run `xattr -dr com.apple.quarantine "~/Library/Audio/Plug-Ins/VST3/DKC CHORDS.vst3"`.

## Use it in FL Studio

**See the chords of a song / sample**

Load DKC CHORDS as an effect on the mixer track of the audio. Press play. The chord, its notes, the key and the
progression appear live.

**Play a synth from the audio**

1. In DKC CHORDS: gear icon (wrapper settings) → **MIDI → Output port** → e.g. **1**.
2. On your synth: **MIDI input port** = the same number (VST: gear → MIDI → Input port; FL synths: Channel settings → wrench tab → Port).
3. Pick **OUTPUT**: *Notes* (what's played), *Chords* (clean chord voicing) or *Notes + Chords* (chords go on the next MIDI channel).

**Turn audio into a MIDI pattern**

Press **● REC**, play the audio, press **■ STOP**, then drag the **DRAG MIDI** bar onto the piano roll / playlist,
or **SAVE .MID**. Notes are written at the project tempo with the detection delay removed; chord names are MIDI markers.

## Controls

| Control | What it does |
|---|---|
| **Gate** | Input level (dB) below which nothing is detected. |
| **Sensitivity** | Higher finds quieter notes inside dense chords; lower = only the strongest notes (cleaner). |
| **Note Len** | How long a pitch must last before a note fires. |
| **Release** | How long a note must be gone before Note Off. |
| **Chord Hold** | A new chord must be stable this long before it is shown/sent — raise it for busy mixes. |
| **Max Notes** | Maximum simultaneous notes detected. |
| **Transpose / Velocity** | Shift output; fixed velocity when *Dynamic Vel* is off (otherwise follows loudness). |
| **Output** | Notes / Chords / Notes + Chords. |
| **Chords** | Chord vocabulary: *Triads* (maj, min, dim, aug, sus, 5), *7ths* (+7, maj7, m7, m7b5, dim7, 6, 7sus4), *Extended* (+add9, 9, maj9, m9, mMaj7). |
| **Chord Oct** | Octave the chord voicing is played in. **Chord Bass** adds the root (or slash bass) an octave lower. |
| **Audio Thru** | Pass the audio through (off = only the MIDI-driven synth is heard). |

## How it works

All analysis is in [`Source/ChordEngine.h`](Source/ChordEngine.h) (plain C++17, no framework):

1. ~186 ms Hann-windowed FFT every ~21 ms; spectral peaks with parabolic interpolation.
2. **Multi-pitch estimation**: candidate notes are scored by the sum of their harmonics; the best one is taken,
   its harmonics are subtracted (with a spectral-smoothness rule so shared partials survive), and the loop repeats.
3. Per-note state machine (min length, release, re-strike detection) → MIDI notes.
4. Detected notes → 12-bin **chroma** → matched against chord templates for all 12 roots; the lowest note decides
   inversions (C/E). A chord must win for *Chord Hold* ms before it changes.
5. Long-term chroma is correlated with Krumhansl–Kessler profiles → **key**.

It works best on harmonic material (keys, guitar, pads, stems). Drums and heavy distortion confuse it —
on a full mix, try a bus without drums or raise *Chord Hold*.

`test/engine_test.cpp` synthesizes a piano progression (C, Am, F, G7, Dm7, C/E, Ebmaj7, Bdim) at 44.1/48/96 kHz
and checks every chord; CI runs it before building.

## Build from source

```bash
cd chords
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target DKCChords_VST3
```

Built with [JUCE](https://juce.com) 8 (GPLv3 / commercial licence).
