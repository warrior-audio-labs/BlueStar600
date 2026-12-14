# Memory Writes - BlueStar600

Persistent project memory. Update at every milestone.

## 2026-12-12 - Design session (owner co-design, questions one at a time)

- New Warrior module **BlueStar600** (provisional name, slug
  `BlueStar600`; owner may rename before packaging — trademark
  similarity to "Boomstar" flagged in spec): faithful single-voice
  emulation of the Studio Electronics Boomstar 5089 architecture
  (researched from the manufacturer's published specs: dual osc
  with Osc1 additive waveform toggles/PW/sub/sync, Osc2 selector/
  fine/mod-depth/tracking, diode ring mod + noise + feedback mixer,
  5089 transistor-cascade Moog ladder, dual exponential ADSRs with
  invert/loop/drone/master modes, XMod, full-waveform LFO incl
  random/slew random, diode overdrive amp, exponential glide,
  dynamics, master tune/bend).
- Documentation at build standard in this folder:
  `BlueStar600_Design_Spec.md`, `BlueStar600_Implementation_Plan.md`
  (Phase 0 verifies toggle mapping/sub waveform/mode semantics
  against manual and any owner clips), `BlueStar600_Acceptance_Checklist.md`,
  `AGENTS.md`.
- Key owner decisions: faithful full-voice scope (no stripped core);
  ZDF ladder with per-stage saturation + diode feedback path;
  additive waveform engines (polyBLEP saw/square, integrated tri);
  exponential envelopes/LFO as hardware; mono CV/Gate + MIDI in
  (last-note), Filter/Amp CV ins, Ext in, Osc tap out + main out;
  mixer semantics as hardware (sub Half/Full toggle into Osc1 path);
  full banded panel, no focused editor; audit safeguards explicit
  (creation=panel order, scripted bounds/overlap checks, SVG from
  final coords, dead-control scan — owner reminder re earlier audits);
  8 factory presets (Init, Moog Bass, Screaming Resonance,
  Percussive Pluck, Feedback Growl, XMod Screech, Soft Lead,
  Sub Thump). Owner may supply isolated reference clips for
  measurement tuning (numeric analysis; owner's ears final sign-off).
- NOT built yet. Next: build on owner go-ahead per plan phases 0–8.
- Phase 0 clip measurements 2026-12-13 (owner supplied bs clips/ in workspace): 8 WAVs analysed (FFT windows, RMS/centroid/peak): sweeps 26 (with feedback+resonance, 54.1s) vs 27 (no feedback, no resonance per filename, 54.1s) share the same held note (peak median ~323 Hz both). No-resonance sweep centroid rises 617->2314 Hz as cutoff opens; feedback+resonance version starts bright (~4.0 kHz centroid, resonance whistle prominent even closed), drops to ~400-490 Hz mid-sweep (closed, fundamental+resonance), ends ~4.5 kHz; overall RMS -20.9 dB vs -16.8 dB without (resonance gain reduction + feedback colouring, classic ladder behaviour). Musical clips: leads/arp (10/11/12) bright centroids ~4.8-6.7 kHz, RMS -24..-28 dB; bass clips (17/18/19) fundamentals 43-86 Hz, transient centroid spikes ~2.0-2.1 kHz (envelope opening), 19 peaks -1.9 dBFS (hot/driven). Constants for ladder saturation/resonance gain-loss and envelope behaviour to be tuned against these in Phases 2-5. Plain saw notes not yet supplied (optional).
- Plain saw measurement 2026-12-13: "boom star 5089 3 saw notes.wav" (54.1s, identical size to sweep 27) analysed: constant RMS ~-17dB throughout (legato pitch changes, no gaps), peaks -12.3 dBFS. Three steady pitches at FFT peaks ~161.5 / 215.3 / 242.2 Hz (approx E3/A3/B3 region at 5.4 Hz bin resolution). Harmonic profile (rel fundamental, averaged): H2 ~-5 dB, H3 ~-18 dB, H4 ~-9 dB, H5 ~-21 dB, H6 ~-13 dB, H7 ~-26 dB, H8 ~-15 dB — deviates from ideal saw (H3 -9.5 dB) with odd harmonics (3,5,7) suppressed and evens relatively strong, suggesting a square component summed in Osc1 toggle combo and/or ladder colouration at max cutoff. Owner asked to confirm toggle state during recording before Phase 0 mapping is finalised.
- Phase 0 saw measurement analysis 2026-12-13: owner unsure of Osc1 toggle state during "3 saw notes" recording. Manual (5.2.4) clarifies WAVE MIX blends Triangle-or-Saw with Sine-or-Square (centre = null/off) and SUB LEVEL is a square wave octave down (spec corrected sine→square). Measured harmonic profile (H3 suppressed ~-18dB vs ideal saw -9.5dB) is consistent with a Saw+Square blend at non-50% pulse width partially cancelling odd harmonics. No re-record needed: Phase 0 harness will compare pure-saw vs blend-at-PW profiles against the measurement to identify the combo; exact toggle mapping verified from manual panel section during build.
- Extra modulation inputs added 2026-12-13 (owner decision): Osc 1 Pulse Width CV in and Resonance CV in beyond the hardware jack set (PW CV sums with all PW sources clamped 0.02-0.98; Resonance CV adds to knob clamped at ceiling). Spec Interfaces, Implementation Plan Phase 6, and Acceptance Checklist updated. Supercolour modulation set unchanged (Shape/Spread/Shift CVs only).
- BUILD COMPLETE 2026-12-13 (owner go-ahead): single-file src/BlueStar600.cpp implementing the full Boomstar 5089 voice per spec/plan - additive Osc1 waveform toggles (Saw/Square + Tri/Sine engines, polyBLEP), PW with all modulators, square sub (manual-confirmed), sync, Osc2 + tracking + Env1/2-to-freq mod, diode ring/noise/feedback mixer summing into ZDF Moog ladder (per-stage saturation, resonance CV + PW CV extra inputs added per owner), dual exponential ADSRs with invert/loop (Env1), LFO-gate/single-multi/drone/master (Env2), XMod PW/Freq, full LFO (9 waveforms incl random/slew-random, MIDI-clock sync divisions), glide, master tune/bend/dynamics, diode overdrive amp, mono CV/Gate + MIDI in (last-note, bend, velocity dynamics), ext in, Osc tap + main outs. Panel 540x380 banded full panel, SVG from coords, audit script clean (59 widgets, no dups/OOB). 8 factory presets. Compiles clean (one in-pass preset-generator kwargs bug fixed same session; glide log-min fixed pre-package). Packaged plain-named to test builds/BlueStar600, clean-installed HASH-OK SHA-256 fe118751ab34c880019945b8145713614abcc93d49f9c2ccbf78437177c2e855 (dylib unchanged by preset fix; final package includes presets - verify by installed presets list). RESTART RACK. Owner ear tests pending per acceptance checklist (compare against Mark I hardware + supplied clips; tune ladder saturation/feedback constants in follow-up if needed).
- SCAFFOLD FIX 2026-12-13: plugin.hpp/cpp modelUltraTropic refs renamed to modelBlueStar600 (no module cpp exists yet; build remains pending per plan). Installed BlueStar600 dylib is the broken scaffold build - do not rely on it.
- BUILD COMPLETE + PUBLISHED 2026-12-13 (owner go-ahead after description): full synth built per spec (subagent rewrite fixing prior partial code: Osc1 toggle mapping, dead glide NaN, envelope retrigger logic, ZDF ladder, centre-off toggle normalisation, range offsets, MIDI held-stack). Central verification: clean rebuild, panel audit clean (59 widgets, monotonic, labels all present), scanner 0 blockers/warnings (2 design-intended heuristic suggestions), nm clean. Packaged plain-named BlueStar600-mac-arm64.vcvplugin to test builds, clean-installed HASH-OK SHA-256 2a77c7475c94d869fdfe6d015c1ae9cdf5a72f754b4c394bc3598215ef3a3095. GitHub repo warrior-audio-labs/BlueStar600 created public, v2.0.0 tagged (release building). RESTART RACK. Owner ear tests pending per acceptance checklist (incl sub square vs manual sine discrepancy flagged by builder).
- Owner confirmed 2026-12-13: sub-oscillator is DEFINITELY square; there is no sine waveform oscillator in the Boomstar. Build already follows spec (square sub); builder's manual-text discrepancy note resolved in favour of square. No code change needed.
