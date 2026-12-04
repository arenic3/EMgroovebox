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
files. Each sample has its own mono reverb, volume and equal-power stereo pan;
the processed channels are then mixed to the left and right outputs. At least
two audio output channels are required.
Up to 16 samples are supported; each has a different display color.

The pin numbers below are **zero-based Bela channel numbers**, not physical
header pin numbers. Change the constants at the top of `render.cpp` if needed.

| Control | Connection | Function |
| --- | --- | --- |
| X potentiometer | analog input 1 | Select position 1–64 |
| Y potentiometer | analog input 2 | Select repeat division by height |
| Encoder A, B | digital inputs 1, 2 | Rotate to select a sample |
| Encoder switch | digital input 3 | Press to toggle pen down / pen up |
| Effect encoder A, B | digital inputs 10, 11 | Select BPM, reverb, volume, pan or jog |
| Effect encoder switch | digital input 12 | Cycle reverb or volume presets |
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
each position. Three horizontal lines divide the canvas into four regions;
from bottom to top, these select
**1/4, 1/8, 1/16, and 1/32 notes**. The sample plays at a fixed level; Y
does not control velocity.

The loop is one bar of four quarter-note beats, split into 64 positions.
Divisions repeat every 1/4, 1/8, 1/16 or 1/32 note, but their timing is
shifted by the continuous X value when a new pen-down stroke starts. Each
sample has one shared offset: starting another stroke or selecting that sample
while the pen is down changes the timing of all its existing positions too.
The offset can fall between display columns, allowing off-grid timing. A
trigger only happens when the beat falls in a drawn column whose stored
division matches it. A single drawn position between beats will not produce
a sound; draw across multiple positions to get repeated hits.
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

The second encoder selects **BPM**, **REV**, **VOL**, **PAN** or **JOG**:

- **BPM**: the Trill sets 60–240 BPM (initially 120). The menu shows the
  current BPM; the encoder switch has no BPM presets.
- **REV**: the switch cycles **0 bypass**, **1 small room**, **2 medium
  room**, and **3 cathedral** for the selected sample. The Trill adjusts its
  dry/wet mix from 0–100% (initially 30%). Preset 0 bypasses that sample's
  reverb regardless of its stored wet setting.
- **VOL**: the switch cycles **0 silent**, **1 half**, and **2 full**.
  The Trill also sets the selected sample's volume continuously. The displayed preset
  is the last switch selection, not a readout of the current Trill value.
- **PAN**: the Trill pans the selected sample left to right with equal-power
  gains. Its reverb follows the same pan. The switch does nothing; there are
  no pan presets.
- **JOG**: touching the Trill seeks to that position without triggering
  notes. Sliding it moves the playhead and triggers crossed notes, with sample
  playback following the movement's direction and speed (limited to 4x).
  Holding still pauses sample playback; releasing resumes forward playback
  from the current playhead position. The switch does nothing.

Reverb, volume and pan are stored separately for each sample; BPM and jog
are global. Each setting retains its value after release and when another item
or sample is selected. If the Trill is held while changing effect, pressing a
preset, or selecting another sample while editing its effects, lift it and
touch again to adjust the new setting; this prevents an immediate jump.
The first touch is used, touch size is ignored, and position is inverted for
the backwards-mounted Trill. Effect changes are smoothed
over approximately 30 ms to reduce clicks. Reverb is a simple algorithmic
mono effect, not a sampled room; per-sample settings are stored only until
restart. Each sample has its own reverb buffers and processing, so adding
many samples increases memory and CPU use.

The Bela console prints a snapshot four times per second: encoder count,
selected sample and pen state; raw pot floats and mapped position/division
integers; and Trill active status, current and last positions, BPM, effect,
preset and reverb wet percentage.
`raw=-1` means no active touch; `mapped` is the last inverted position.
Diagnostics and I2C run in an auxiliary
task rather than the audio callback. The encoder's A and B input levels are
also printed; see the UART guide for diagnosing sample selection.

## LED matrix

The Bela Gem sends the pot position, pen mode, actual sequencer playhead and
BPM over UART to an ESP32 driving a 64×64 HUB75 panel. The display shows an
etch-a-sketch trail rather than a grid. The top menu shows the selected
sample's name, pen state and selected effect/preset in the sample's color,
against a dim background. Three horizontal lines mark the Y-division boundaries.
A vertical playhead follows the 64-position sequence across the canvas.
See [UART and HUB75 setup](UART_HUB75.md) for the ESP32
sketch, wiring, power, and Gem-specific UART setup.
