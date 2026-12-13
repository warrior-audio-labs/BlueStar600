# BlueStar600

This is the Blue Star 600. A full Virtual analogue synthesizer voice plug-in module for VCV Rack. It is very much inspired by the Moog paradigm, and is particularly good for bass and sub bass. I'm particularly enthusiastic about this one. and I hope you will enjoy it as much as me. It is fully compatible with rack access and should be 100% usable by blind users using screen readers. It was vibe coded with AI, open code specifically. I am not a software developer and I do not claim to be. If you are a user, then feel free to enjoy this plugin and Please submit any bug reports or let me know about any errors that you find. If you are a developer and feel that you can contribute to this plugin meaningfully, then please submit your contributions for review.

A faithful single-voice emulation of the Studio Electronics Boomstar 5089
signal path in Rack: two oscillators (Osc 1 with additive waveform-combination
toggles, pulse width, square sub-oscillator and sync; Osc 2 with waveform
selector, fine tune, and modulation depth), a hardware ring-modulator/noise/
feedback mixer, the 5089 transistor-cascade ladder filter with diode feedback
and overdrive, dual exponential ADSR envelopes with invert/loop/drone/master
modes, cross-modulation routing, a nine-waveform LFO, exponential glide, and
MIDI/CV playing interfaces. Fully RackAccess-compatible: standard widgets
only, specific spoken names, contiguous banded panel with every control live.

## Using BlueStar600 with VoiceOver and RackAccess

The panel is fully banded (no focused selector editor — every control is
live), in tab order: Oscillator 1; Oscillator 2; Mixer; Filter + Envelope 1;
Envelope 2; XMod; LFO; Amplifier/Glide/Tuning/Dynamics; inputs/outputs.

- **Oscillator 1:** Range selector, two centre-off waveform combination
  toggles (engines sum, spoken by combination), Pulse Width, Sub-oscillator
  (Off/Half/Full square one octave down), and Sync (Osc 2 resets on Osc 1
  cycle wrap).
- **Oscillator 2:** Range and Waveform (Triangle/Saw/Square) selectors, Fine
  Tune (cents), Mod Depth with centre-off Envelope 1/Envelope 2 source
  toggle, and Keyboard Tracking on/off.
- **Mixer:** Osc 1 Level, Osc 2 Level, Ring Mod (Osc 1 × Osc 2), Noise, and
  Feedback (post-filter signal fed back through a diode-style clipper —
  self-oscillation territory at extremes is intended, bounded for stability).
- **Filter (5089 ladder):** Frequency and Resonance, Keyboard Tracking
  (half/full/off), Envelope 1 Amount, and a secondary Mod Depth with
  Osc 2/LFO source toggle. Filter CV input sums with knob and modulation.
  Extra **Osc 1 Pulse Width CV** and **Resonance CV** inputs (beyond the
  hardware jack set) sum with their knobs and modulation sources.
- **Envelope 1:** Attack/Decay/Sustain/Release, Invert/Loop toggle; drives
  filter frequency, with a dedicated **ENV1>PW1** depth to Osc 1 pulse width;
  in Env 2 master mode it retargets to Osc 2 frequency + Osc 1 PW.
- **Envelope 2:** ADSR with Invert/LFO-gate toggle, single/multiple trigger
  switch, and Drone/Master toggle (Master routes Env 2 to amplifier and
  filter frequency).
- **XMod:** routes Osc 2 (audio rate) to Osc 1 pulse width or frequency.
- **LFO:** Rate, MIDI Sync with division, Waveform (Sine, Triangle, Saw Up,
  Saw Down, Square, Offset Square ×2, Random, Slew Random), and two depth
  pots with destination toggles (Osc 1 Freq/PW, Osc 2 Freq/PW).
- **Glide** (exponential, spoken in ms), **Master Tune**, **Bend Range**
  (semitones), **Dynamics** (MIDI velocity to filter frequency), amplifier
  **Overdrive** toggle (two levels) and Volume, with an **Amp CV** input.

Eight factory presets: Init, Moog Bass, Screaming Resonance, Percussive
Pluck, Feedback Growl, XMod Screech, Soft Lead, Sub Thump.

## Controls reference (summary)

| Group | Key controls | Spoken values |
|---|---|---|
| Oscillators | Range, waveform toggles/selector, PW, Fine, Sub, Sync | wave names, semitones, cents, % |
| Mixer | Osc levels, Ring, Noise, Feedback | percent |
| Filter | Frequency, Resonance, Tracking, Env1 Amount | Hz-class, Q-class, % |
| Envelopes | ADSR ×2, Invert/Loop, Trigger, Drone/Master | ms/s times, % sustain |
| LFO | Rate, Sync/Division, Waveform, Depths | Hz/beats, waveform names |
| Master | Tune, Bend Range, Glide, Dynamics, Overdrive, Volume | cents, semitones, ms, % |

## Ports

| Port | Type | Notes |
|---|---|---|
| Pitch CV Input | CV in (mono) | 1 V/octave playing pitch |
| Gate Input | CV in | mono gate, legato per trigger mode |
| Filter CV Input | CV in | summed into cutoff |
| Amp CV Input | CV in | VCA modulation post-envelope |
| Osc 1 Pulse Width CV Input | CV in | extra input beyond hardware set |
| Resonance CV Input | CV in | extra input beyond hardware set |
| External Audio Input | audio in | summed into the filter path |
| Main Audio Output | audio out | post-amplifier mono |
| Oscillator Output | audio out | raw summed oscillator mix, pre-filter |

MIDI input (device chosen in the context menu) provides mono last-note
priority playing with velocity, pitch bend scaled by Bend Range, and
aftertouch. No MIDI output.

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin has no extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/BlueStar600-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v2.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json`).

Design notes live in `BlueStar600_Design_Spec.md` with its companion plan and
acceptance checklist.

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source.

## Licence and origins

BlueStar600 is free software under the **GNU General Public License v3.0 or
later** (see `LICENSE` and `NOTICE`). It is an original Warrior Audio Labs
implementation modelled on the Studio Electronics Boomstar 5089 architecture
from published specifications. It is not an official Studio Electronics
product and uses no Studio Electronics code, text, artwork, or branding.
