# EMgroovebox

A Bela-based, synthesized 16-step groove machine. The kick, snare, closed hi-hat,
and 303-style bass line are generated in code; electromagnetic pickup input
controls the bass filter's resonance.

This project is a new project derived from the analog-input and Scope approach
in [EMsynthscope](https://github.com/arenic3/EMsynthscope). EMgroovebox is
maintained separately and does not modify EMsynthscope.

## Project files

- `render.cpp` contains Bela's `setup()`, `render()`, and `cleanup()` callbacks,
  sample-level sequencing, analog input handling, Scope output, and master
  soft clipping.
- `Sequencer.h` contains the 16-step patterns. Edit its constant arrays to
  change the kick, snare, closed hat, bass notes, accents, or slides. Bass note
  values are MIDI note numbers; `0` means no bass note on that step. A slide
  step glides from the preceding held bass note instead of restarting its
  envelope. Set `kAcidUsesSquareWave` in `Voices.h` to select square rather
  than saw oscillator.
- `Voices.h`, `ResonantFilter.h`, and `EMInput.h` implement the synthesized
  voices, stable resonant low-pass filter, and smoothed EM level respectively.

Open or copy this folder as a Bela project and build it with the Bela IDE/tool
chain. No samples or hardware step-programming controls are required.

## Tempo and swing

Change `kBpm` and `kSwing` near the top of `render.cpp`. The clock advances in
the audio callback, and starts each step on an audio sample. `kSwing` is a
fraction clamped to `0..0.45`: even-numbered steps are lengthened and the
following odd-numbered steps shortened, preserving each pair's total duration.
Set it to `0.0` for straight timing.

## EM input to resonance

Analog input channel 0 is read as a normalized Bela analog input. As in
EMsynthscope, the signal is centered around `0.5`, scaled to `-1..1`, and its
absolute level is followed with separate 10 ms attack and 250 ms release
smoothing. The smoothed level maps to an **absolute** resonance value from
`0.08` to `0.92`, not an increment to the previous setting. Resonance is
clamped again inside the filter for stability. Scope channel 0 displays the
master output and channel 1 displays the smoothed EM level.

To calibrate with hardware, observe the EM level on the Scope while the pickup
is quiet and while it is exposed to the strongest expected interference.
Adjust `inputFloor` and `inputCeiling` in `EMInput::resonance()` to those
measured levels: below the floor maps to minimum resonance, above the ceiling
to maximum resonance, and values between them map linearly. Keep the ceiling
above the quiet baseline to avoid constant high resonance. If you use a
different analog channel, change the channel index in `render.cpp`; a second
channel is not currently mapped.
