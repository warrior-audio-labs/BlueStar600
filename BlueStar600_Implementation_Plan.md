# BlueStar600 — Implementation Plan

Build plan for `BlueStar600_Design_Spec.md` (owner co-designed
2026-12-12), modelled on the Studio Electronics Boomstar 5089
architecture from published specifications. Brand Warrior Audio
Labs, slug `BlueStar600` (provisional name). Build only on owner
go-ahead; compile per phase; sweeps, packaging, hash-verified
install, and owner ear tests (see spec Acceptance) at the end.

## Phase 0 — Verification research (before code)

- Re-check the Boomstar manual/Hardware docs for the items the
  spec left as builder details: Osc 1 toggle→waveform mapping,
  Osc 2 fine range, sub-oscillator waveform, Env 2 drone/master
  exact semantics, LFO offset-square values, bend range, glide
  range, dynamics curve. Record findings in MemoryWrites.
- If owner clips are available, measure: per-waveform harmonic
  amplitudes (FFT), filter sweep/resonance behaviour, envelope
  timing curves, saturation knee. Store measurement notes; tune
  Phase 2–4 constants from them. No clips is acceptable — proceed
  from docs with the spec's starting constants.

## Phase 1 — Scaffold and frozen enums

- Project folder `BlueStar600/` with `src/`, `res/`, `presets/BlueStar600/`,
  `plugin.json` (Warrior Audio Labs, "BlueStar600",
  Oscillator/Synthesizer/Utility), suite Makefile, `plugin.hpp/cpp`.
- **Param enum frozen in panel creation (band) order:**
  Osc1 (Range, Waveform toggles ×2, Pulse Width, Sub toggle, Sync),
  Osc2 (Range, Waveform, Fine, Mod Depth, Mod Source toggle,
  Tracking), Mixer (Osc1 Level, Osc2 Level, Ring Level, Noise
  Level, Feedback Level), Filter (Frequency, Resonance, Tracking
  toggle, Env1 Amount, Mod2 Depth, Mod2 Source toggle),
  Env1 (A, D, S, R, Invert/Loop toggle), Env2 (A, D, S, R,
  Invert/LFO-gate toggle, Trigger toggle, Drone/Master toggle),
  XMod toggle, LFO (Rate, Sync switch, Waveform, Depth1+Dest1,
  Depth2+Dest2), Amp (Overdrive toggle, Volume),
  Master Tune, Bend Range, Glide, Dynamics, Env1>PW1.
  Exact final list written into the code header at scaffold time
  and frozen; appends only thereafter.
- **Every configured control must be read in process()** — the
  dead-control audit (TRG Pulse Mode lesson) is a Phase 8 gate.

## Phase 2 — Oscillators

- Waveform engines: polyBLEP saw/square with PW (clamped 0.02–0.98),
  integrated triangle, sine. Osc 2 selector picks one engine;
  Osc 1 sums engines per its two toggles (Phase 0 mapping).
- Range selectors: octave offsets per hardware (verify positions
  in Phase 0); pitch = playing pitch + range offset + fine.
- Sync: Osc 2 phase resets when Osc 1 phase wraps (detected wrap
  in the Osc 1 advance).
- Sub-oscillator: per Phase 0 finding (default sine −1 oct),
  Half/Full toggle scaling into Osc 1 summing.
- Legato/glide applied at the pitch level before both oscillators
  (exponential one-pole toward target pitch, Glide time in ms).

## Phase 3 — Mixer, ring mod, noise, feedback summing

- Sum Osc1 × level + Osc2 × level + ring product × ring level
  (soft-clipped multiplication) + noise × level + external input
  (builder gain) into the filter input node.
- Feedback path: post-filter signal × Feedback Level through a
  diode clipper into the same summing node (stability clamp:
  feedback coefficient bounded below the oscillation runaway
  threshold except resonance self-oscillation region — tune in
  harness).

## Phase 4 — 5089 ladder filter and amplifier

- ZDF Moog ladder: four one-pole sections (Zavalishin-style
  trapezoidal integration), global feedback from resonance,
  per-stage soft saturation (tanh-family, builder constants),
  cutoff from Frequency pot + tracking (half/full/none) +
  Env1 Amount (retargeted in Env2 master mode) + Mod2 source +
  Filter CV in + Dynamics (velocity) — summed in a documented
  order with clamps.
- Amplifier: VCA driven by the routed envelope (Env2 or Env1
  per master-mode rules), Amp CV in summed, overdrive switch
  (two fixed diode-drive amounts), Volume pot, output clamp with
  NaN guards. Osc tap output taken pre-filter from the mixer sum.

## Phase 5 — Envelopes, LFO, modulation routing

- Exponential ADSRs (one-pole segments toward targets) with
  gate logic: single vs multiple triggering (Env2), invert,
  loop (Env1 retriggers itself while gate held), drone (Env2
  held at sustain from LFO gate/manual per Phase 0 findings),
  master-mode retargeting (Env2→amp+filter; Env1→Osc2 freq +
  Osc1 PW sums).
- LFO: waveform engines incl. offset squares (fixed offsets from
  Phase 0), random stepped (new random at each cycle boundary)
  and slew random (one-pole glide of stepped values); sync
  division selector when Sync on (free rate otherwise).
- XMod routing, Env1>PW1, Osc2 mod depth source (Env1/Env2),
  dynamics (MIDI velocity → filter, CV/gate sources default
  velocity 1.0 builder detail).

## Phase 6 — Playing interfaces

- Mono CV/Gate: last-note legato semantics (pitch updates glide;
  gate retrigger per trigger-mode rules); Reset none (hardware
  has no reset — builder detail: none).
- Extra modulation inputs (owner-approved beyond the hardware jack
  set): Osc 1 Pulse Width CV (summed with PW knob, Env1>PW, XMod-PW
  and LFO-PW destinations, clamped 0.02-0.98) and Resonance CV
  (summed with the Resonance knob, clamped).
- MIDI in (menu device): mono last-note priority, velocity
  capture for Dynamics, pitch bend × Bend Range (semitones),
  sustain ignored (builder detail).
- External audio in → filter summing point (Phase 3).

## Phase 7 — Panel, artwork, audit

- Wide panel, bands per spec in creation order; SVG generated
  from final coordinates; **scripted audit gate**: bounds,
  duplicates, overlaps, label correspondence, dead-space scan,
  and a dead-control scan (every ParamId referenced outside its
  config line). Any hit blocks packaging until fixed.
- Knob/switch sizes per suite practice; labels short but spoken
  names full in config.

## Phase 8 — Presets, verification, packaging

- Eight factory presets (Init, Moog Bass, Screaming Resonance,
  Percussive Pluck, Feedback Growl, XMod Screech, Soft Lead,
  Sub Thump) generated against frozen param IDs.
- DSP harness: oscillator harmonic checks (saw/square/tri/sine
  THD profile), ladder step response + resonance peak, envelope
  timing tolerances, glide curve, feedback stability sweep.
- Completion sweeps per workspace AGENTS.md; panel audit green;
  package plain-named `BlueStar600-mac-arm64.vcvplugin`,
  clean-install with SHA-256 verification; owner ear tests per
  spec Acceptance (compare against reference clips if provided).
