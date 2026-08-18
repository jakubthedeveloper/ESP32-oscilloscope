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

The ring buffer stores 2,400 stereo samples (100 ms). The visualization manager
copies the newest 1,200 samples (50 ms) into a snapshot at render cadence. The
short critical section protects the snapshot from concurrent DMA-task writes;
all triggering and geometry calculations happen after the lock is released.

## Trigger and waveform

The oscilloscope averages the separately centered left and right channels. It
searches the snapshot for the newest rising zero crossing that still leaves a
complete 480-sample (20 ms) window. A 16-count hysteresis rejects small ADC noise.
If no crossing exists, it uses the newest complete window instead of freezing.

The 480 samples map directly to 480 horizontal pixels. Vertical gain is fixed and
clamped with headroom. The renderer restores only regions touched by previous
traces, redraws the static 10-by-8 grid, then draws two dim persistence traces and
a three-layer phosphor trace.

## Performance and future options

On the current ILI9488 SPI configuration (27 MHz), measured rendering is stable at
approximately 15.3–16.2 FPS while DMA sampling remains at 24 kSamples/s/channel.
The renderer deliberately avoids a full-screen framebuffer and full-screen clear.
Keeping the tested SPI clock, acquisition stability, connected 480-point trace,
glow, and two prior persistence traces was prioritized over a higher frame rate.

Time window, vertical scale, trigger hysteresis, persistence depth, and render
target are centralized in `src/config/AppConfig.h`. These are the natural future
`TIME`, `GAIN`, `TRIGGER`, and `PERSISTENCE` visualization options. The
`IVisualization` and `VisualizationOption` interfaces already expose the required
option model; the oscilloscope currently reports zero options, and global `MODE`
selection intentionally remains outside visualization classes.
