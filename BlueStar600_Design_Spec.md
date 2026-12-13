# BlueStar600 — Design Spec

Version 1 design, co-designed with the owner on 2026-12-12 (questions
one at a time). Build contract. Builder details are marked and
tunable after ear testing against the reference hardware behaviour.

## Identity

- Module name (spoken): **BlueStar600** (provisional working name —
  owner may rename before first packaging at no cost)
- Plugin slug: `BlueStar600` (no spaces)
- Brand: **Warrior Audio Labs**
- Modelled on: the Studio Electronics **Boomstar 5089** (discrete
  analogue monophonic desktop synthesizer; 5089 = transistor-cascade
  Moog-style ladder). The module is an original Warrior Audio Labs
  implementation of the documented architecture — not an official
  Studio Electronics product, and it uses no Studio Electronics code,
  text, artwork or branding. **Name caution (owner-flagged at
  design):** “BlueStar600” is evocative of the Boomstar name;
  renaming before any commercial release is free and should be
  revisited then. (General information only, not legal advice.)
- Tags: Oscillator, Synthesizer, Utility

## Purpose in one paragraph

BlueStar600 is a faithful single-voice emulation of the Boomstar
5089 signal path in Rack: two oscillators (Osc 1 with additive
waveform-combination toggles, pulse width, sub-oscillator and sync;
Osc 2 with waveform selector, fine tune and modulation depth), a
hardware ring-modulator/noise/feedback mixer, the 5089 transistor
cascade ladder filter with diode feedback and overdrive, dual
exponential ADSR envelopes with invert/loop/drone/master modes,
cross-modulation routing, a full-waveform LFO, exponential glide,
and MIDI/CV playing interfaces. Fully RackAccess-compatible:
standard widgets only, specific spoken names, contiguous banded
panel with tab order by creation.

## Sources and measurement basis

Architecture from Studio Electronics’ published Boomstar
specifications. Behavioural constants (waveform toggle mapping,
sub-oscillator waveform, ring-modulator topology, envelope curves,
ladder saturation) are builder-verified during Phase 0 against the
manual and, when available, the owner’s isolated reference clips
(single notes per waveform, filter sweeps, driven patches). Clips
are analysed numerically (spectra, envelope timing) — the owner’s
ears are the final sign-off per the acceptance checklist.

## Oscillators (owner decisions)

### Oscillator 1

- **Range** rotary selector (6 positions, one octave apart, centred
  around the playing pitch; builder detail from manual/clips).
- **Waveform combination toggles ×2** (centre-off): each selects
  from the sine/triangle/saw/square family; active engines are
  **summed** — combinations behave like the hardware switches.
  Exact toggle-to-waveform mapping is a Phase 0 verification item.
- **Pulse Width** knob for the square component, modulatable by
  Envelope 1 (`ENV1>PW1` pot), XMod (see below) and the LFO
  (destination toggles).
- **Sub-oscillator**: Off / Half / Full three-position toggle into
  the Osc 1 mixer path. Waveform is a **square wave** one octave
  down (manual-confirmed 2026-12-13, correcting the earlier sine
  assumption).
- **Sync switch**: Osc 2 phase resets on Osc 1 cycle wrap when on.

Waveform engines: polyBLEP saw/square (alias-suppressed, PW-aware),
integrated triangle, sine (table/analytic). Additive summation per
toggle selection, normalised to avoid clipping at the mixer.

### Oscillator 2

- **Range** selector (6 positions), **Waveform** selector
  (Triangle / Saw / Square), **Fine Tune** pot (±100 cents class,
  builder range from manual).
- **Mod Depth** pot with centre-off toggle selecting **Envelope 1
  or Envelope 2** as its modulator; **Keyboard Tracking** on/off
  switch (when off, Osc 2 ignores playing pitch and drones at its
  own range/fine setting — builder detail).

## Mixer, ring mod, noise, feedback (owner decisions)

Summing point feeding the filter input:

- **Osc 1 Level**, **Osc 2 Level** pots
- **Ring Mod level** — Osc 1 × Osc 2 product (diode-style soft
  clipping builder detail), mixed at the summing point
- **Noise level** — white noise at the summing point
- **Feedback level** — post-filter output fed back into the filter
  input through a diode-style clipper (the hardware quick-turn pot);
  self-oscillation territory at extremes is intended behaviour,
  bounded for stability (builder detail: feedback clamp + detector)

## Filter: the 5089 ladder (owner decisions)

- **Zero-delay-feedback Moog ladder**: four cascaded one-pole
  sections, global feedback, per-stage soft saturation
  (transistor-cascade character), resonance control with
  self-oscillation at the top of its travel.
- **Frequency** and **Resonance** pots; **Keyboard Tracking**
  centre-off toggle (half / full); **Envelope 1 Amount** pot;
  secondary **mod depth** pot with centre-off toggle selecting
  **Osc 2** or **LFO** as modulator.
- **Filter CV input** jack (front-panel equivalent) summed with
  knob/modulation sources.
- Saturation and headroom follow the MKII description (generous
  headroom, delayed browning-out) as builder starting constants.

## Envelopes (owner decisions)

Dual exponential ADSRs (one-pole segment curves, hardware feel):

