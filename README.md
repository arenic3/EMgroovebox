# EMgroovebox

A simple, sample-based 16-step sequencer for Bela. Each sample has its own
16-step row, so several samples can play at the same time. Patterns start
empty and are kept in RAM until the project stops.

## Setup

Copy `render.cpp`, `StepSequencer.h`, `DisplayUart.h`, and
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
| X potentiometer | analog input 1 | Select step 1–16 |
| Y potentiometer | analog input 2 | Set velocity 0–127 |
| Encoder A, B | digital inputs 1, 2 | Rotate to select a sample |
| Encoder switch | digital input 3 | Press to toggle pen down / pen up |
| Trill Bar | I2C bus 1 SDA and SCL | Touch position sets tempo 60–180 BPM |

Wire potentiometers between 3.3 V and ground, with their wipers
to the analog inputs. Use 3.3 V-compatible signals and common ground. The
encoder inputs and switch are active-low and need suitable 3.3 V pull-up
resistors; connect the other switch contacts to ground. Do not feed 5 V into
Bela inputs. Check the Bela pinout and Trill wiring for your specific board.
The encoder expects four quadrature transitions per detent; reverse A and B
or change `kEncoderDirection` if it turns backwards.

The default pot calibration assumes the original Bela's 0–4.096 V ADC range,
so a 3.3 V pot supply reads about `0.806` at maximum. Check the console's raw
X/Y values at both ends of each pot and adjust `kStepPotMin`, `kStepPotMax`,
`kVelocityPotMin`, and `kVelocityPotMax` to match your board and wiring. This
is especially important on Gem: do not assume the original Bela calibration.

With the pen down, the selected sample's selected step is continuously set
to the Y pot's velocity. Moving the X pot draws through the steps it visits.
With the pen up, the selected sample's selected step is continuously erased,
regardless of Y. If that step's sample is still sounding, erasing also stops
its current playback. Switching samples or pen modes immediately edits the
current step; there is no non-editing navigation mode. Each sample has an
independent row.
A step retriggers its sample, cutting off an earlier playback of that same
sample; different samples can overlap. Touching the Trill changes tempo
immediately, and releasing it keeps the last tempo. The first touch is used;
touch size is ignored. The initial tempo is 120 BPM. Position is mapped to
integer BPM; it changes sequencer tempo, not the pitch of individual samples.

The Bela console prints a snapshot four times per second: encoder count,
selected sample and pen state; raw pot floats and mapped step/velocity
integers; and Trill active status, current and last positions, and BPM.
`current=-1` means no active touch. Diagnostics and I2C run in an auxiliary
task rather than the audio callback. The encoder's A and B input levels are
also printed; see the UART guide for diagnosing sample selection.

## LED matrix

The Bela Gem sends the pot position, pen mode, actual sequencer playhead and
BPM over UART to an ESP32 driving a 64×64 HUB75 panel. The display shows an
etch-a-sketch trail rather than a grid. The top menu shows the selected
sample's name, color and pen state; the marker on the bottom row follows the
16-step playhead. See [UART and HUB75 setup](UART_HUB75.md) for the ESP32
sketch, wiring, power, and Gem-specific UART setup.
