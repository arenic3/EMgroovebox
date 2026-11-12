# Bela Gem Stereo to ESP32 HUB75 display

This is a **one-way** UART link: Bela sends state; the ESP32 does not control
the sequencer. The sketch targets an original ESP32-WROOM DevKit and one
64×64 HUB75 panel with standard 1/32-scan wiring. A different panel driver or
scan layout may need different configuration. The ESP32 is programmed
separately, not built by the Bela IDE.

## What the screen shows

The top two rows show an orange marker for the actual current sequencer step,
one of 16 positions across the screen. The remaining 64×62 pixels show the
two calibrated pots as X and Y: Y increases upwards. Pen down draws a blue
trail; pen up erases it. A white pixel shows the current position. This trail
is a visual history, **not** a representation of stored sequencer patterns:
changing samples does not restore a sample-specific drawing. It clears when
the ESP32 restarts. On a UART interruption the last drawing stays visible,
and the next position starts a new stroke.

State is sent about 100 times per second over 115200 baud, 8 data bits, no
parity, 1 stop bit, no flow control. Frames are ASCII
`S,1,x,y,pen,step,bpm` followed by a newline, with a leading newline for
resynchronization. X is 0–63, Y is 0–61, pen 0 or 1, step 0–15, and BPM
1–255. The ESP32 rejects malformed or out-of-range frames. Updates can be
skipped under UART congestion; lines interpolate the positions that arrive.
UART work and I2C run on an auxiliary task, not in the audio callback.

## 1. Enable UART4 on Gem

This uses PocketBeagle 2 **P1.20 as UART4 TX** and `/dev/ttyS4`. The standard
UART4 overlay also claims P2.20 for RX, even though this project only sends.
Verify that **both** pins are accessible and not already used by your encoder,
Trill, other circuitry, or Bela's pin configuration before proceeding.

1. In the Bela IDE terminal, check whether the overlay exists:

   ```sh
   ls -l /boot/firmware/overlays/PB2-UART4.dtbo
   ```

   If missing, update your Gem image according to Bela's instructions; if it is
   still missing, follow the **Bela Gem and PocketBeagle 2** instructions in
   [Bela's device-tree overlay guide](https://learn.bela.io/using-bela/technical-explainers/device-tree-overlays/)
   to build and install `PB2-UART4.dtbo`. Do not use the legacy Bela/Mini
   UART4 overlay or pin numbers.
2. Back up the boot configuration before editing:

   ```sh
   sudo cp /boot/firmware/extlinux/extlinux.conf /boot/firmware/extlinux/extlinux.conf.bak
   sudo nano /boot/firmware/extlinux/extlinux.conf
   ```

   Find the `fdtoverlays` line for the active boot entry and **append**
   ` /overlays/PB2-UART4.dtbo` to that line. Keep all existing overlays,
   including Bela's. Do not add a second `fdtoverlays` line or overwrite the
   existing entries.
3. Save, reboot, reconnect, and check:

   ```sh
   ls /proc/device-tree/chosen/overlays/
   ls -l /dev/ttyS4
   ```

   If an overlay fails, other overlays including Bela's may not load. Restore
   the backup by editing the SD card's boot partition on a computer if the
   board fails to boot, then follow Bela's troubleshooting instructions.
   The device file alone does not prove the TX pin is correctly muxed. Check
   for conflicts or a serial console claiming the port. The Bela application
   user needs permission to open `/dev/ttyS4`.

## 2. Wire UART

With power off, connect **Gem P1.20 / UART4 TX → ESP32 GPIO34 / RX** and
**Gem GND → ESP32 GND**. Use the PB2/Gem pin diagram to identify P1.20 and
a ground pin: P1.20 is a physical header pin, not digital channel 20.
Both UART signals are 3.3 V logic. No ESP32 TX connection is needed; leave
P2.20 unconnected. Do not connect this RX to 5 V or connect two TX pins.
GPIO34 is input-only, which is fine for RX.

## 3. Wire and power the panel

Connect the ESP32 to the panel's **IN** connector, preferably through a
5 V-powered 74AHCT/HCT level-shifting HUB75 adapter. Its pinout must match
this table or the `pins` initializer in the sketch must be changed. All
signals go from the ESP32 to the panel. Connect panel, adapter, ESP32, and
Gem grounds together.

| HUB75 signal | ESP32 GPIO | HUB75 signal | ESP32 GPIO |
| --- | ---: | --- | ---: |
| R1 | 25 | R2 | 14 |
| G1 | 26 | G2 | 33 |
| B1 | 27 | B2 | 13 |
| A | 23 | B | 19 |
| C | 18 | D | 17 |
| E | 32 | CLK | 16 |
| LAT / STB | 22 | OE | 21 |

Use the panel's specified, sufficiently rated **regulated 5 V supply** on
its power connector, with appropriately sized wires; do not power the panel
from a Bela or ESP32 GPIO or 3.3 V rail. Check panel current requirements.
Power the ESP32 separately through its supported USB/5 V input, and avoid
unintended backfeeding between supplies. The suggested output mapping avoids
ESP32 boot strapping pins. If you change it to match an adapter, beware that
GPIO 0, 2, 5, 12 and 15 are strapping pins: incorrect levels at reset can
prevent boot or select an unsafe flash voltage. GPIO 6–11 are used by flash
and GPIO 34–39 are input-only.

## 4. Flash the ESP32

1. Install the Espressif ESP32 board package in Arduino IDE. Select
   **ESP32 Dev Module** and the ESP32's USB port.
2. Install **ESP32 HUB75 LED MATRIX PANEL DMA Display** (tested against API
   version 3.1.0) and its Adafruit GFX dependency through Library Manager.
3. Open `esp32/HUB75Display/HUB75Display.ino`; keep `DisplayProtocol.h` in
   the same sketch folder. Build and upload. Open the ESP32 USB Serial Monitor
   at 115200 baud. This USB console is separate from UART1 on GPIO34.
4. Copy the Bela project files as described in the README, configure WAV
   filenames and pot calibration, then run the Bela project. The Bela
   console should report that UART opened; the ESP32 console should report
   `Bela UART state received`. With pen down, turning the pots draws; pen up
   erases. The orange marker advances as the sequencer plays.

The default HUB75 driver setting is `SHIFTREG`. If your panel uses e.g.
FM6126A or a nonstandard scan pattern, consult the panel documentation and
the library's examples; setting `config.driver` or a different mapping may
be necessary. Begin with the low configured brightness and the correct PSU.

## Troubleshooting

- `UART: cannot open`: confirm the overlay, device name and permissions. The
  app keeps audio running and retries; check the Bela console for errors.
- ESP32 says it is waiting: check TX→RX, shared ground, GPIO34, baud and
  pinmux; do not attach a second program to the port while Bela is running.
- Garbled or blank panel: check IN vs OUT, E, pin mapping, scan and driver
  type, 5 V power, common ground and logic level shifting.
- If `encoder=` stays zero, rotate slowly and watch `A_edges`, `B_edges`, and
  `invalid` in the Bela console. Both edge counts should increase; `invalid`
  counts simultaneous two-bit changes. If one count remains zero, check its
  pin and pull-up; if invalid changes dominate, check the wiring and signal
  quality. Confirm channel numbers against the Gem pinout, common ground and
  external 3.3 V pull-ups. The display link does not itself fix encoder
  selection.