- **Envelope 1:** Attack/Decay/Sustain/Release pots; centre-off
  toggle **Invert / Loop**; drives filter (depth pot);
  **ENV1>PW1** pot to Osc 1 pulse width; in Env 2 master mode
  retargets to Osc 2 frequency + Osc 1 PW. **XMod** toggle below.
- **Envelope 2:** Attack/Decay/Sustain/Release; centre-off toggle
  **Invert / LFO-gate**; **single/multiple triggering** switch;
  centre-off toggle **Drone / Master**: Drone holds the envelope
  sustained while gated from LFO/manual per hardware behaviour;
  Master mode routes Env 2 to **amplifier and filter frequency**
  (Env 1 then covers Osc 2/PW duties above).
- Gate behaviour: mono voice, legato pitch changes retrigger per
  the single/multiple switch; release tails overlap next notes
  (hardware-style, builder detail).

## XMod, LFO, glide, dynamics, tuning

- **XMod:** Osc 2 mod-depth toggle routing Osc 2 (audio-rate) to
  **Osc 1 pulse width** or **Osc 1 frequency** (centre-off = none).
- **LFO:** Rate pot; **MIDI Sync** switch (division selector in
  Rack: clock-synced rates builder detail); **Waveform** pot
  (Sine, Triangle, Saw Up, Saw Down, Square, Offset Square 1–2 —
  fixed offsets as hardware — Random stepped, Slew Random);
  two mod-depth pots with centre-off **destination toggles**
  (Osc 1 Freq / Osc 1 PW; Osc 2 Freq / Osc 2 PW).
- **Glide:** exponential pitch slew pot (builder range from manual,
  speaking ms-class values).
- **Master Tune** pot; **Bend Range** pot scaling MIDI pitch bend
  (± semitones builder range); **Dynamics** pot: MIDI velocity to
  filter frequency amount.
- **Amplifier:** Overdrive centre-off toggle (two levels), Volume
  pot; **Amp CV input** jack modulating the VCA post-envelope.

## Interfaces (owner decisions)

Inputs: **Pitch CV in** (mono 1 V/oct), **Gate in**,
**Filter CV in**, **Amp CV in**,
**Osc 1 Pulse Width CV in** and **Resonance CV in** (extra modulation
inputs added beyond the hardware jack set at owner request
2026-12-13: PW CV sums with the PW knob and all PW modulation
sources, clamped 0.02-0.98; Resonance CV adds to the Resonance
knob, clamped at the self-oscillation ceiling),
**External audio in** (summed into
the filter path at the mixer summing point — builder detail),
**MIDI in** (context-menu device; mono last-note priority, velocity
to Dynamics and amplitude per hardware routing, pitch bend per
Bend Range). No MIDI output (Rack CV/gate carry the same data).

Outputs: **Main audio out** (post-amplifier, mono),
**Oscillator out** (raw summed oscillator mix pre-filter tap, as
the hardware front-panel jack). Monophonic throughout — no
polyphony modes.

## Panel and RackAccess requirements (non-negotiable)

- **Full banded panel, no focused selector editor** (owner
  decision): single voice, every control live. Bands in order:
  Oscillator 1; Oscillator 2; Mixer (Osc levels, Ring, Noise,
  Feedback); Filter + Envelope 1; Envelope 2; XMod; LFO;
  Amplifier/Glide/Tuning/Dynamics; inputs/outputs. Wide panel
  (Collider Synth width class), standard height.
- **Audit safeguards explicit (owner reminder):** creation order
  equals panel order band by band; scripted bounds/duplicate/
  overlap check before packaging; artwork generated from final
  coordinates and verified label-by-label; every configured control
  verified functional — no dead switches; no hidden widgets; no
  mouse-only interactions. The DSQ/MSQ audit incidents and the
  Session Mod stale-row bug are the cautionary reference.
- Spoken values in real-world units: Hz-class filter frequency
  spoken as the normalised knob with musical units per builder
  mapping, envelope times in ms/s, detune in cents, glide in ms.

## Persistence and presets (owner decisions)

- All state is Rack parameters (saved by the engine); no module
  JSON beyond defaults needed in v1 (builder detail: none).
- Eight factory presets: Init, Moog Bass, Screaming Resonance,
  Percussive Pluck, Feedback Growl, XMod Screech, Soft Lead,
  Sub Thump.

## Acceptance (by ear, RackAccess)

1. Each Osc 1 toggle combination audible and spoken by name;
   pulse width sweeps; sub Half/Full levels distinct; sync snaps
   Osc 2 phase audibly.
2. Osc 2 waveforms, fine beating against Osc 1, tracking on/off.
3. Filter sweep: buttery ladder closing, resonance whistle and
   self-oscillation at top, saturation browning when driven.
4. Feedback knob grows octave/tone thickness into howl at extremes.
5. Env 1 invert/loop behaviours; Env 2 drone and master modes
   (Env 2 driving amp+filter, Env 1 retargeting) as documented.
6. XMod to PW vs Freq audibly distinct; LFO waveforms incl. random
   and slew random; LFO sync division locks to clock if enabled.
7. Glide exponential feel; Dynamics: hard playing opens filter.
8. External input through the filter; Osc out tap clean pre-filter.
9. Full tab walk in band order (45-ish stops), every name specific,
   no dead controls, panel audit clean before packaging.
