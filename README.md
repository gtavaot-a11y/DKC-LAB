# DKC LAB — Voice → MIDI

Sing, hum or beatbox a melody into your mic and **DKC LAB** turns it into MIDI notes in real time.
Use it to play any synth with your voice, or record a take and drag it straight into the FL Studio piano roll.

> **New:** [**DKC CHORDS**](chords/) — polyphonic audio → MIDI with live chord + key detection, in the `chords/` folder.

![formats](https://img.shields.io/badge/format-VST3%20%7C%20AU-00e5a8) ![os](https://img.shields.io/badge/Windows%20%7C%20macOS-x64%20%2F%20arm64-0b0d12)

## Download

Go to **[Releases](../../releases)** and download:

| File | For |
|---|---|
| `DKC-LAB-Windows-VST3.zip` | FL Studio on Windows (64-bit) |
| `DKC-LAB-macOS-VST3.zip` / `DKC-LAB-macOS-AU.zip` | FL Studio / Logic on Mac |

## Install (Windows)

1. Unzip `DKC-LAB-Windows-VST3.zip`.
2. Copy the **`DKC LAB.vst3`** folder into `C:\Program Files\Common Files\VST3\`.
3. In FL Studio: **Options → Manage plugins → Find installed plugins**, then tick the star next to *DKC LAB* so it shows in your effects list.

## Use it in FL Studio

**Play a synth with your voice live**

1. Open the **Mixer**, select a free insert track and set its audio input (top-right dropdown) to your microphone.
2. Load **DKC LAB** in an effect slot on that track.
3. In the DKC LAB window, click the gear icon (wrapper settings) → **MIDI → Output port** → set it to e.g. **1**.
4. Load a synth in the Channel Rack. Set the synth's **MIDI input port** to the same number
   (VST synths: gear icon → MIDI → Input port; FL native synths: Channel settings → Miscellaneous/wrench tab → Port).
5. Sing. The synth plays what you sing.

**Turn a vocal take into a MIDI pattern**

1. Press **● REC** in DKC LAB, sing your idea, press **■ STOP**.
2. Grab the **DRAG MIDI** bar and drop it onto the Piano roll or Playlist — or use **SAVE .MID**.
   The take is written at your project tempo, starting at the first note.

Tip: use the *FL Studio ASIO* driver with a small buffer (≈256 samples) for the tightest response.

## Controls

| Control | What it does |
|---|---|
| **Gate** | Input level (dB) below which nothing triggers. Raise it if room noise makes notes. |
| **Sensitivity** | How easily pitch is accepted. Lower = stricter (fewer wrong notes), higher = catches breathy singing. |
| **Note Len** | How long a pitch must hold before a note fires. Higher = cleaner, lower = faster. |
| **Release** | Silence needed before the note ends. |
| **Stability** | Extra cents needed to jump to a new note — stops vibrato from flickering between notes. |
| **Transpose / Octave** | Shift the MIDI output. |
| **Velocity** | Fixed velocity (when *Dynamic Vel* is off). *Dynamic Vel* follows how loud you sing. |
| **Key / Scale** | Snap notes to a scale (Major, Minor, Pentatonics, Blues, Dorian, Phrygian Dom…). |
| **MIDI CH** | Output MIDI channel. |
| **Pitch Bend** | Sends pitch bend to follow slides and vibrato (set the synth's bend range to 2 semitones). |
| **Voice Thru** | Let your dry voice pass through. Off = only the synth is heard. |

## How it works

Input is low-passed and decimated to ~11 kHz, then analysed every ~6 ms with the
[YIN](http://audition.ens.fr/adc/pdf/2002_JASA_YIN.pdf) pitch algorithm (55 Hz – 1.4 kHz).
A median filter removes octave blips, the pitch is snapped to the chosen scale, and a note state machine
with hysteresis, minimum length and release time decides when to send Note On / Note Off.
The engine lives in [`Source/VoiceEngine.h`](Source/VoiceEngine.h) and has no framework dependency.

## Build from source

Requires CMake ≥ 3.22 and a C++17 compiler. JUCE 8 is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target DKCLab_VST3
```

Pushing a tag like `v1.0.0` makes GitHub Actions build Windows + macOS and publish a Release.

Built with [JUCE](https://juce.com) (GPLv3 / commercial licence).
