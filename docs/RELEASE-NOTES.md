**Magma Delay** - a variable-speed tape delay based on the orange "analog" Delay mode of the Warps Parasite firmware,
with an assignable LFO, tape saturation, a Lo-Fi switch and an audio-reactive lava lamp. Free and open source (AGPL-3.0-or-later).

## Downloads
- **Windows (64-bit):** `MagmaDelay-<version>-Windows-x64.zip` - VST3 + Standalone
- **macOS (Apple Silicon + Intel):** `MagmaDelay-<version>-macOS-universal.zip` - VST3 + AU + Standalone (see INSTALL-macOS.txt about the quarantine flag)
- **Linux (x86-64):** `MagmaDelay-<version>-Linux-x86_64.tar.gz` - VST3 + Standalone
- **Manual:** `MagmaDelay-<version>-User-Manual.pdf` (also inside each download)

## 1.0.0 - first release
- **Tape echo modelled on Warps Parasite's analog delay:** delay time comes from tape speed, so long echoes get darker
  and grittier; feedback runs through hiss, a low cut, a feedback-tracking high cut and soft saturation. Turning TIME
  glides the heads and bends the pitch like real tape.
- **Time:** 5 ms - 4 s, or tempo-synced from 1 bar to 1/32 with dotted and triplet values.
- **Tape:** saturation drive from Warps' gentle default up to +24 dB, with automatic makeup on the echoes.
- **Lo-Fi switch:** 14 kHz sample-and-hold tape, 9-bit grit, telephone-narrow echoes, more hiss and wow & flutter.
  Toggling it slows the tape down or speeds it up.
- **LFO:** Sine, Triangle, Ramp, Square, S & H and Drift; free 0.02-20 Hz or locked to the song position.
  Bipolar amounts for Time, Feedback, Mix and Tape, with live modulation rings on the knobs.
- **Lava lamp:** input heats the wax, the echoes swell it toward yellow, and transients release bubbles, in front of an
  original black-light floral poster drawn by the plugin. The window is resizable.
- Zero latency. About 0.5 % of one CPU core for audio.
