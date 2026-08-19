# Oscilloscope first implementation

## Project structure

- `src/main.cpp` initializes the display, audio input, and visualization manager.
- `src/config/` contains hardware-independent tuning values and the CRT palette.
- `src/audio/` owns ADC/DMA acquisition, DC removal, and the stereo ring buffer.
- `src/display/` owns TFT initialization and access to the drawing surface.
- `src/visualizations/` contains the common visualization/options interfaces, the
  visualization manager, and the oscilloscope implementation.

## Audio acquisition

The ESP32 continuous ADC driver alternates ADC1 channel 6 (GPIO34) and ADC1
channel 7 (GPIO35) using DMA. A FreeRTOS task pinned to core 0 reads DMA frames,
pairs left/right conversions, removes each channel's DC offset with an independent
slow fixed-point IIR estimate, and writes centered stereo samples to the ring
buffer. TFT rendering never waits for a capture window.

The configured aggregate conversion rate is 48 kSamples/s. On the target board,
serial diagnostics measured 23,999–24,000 stereo samples/s, or effectively the
requested 24 kSamples/s per channel.

## Ring buffer and snapshots

The raw ring buffer stores 13,200 stereo samples (550 ms), providing 500 ms plus
trigger search history. A separate 1 kHz mono min/max envelope stores up to five
seconds for longer time bases. At render cadence, the visualization manager copies
only the raw or envelope history requested by the active time base. Buffers are
dynamically allocated during startup to avoid exhausting static DRAM. A short
critical section protects each snapshot from concurrent DMA-task writes;
all triggering and geometry calculations happen after the lock is released.

For time bases longer than the raw history, each display column renders the
min/max envelope as one filled amplitude band rather than as two independent
boundary traces.

## Trigger and waveform

The oscilloscope averages the separately centered left and right channels. It
searches the snapshot for the newest rising zero crossing that still leaves a
complete 480-sample (20 ms) window. A 16-count hysteresis rejects small ADC noise.
If no crossing exists, it uses the newest complete window instead of freezing.

The selected samples map to 480 horizontal pixels. Source samples are box-filtered
when multiple samples map to one pixel and linearly interpolated for very short
windows. A three-pixel Bresenham-connected core with a one-pixel dim outer glow
maximizes visibility against the pure-black background. Vertical gain is fixed
and clamped with headroom. For every column,
the renderer erases the old segment, immediately restores only the affected grid
pixels, and draws the new trace. There is no visible full-screen erase phase and
no temporal persistence pass.

## Performance and future options

With the ILI9488 SPI clock increased from 27 to 40 MHz, measured rendering is
25.0 FPS at a 50 ms time base. DMA sampling remains at 23,999–24,000
samples/s/channel. The renderer deliberately avoids a full-screen framebuffer,
full-screen clear, and expensive persistence passes.

Time window, vertical scale, trigger hysteresis, and render target are centralized
in `src/config/AppConfig.h`. These are the natural future `TIME`, `GAIN`, and
`TRIGGER` visualization options. The
`IVisualization` and `VisualizationOption` interfaces already expose the required
option model; the oscilloscope currently reports zero options, and global `MODE`
selection intentionally remains outside visualization classes.

## Temporary serial control

Until touch input is available, `src/control/SerialControl.*` provides a small
line-based control interface at 115200 baud. `TIME <ms>` changes the oscilloscope
window at runtime in the 1–5,000 ms range, `TIME` reports its current value, and
`HOLD` toggles display refresh while ADC acquisition continues. `HOLD ON` and
`HOLD OFF` set the state explicitly, and `HELP` prints the command list. Both
decimal dots and commas are accepted. Settings are intentionally volatile and
return to their defaults after a restart.

The display backlight is connected to GPIO15 and driven by 20 kHz, 8-bit PWM.
`B <0..100>` sets its duty cycle and `B` reports the current percentage. The
longer `BRIGHTNESS` form remains available as an alias. Brightness defaults to
35% after startup.

GPIO 13 is configured with the internal pull-up resistor as a time-base button.
Each press cycles through 2, 4, 8, 12, 24, 50, 100, 200, 500, 800, 1,000,
2,000, 3,500 and 5,000 ms. The current numeric value is drawn without a label
in the top-right corner of the display for three seconds after a change.
