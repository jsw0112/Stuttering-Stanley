# Stutter Sampler

A sampler instrument plugin (VST3 / AU / Standalone) built with JUCE 9. Drag in an audio file, play it chromatically from a keyboard, and stutter-loop a slice of it, with the loop length either tempo-synced (1/1 to 1/64, including triplets) or set in milliseconds.

## Building

Each push triggers GitHub Actions, which builds a universal macOS binary (Intel + Apple Silicon, macOS 11+). Download the `StutterSampler-mac` artifact from the run's page. See `INSTALL.txt` for install steps.

To build locally:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target StutterSampler_All
```

Add `-DSTUTTER_BUILD_TESTS=ON` and build `RenderTest` to run the offline audio tests.

## Parameters

| Knob | What it does |
|---|---|
| Stutter | On: holding a note loops a slice. Off: plays the sample once. |
| Sync | On: Rate is a note value that follows host tempo. Off: Rate is 5 ms to 2 s. |
| Rate | Loop/slice length |
| Start | Where in the sample the slice starts (also click/drag on the waveform) |
| Fade | 0% = hard chop, 100% = soft gate |
| Attack / Release | Amplitude envelope per note |
| Root | Key that plays the sample at original pitch (default C3) |
| Gain | Output level |

Pitch bend covers ±2 semitones. 16-voice polyphony.

JUCE is used under the AGPLv3 / JUCE licence.
