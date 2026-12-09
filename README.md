# Magma Delay

A variable-speed tape delay with an audio-reactive lava lamp, built with JUCE 8 (VST3, AU on macOS, Standalone).
Free and open source (AGPL-3.0-or-later).

**Download:** [latest release](https://github.com/LexLongcoding/MagmaDelay/releases/latest) for Windows, macOS and Linux
· **Manual:** [MagmaDelay-User-Manual.pdf](docs/MagmaDelay-User-Manual.pdf)

The delay core follows the **orange / "analog" flavour of the Delay mode in the Warps Parasite firmware**:

- A tape loop with a write head and a read head. Long delays slow the tape down instead of growing the buffer, so the signal gets grittier and darker as the time goes up, as it does on Warps. Turning the time knob glides the heads, which bends the pitch like a real tape machine.
- Feedback path, as on Warps: hiss → ~77 Hz high-pass → low-pass whose cutoff tracks the feedback amount (darker repeats at low feedback, brighter as it climbs) → `fb·(2−fb)·1.1` gain curve → biased soft saturation (`SoftLimit(x·g + 0.1)`).
- The feedback knob is rescaled so the loop only runs away into the saturator above ~92%. On Warps it starts self-oscillating at ~70% of the knob.

![Magma Delay](docs/images/full_hot.png)

## Controls

**Tape Echo panel**

| Control | What it does |
|---|---|
| Time | 5 ms – 4 s. Past 1.2 s the tape slows down (Warps-style degradation). |
| Sync + division | Locks time to host tempo (1 bar … 1/32, dotted and triplet values). |
| Feedback | Repeats, with tape filtering and saturation in the loop. |
| Mix | Equal-power dry/wet. |
| Tape | Saturation drive, 0 to +24 dB into the tape. At 0 it matches Warps' gentle default. The wet signal gets auto-makeup, so the result sounds denser rather than just louder. |
| Lo-Fi | Drops the tape to 14 kHz with sample-and-hold heads, 9-bit tape, no anti-aliasing, a narrower band (220 Hz – 4.2 kHz), more hiss, and seasick wow and flutter. Switching it audibly slows the tape down and speeds it back up. |
| Output | −24 to +12 dB. |

**Modulation panel**

| Control | What it does |
|---|---|
| Rate / Sync + division | Free 0.02–20 Hz, or locked to the host transport (phase follows the song position, 8 bars … 1/32). |
| Shape | Sine, Triangle, Ramp, Square, S & H, Drift (smooth random). |
| > Time, > Feedback, > Mix, > Tape | Bipolar LFO amount for each target. Time modulation is ±1 octave of delay time at full depth, which gives tape-warble pitch movement. |

Knobs being modulated show a thin white ring and a dot at their live value.

## The lava lamp

- **Input level** heats the wax. Blobs move faster and the colours shift from UV magenta toward red and orange.
- **Wet output level** swells the blobs, pushes them toward hot yellow, and brightens the glow on the poster.
- **Input transients** release bubbles from the bottom.
- The black-light floral poster is drawn procedurally (original artwork, no image files). It renders once per window size and is cached.

## CPU

Measured on this build machine (Linux, single core, release build):

- **Audio:** about 0.5% of one core for stereo at 48 kHz, every control maxed.
- **UI:** about 2.4 ms per frame to animate and repaint the lamp at 30 fps, roughly 7% of one core while the window is open. It costs nothing while the window is closed. The animation runs on the message thread, so it can never cause audio dropouts.

To make the UI lighter, change `startTimerHz (30)` in `LavaLamp.cpp` to 20–24, or reduce `gridW / gridH` in `LavaLamp.h`.

## Building

Requirements: CMake 3.22+, plus Xcode (macOS), Visual Studio 2022 (Windows), or GCC/Clang (Linux).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release          # downloads JUCE 8.0.4
cmake --build build --config Release
```

- To use your own JUCE checkout instead: `-DJUCE_DIR=/path/to/JUCE`.
- Xcode project: `cmake -B build -G Xcode`.
- Built plugins land in `build/MagmaDelay_artefacts/Release/` (VST3, AU, Standalone). Copy them to your plugin folder (`~/Library/Audio/Plug-Ins/VST3` and `/Components` on macOS, `C:\Program Files\Common Files\VST3` on Windows).
- Linux needs the usual JUCE dependencies: `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev`.

Extras:

- `MagmaDspTest`, built by default, runs offline checks: echo timing at 44.1/48/96 kHz, a stability stress test, the hiss floor, and LFO sync.
- `-DMAGMA_BUILD_PREVIEW=ON` builds `MagmaPreview`, which renders the editor to PNGs without a host.

## Source layout

```
Source/dsp/TapeDelayEngine.h   tape delay engine (header-only, no JUCE)
Source/dsp/Lfo.h, DspUtils.h   LFO, SVF filters, soft limiter, Hermite interpolation
Source/PluginProcessor.*       parameters, host sync, meters for the UI
Source/PluginEditor.*          layout, attachments, background compositing
Source/ui/LavaLamp.*           metaball lava lamp
Source/ui/UVPoster.*           procedural black-light poster
Source/ui/MagmaLookAndFeel.*   neon knobs, pills, menus
```

## Credits and licences

- The delay design is based on the Delay mode of the **Warps Parasite** firmware by Matthias Puech, built on **Mutable Instruments Warps** by Emilie Gillet. Both are MIT-licensed; see `THIRD_PARTY_NOTICES.md`. This is a re-implementation, not a copy of the firmware source.
- Magma Delay is licensed under the **GNU AGPL v3.0 or later** (see `LICENSE`), matching JUCE's open-source licence.

## Releases and the manual

- Every push builds Windows, macOS and Linux packages on GitHub Actions (see the run's *Artifacts*).
- Pushing a tag such as `v1.0.1` (or running the workflow with a *Release version*) publishes a GitHub release with
  all three downloads and the manual. Release text comes from `docs/RELEASE-NOTES.md`.
- The manual is generated: `pip install reportlab pillow`, then `python3 docs/manual/make_manual.py`. It reads the
  version from `CMakeLists.txt` and parameter defaults from `Source/PluginProcessor.cpp`.
