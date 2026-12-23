# ESP32 Oscilloscope

A stereo audio oscilloscope for the ESP32 and a 480×320 ILI9488 TFT, drawn in
the style of a green CRT screen.

![The oscilloscope in its enclosure, showing an audio waveform](docs/oscilloscope.jpg)

## Features

- Two ADC inputs sampled continuously by DMA at 24 kHz per channel; the trace
  shows the mix of both channels.
- Time window from 1 ms to 5 s, selected with a button or over serial.
- Rising-edge trigger with hysteresis for a stable picture.
- Min/max envelope view for long windows, so short peaks stay visible.
- No framebuffer and no full-screen clears, so the picture does not flash.
- Adjustable backlight brightness and a display hold.

## Hardware

- ESP32 development board (`esp32dev`)
- 3.5" 480×320 SPI display with an ILI9488 controller
- A push button
- A stereo audio input circuit (see below)

### Wiring

| Signal            | ESP32 GPIO |
| ----------------- | ---------- |
| Left audio        | 34         |
| Right audio       | 35         |
| Time-base button  | 13 (to GND, uses the internal pull-up) |
| TFT backlight     | 15 (PWM)   |
| TFT MOSI          | 23         |
| TFT MISO          | 19         |
| TFT SCLK          | 18         |
| TFT CS            | 27         |
| TFT DC            | 26         |
| TFT RST           | 25         |

The display pins are set in [`platformio.ini`](platformio.ini), the others in
[`src/config/AppConfig.h`](src/config/AppConfig.h).

Check how your display module drives its backlight. If the LED pin powers the
LEDs directly instead of switching a transistor, add one: a GPIO cannot supply
that current.

### Audio input

**Do not connect an audio signal straight to the ADC pins.** They accept only
0–3.3 V, while a line-level signal swings below ground and can damage the chip.

A common solution, per channel, is a series coupling capacitor followed by two
equal resistors from the ADC pin to 3V3 and GND, which centres the signal at
about 1.65 V. Keep the peaks within the supply range. The firmware removes the
resulting DC offset.

## Build and upload

The project uses [PlatformIO](https://platformio.org/). It needs Arduino-ESP32
3.x, so `platformio.ini` points at the
[pioarduino](https://github.com/pioarduino/platform-espressif32) platform. The
display library (TFT_eSPI) is installed automatically and configured by build
flags, so there is no `User_Setup.h` to edit.

```bash
pio run -t upload
```

```bash
pio device monitor
```

## Controls

### Button

Each press selects the next time window: 2, 4, 8, 12, 24, 50, 100, 200, 500,
800, 1000, 2000, 3500, 5000 ms. From a window that is not on this list, such as
the 20 ms default, the first press selects 2 ms. The value appears in the
top-right corner for three seconds.

### Serial commands

115200 baud, one command per line, case-insensitive.

| Command       | Effect                                   |
| ------------- | ---------------------------------------- |
| `TIME`        | Show the time window                     |
| `TIME <ms>`   | Set it, 1–5000 ms (`2.5` or `2,5`)       |
| `B`           | Show the backlight brightness            |
| `B <0..100>`  | Set it (`BRIGHTNESS` works too)          |
| `HOLD`        | Freeze or resume the display             |
| `HOLD ON/OFF` | Set the hold state explicitly            |
| `HELP`        | List the commands                        |

Settings are not stored: after a restart the window is 20 ms and the brightness
35%.

## How it works

**Acquisition.** The ESP32 continuous ADC driver alternates between the two
inputs. A task pinned to core 0 pairs the conversions, removes the DC offset of
each channel with a slow IIR estimate and stores the result. Drawing never waits
for a capture window.

**Buffers.** A ring buffer keeps the last 550 ms of raw stereo samples. A second
one keeps five seconds of min/max pairs at 1 kHz for longer windows. Each frame
copies only the history it needs, inside a short critical section.

**Trigger and drawing.** The trigger is the newest rising zero crossing of the
channel mix that still leaves a full window. The samples pass through a median
and a 1-2-1 filter, then are averaged or interpolated to 480 columns. Each
column is erased, its grid pixels restored and the new segment drawn. Windows
longer than the raw buffer are drawn as a filled amplitude band.

The target is 25 frames per second. On the original hardware, with a 40 MHz SPI
clock, this was reached at a 50 ms window, with a measured 23,999–24,000 stereo
samples per second. Set `ENABLE_SERIAL_DIAGNOSTICS` in `AppConfig.h` to print
both figures.

## Project layout

```
src/
  audio/           ADC/DMA acquisition
  config/          pins, tuning values, colours
  control/         serial commands and the button
  core/            hardware-independent logic, covered by the tests
  display/         TFT and backlight
  visualizations/  visualization interface, manager and the oscilloscope
test/              unit tests
```

A new visualization implements `IVisualization` and is activated through
`VisualizationManager`.

## Tests

The logic in `src/core` is tested on the development machine, without an ESP32.
A C++ compiler is required.

```bash
pio test -e native
```

## License

[MIT](LICENSE)
