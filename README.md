# EMgroovebox

A sample-based sequencer for Bela, with 64 horizontal positions per
four-beat loop. Each sample has its own pattern, so several samples can play
at the same time. Patterns start
empty and are kept in RAM until the project stops.

## Setup

Copy `render.cpp`, `StepSequencer.h`, `Effects.h`, `DisplayUart.h`, and
`esp32/HUB75Display/DisplayProtocol.h` (keeping the same directory structure)
into a Bela IDE project. Add your WAV
files to the project and replace the placeholder names in `gSamples` in
`render.cpp`. All listed files must exist and contain audio or setup fails
with an error. The first channel of each file is played as mono; different
sample rates are supported. Samples are loaded into memory, so use short
files. Playback is mixed to every audio output. Up to 16 samples are
supported; each has a different display color.

The pin numbers below are **zero-based Bela channel numbers**, not physical
header pin numbers. Change the constants at the top of `render.cpp` if needed.

| Control | Connection | Function |
| --- | --- | --- |
| X potentiometer | analog input 1 | Select position 1–64 |
| Y potentiometer | analog input 2 | Select repeat division by height |
| Encoder A, B | digital inputs 1, 2 | Rotate to select a sample |
| Encoder switch | digital input 3 | Press to toggle pen down / pen up |
| Effect encoder A, B | digital inputs 10, 11 | Rotate to select BPM or reverb |
| Effect encoder switch | digital input 12 | Cycle presets for the selected item |
| Trill Bar | I2C bus 1 SDA and SCL | Adjust the selected item's value |

Wire potentiometers between 3.3 V and ground, with their wipers
to the analog inputs. Use 3.3 V-compatible signals and common ground. The
encoder inputs and switch are active-low and need suitable 3.3 V pull-up
resistors; connect the other switch contacts to ground. Do not feed 5 V into
Bela inputs. Check the Bela pinout and Trill wiring for your specific board.
Both encoders expect four quadrature transitions per detent; reverse A and B
or change `kEncoderDirection` / `kEffectEncoderDirection` if one turns backwards.

The default pot calibration assumes the original Bela's 0–4.096 V ADC range,
so a 3.3 V pot supply reads about `0.806` at maximum. Check the console's raw
X/Y values at both ends of each pot and adjust `kStepPotMin`, `kStepPotMax`,
`kVelocityPotMin`, and `kVelocityPotMax` to match your board and wiring. This
is especially important on Gem: do not assume the original Bela calibration.

Both pots use a 30 ms one-pole smoothing time constant and a small
quantization hysteresis. Adjust `kPotSmoothingSeconds` and `kPotHysteresis`
in `render.cpp` to tune responsiveness and noise rejection.

With the pen down, X draws positions and Y stores one of four divisions at
each position. From bottom to top, equal-height bands select **1/4, 1/8,
1/16, and 1/32 notes**. The sample plays at a fixed level; Y no longer
controls velocity.

The loop is one bar of four quarter-note beats, split into 64 positions.
Divisions are aligned to the start of that bar: 1/4 triggers on positions
1, 17, 33 and 49; 1/8 every 8 positions, 1/16 every 4, and 1/32 every 2.
A trigger only happens if that exact position is drawn for that sample.
A single drawn position between the selected division's beats will not
produce a sound; draw across multiple positions to get repeated hits.
Empty positions do not trigger, but a previously triggered sample can ring
out. Changing tempo preserves the playhead's progress.

With the pen up, the selected sample's current position is continuously erased,
regardless of Y. If that step's sample is still sounding, erasing also stops
its current playback. Switching samples or pen modes immediately edits the
current step; there is no non-editing navigation mode. Each sample has an
independent row.
A step retriggers its sample, cutting off an earlier playback of that same
sample; different samples can overlap.

## Effects and tempo

The second encoder selects **BPM** or **REV**. Its switch cycles presets:

- BPM presets 1–10 are 60, 80, 100, 120, 140, 160, 180, 200, 220 and
  240 BPM, then wrap to 60. The initial BPM is 120, preset 4. With BPM
  selected, the Trill adjusts tempo continuously from 60–240 BPM. The menu
  keeps showing the last selected preset number even after a Trill adjustment.
- Reverb presets are **0 bypass**, **1 small room**, and **2 cathedral**.
  Reverb processes the combined sample output. With reverb selected, the
  Trill adjusts dry/wet from 0% to 100%; the initial mix is 30%. Selecting
  preset 0 bypasses reverb, independently of the stored wet setting.

Each setting retains its value after release and when another item is selected.
If the Trill is held while changing selection or pressing a preset, lift it
and touch again to adjust the new setting; this prevents an immediate jump.
The first touch is used and touch size is ignored. Effect changes are smoothed
over approximately 30 ms to reduce clicks. Reverb is a simple algorithmic
mono effect, not a sampled room; preset and mix are stored only until restart.

The Bela console prints a snapshot four times per second: encoder count,
selected sample and pen state; raw pot floats and mapped position/division
integers; and Trill active status, current and last positions, BPM, effect,
preset and reverb wet percentage.
`current=-1` means no active touch. Diagnostics and I2C run in an auxiliary
task rather than the audio callback. The encoder's A and B input levels are
also printed; see the UART guide for diagnosing sample selection.

## LED matrix

The Bela Gem sends the pot position, pen mode, actual sequencer playhead and
BPM over UART to an ESP32 driving a 64×64 HUB75 panel. The display shows an
etch-a-sketch trail rather than a grid. The top menu shows the selected
sample's name, pen state and selected effect/preset in the sample's color.
A vertical playhead follows the 64-position sequence across the canvas.
See [UART and HUB75 setup](UART_HUB75.md) for the ESP32
sketch, wiring, power, and Gem-specific UART setup.
