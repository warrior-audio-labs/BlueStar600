# BlueStar600 — Acceptance Checklist (owner ear tests)

Run after install and Rack restart, ideally A/B against reference
Boomstar 5089 recordings. Report mismatches with the exact phrase
heard and the control used.

## Oscillators

- [ ] Osc 1 toggle combinations: each speaks its selection and the
      summed waveform is audible (saw/square/tri/sine blends).
- [ ] Pulse Width sweeps the square from thin to hollow; Env1>PW1
      and XMod-to-PW audibly move it.
- [ ] Sync on: Osc 2 phase snaps to Osc 1 with characteristic bite.
- [ ] Sub toggle Off/Half/Full levels distinct, adds weight.
- [ ] Osc 2 waveforms, Fine beating against Osc 1, tracking off
      drones independently of playing pitch.

## Mixer, ring, noise, feedback

- [ ] Osc levels balance the two oscillators; Ring Mod level adds
      metallic product tones; Noise adds hiss at the mixer.
- [ ] Feedback knob at low settings thickens the filter tone;
      pushed, it growls toward self-oscillation without exploding.

## Filter (5089 ladder)

- [ ] Cutoff sweep: buttery Moog-style closing, resonance whistle
      that tracks musically and self-oscillates at the top.
- [ ] Driven hard (loud Osc levels): saturation browns the tone
      before harsh clipping, matching the hardware character.
- [ ] Keyboard tracking Half vs Full changes brightness compensation.

## Envelopes and modes

- [ ] Env 1: snappy ADSR on filter; Invert flips its action;
      Loop retriggers while gate held.
- [ ] Env 2: invert and LFO-gate behaviours; single vs multiple
      triggering difference audible on repeated notes.
- [ ] Drone mode sustains; Master mode: Env 2 drives amp+filter
      while Env 1 moves Osc 2 pitch and Osc 1 pulse width.
- [ ] Release tails overlap into next notes naturally.

## Modulation

- [ ] XMod to PW vs to Freq are audibly different routings.
- [ ] LFO waveforms: offset squares sit asymmetric as documented;
      Random steps each cycle; Slew Random glides between values.
- [ ] LFO sync division locks to the patch clock when enabled.
- [ ] Dynamics: harder playing opens the filter (MIDI velocity).

## Amplifier and playing

- [ ] Overdrive levels add diode warmth/edge; Volume is smooth.
- [ ] Glide exponential feel (fast initial move, long settle);
      Master Tune and Bend Range (MIDI pitch bend) as spoken.
- [ ] External input through the filter; Osc tap clean pre-filter.
- [ ] PW CV input sweeps Osc 1 pulse width from patch voltage;
      Resonance CV input sweeps the resonance peak live.
- [ ] MIDI playing: last-note priority, legato pitch following.

## Presets and panel

- [ ] Each factory preset loads by name and sounds as described.
- [ ] Full tab walk in band order: every stop specifically named,
      no dead controls (the Pulse-Mode lesson), no duplicates.
- [ ] Panel audit evidence recorded: bounds/overlap/label checks
      clean before packaging.
