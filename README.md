# BF-50 Plexi

A VST3 / AU guitar amplifier plugin. It is a component-level circuit model of a mid-1960s
"black flag" 50 W plexi head (JTM50 era, the amp family behind the classic AC/DC rhythm sound).
It also includes a cabinet IR loader, oversampling, a noise gate, a stereo doubler and a chromatic tuner.

> Independent project, not affiliated with or endorsed by Marshall Amplification. Product names
> are used only to describe the circuit that was modelled.

## Signal flow (as in the real amp)

```
Guitar ─► 68k ─► V1a ECC83 (High Treble)  100k / 820R+250uF ─┐
       └► 68k ─► V1b ECC83 (Normal)       100k / 820R+250uF ─┤   (input jack: High Treble, Normal, or jumpered)
                                                               ▼
         0.022u ─► Loudness I 1M(A) ║ 500p bright cap ─► 470k ║ 470p ─┐
         0.022u ─► Loudness II 1M(A) ─────────────────────► 470k ─────┤
                                                                       ▼
                          V2a ECC83 100k / 820R unbypassed (grid conduction loads the network)
                                       ▼ direct coupled
                          V2b cathode follower, 100k cathode
                                       ▼
         TMB tone stack: Treble 250k, Bass 1M, Middle 25k, 33k slope, 470p / 22n / 22n
                                       ▼ 0.022u / 1M (PI input blocking)
         Long-tailed-pair phase inverter ECC83: 82k / 100k plates, 470R + 10k tail
                                       ▼ 0.022u / 220k bias feeds, 5.6k grid stoppers
         2 x EL34 push-pull, fixed bias (~35 mA), 3.4k:16R OT, reactive 4x12 load
                                       ▼
         Global NFB 27k / 4.7k with the Presence network (5k + 0.1u)
         Solid-state-rectified supply with sag (460 V B+, feeds preamp / PI rails)
```

### How it's modelled

- **Tubes**: Koren equations. The 12AX7 is tabulated in 2-D (Vpk, Vgk) with exact interpolant
  derivatives. For the EL34, the screen-voltage scaling lets the pentode collapse to a 1-D table
  times atan(Vpk), so screen sag is exact.
- **Every triode stage** is solved each sample with a bracketed Newton solver. The solve includes
  plate and cathode resistors, the trapezoidal cathode-bypass capacitor and grid conduction through
  the real source impedance. Blocking distortion and bias shift therefore emerge naturally.
- **Volume / bright / mixer network** is a 7-node modified nodal analysis (MNA) model. It is
  re-inverted whenever a pot moves, and V2a's grid current is fed back into it.
- **Tone stack**: the exact 3rd-order transfer function from component values (Yeh), bilinear-transformed.
- **Phase inverter**: a nested Newton solve on the shared cathode. Its output impedance is
  dynamic, which matters for power-tube grid blocking.
- **Power amp + negative feedback**: the whole PI → power → OT → feedback loop is solved
  implicitly per sample, using a bracketed secant on the feedback node. It has no unit delay, so
  it is stable at any oversampling setting. The speaker load is reactive (resonance + voice-coil
  inductance), so the presence and feedback interaction behaves like the real amp.
- **Oversampling**: 1x / 2x / 4x / 8x polyphase IIR. The latency is reported to the host. The
  whole nonlinear circuit runs at the oversampled rate.

## Amp models

Pick the model with the selector above the amp head (parameter "Amp Model").

| | BF-50 (1966 black flag, 50 W) | SB-100 (1967 Super Bass, 100 W) |
|---|---|---|
| V1 cathode | 820R / 250uF per half | shared 820R / 250uF |
| V2a cathode | 820R, unbypassed | 820R, unbypassed |
| Bright cap (Loudness I) | 500p | none |
| Mixer treble cap | 470p | 500p |
| Tone stack slope / treble cap | 33k / 470p | 56k / 250p |
| PI to power-grid coupling | 22nF | 0.1uF |
| Output tubes / OT primary | 2 x EL34 / 3.4k | 4 x EL34 / 1.75k |
| Supply | 50uF, moderate sag | 50uF, about 80 V sag when cranked |
| Negative feedback | 27k | **27k (stock) or 47k (switch)** |

The SB-100 has a **NEG. FEEDBACK** switch above the head. 27k is stock; 47k is the common mod that
lowers the feedback, which gives more gain and grit and slightly looser lows. The switch changes the
feedback divider in real time, without clicks. Changing the amp model rebuilds the circuit and fades
the output back in over a few milliseconds.

Original units varied between production runs; the values above are typical for each model.

## Features

- Front panel: Presence, Bass, Middle, Treble, Loudness I (High Treble), Loudness II (Normal),
  Mains and Standby. Click the input jacks to repatch: High Treble, Normal, or jumpered.
- Header: Input gain, Noise gate, Oversampling, Input mode (mono / stereo sum), Doubler + Spread,
  Presets (factory + user save / delete / browse), Output.
- Cab page: load your own IRs (WAV / AIFF / FLAC) by button or drag-and-drop, step through IRs
  in the same folder, built-in 4x12 IR, low/high cut, level, IR envelope and frequency-response display.
  The IR path is saved with the session.
- Tuner: YIN pitch detection, cents needle, A4 reference 430–450 Hz, optional output mute.
- The UI scales freely, keeping its aspect ratio.

## Building

The JUCE 8.0.4 checkout is in `JUCE/`. If it's missing, CMake fetches it automatically.

### Windows (VST3 + Standalone)
Requirements: **Visual Studio 2022** (or Build Tools) with the *Desktop development with C++*
workload, including a **Windows 10/11 SDK**, plus **CMake 3.22+**.

```powershell
.\build.ps1            # Release build
.\build.ps1 -Install   # also copy to C:\Program Files\Common Files\VST3 (admin)
```

### macOS (AU + VST3 + Standalone)
```bash
./build_mac.sh
```
AU builds only on macOS (Apple's Audio Unit SDK). `CMakeLists.txt` enables the AU format automatically there.

### Cloud builds (GitHub Actions)
`.github/workflows/build.yml` builds on every push, on every pull request, or when run manually
from the Actions tab:
- **macOS** (universal arm64 + x86_64): AU, VST3 and Standalone. The AU is checked with Apple's `auval`.
- **Windows x64**: VST3 and Standalone.

Download the zips from the run's **Artifacts** section. If you push a tag such as `v1.0.0`, the
zips are also attached to a GitHub Release. CI fetches JUCE itself; the local `JUCE/` folder is git-ignored.

Mac builds from CI aren't notarized, so remove the download quarantine after unzipping:
`xattr -dr com.apple.quarantine "BF-50 Plexi.component"`.

## Calibration notes

- 0 dBFS at the plugin input = 1.5 V peak at the amp's input jack, so a typical DI peaking around
  −12 dBFS drives it like a humbucker. Use **Input** to match your interface.
- The amp's output is speaker voltage scaled by 1/40 before the cab.
- Recommended oversampling is 4x. Use 8x for offline rendering, and 1x / 2x for low CPU.
