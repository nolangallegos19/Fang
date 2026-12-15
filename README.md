# Fang: FET compressor for trap vocals (VST3 / AU / Standalone)

Fang is a fast FET-style compressor built for vocals that switch between rapid-fire rap and melodic singing.

![Fang](docs/screenshot.png)

## Controls
- **Input**: pushes the signal into a fixed threshold (-18 dBFS). More input = more compression and more grit.
- **Output**: level of the compressed signal. With Mix below 100%, it also sets the compressed side against the dry (dry is never touched by Input or Output).
- **Attack**: 20 to 800 microseconds. **Release**: 50 ms to 1.1 s.
- **Ratio**: 4:1, 8:1, 12:1, 20:1, and **ALL**, an all-buttons mode that over-compresses past the threshold, adds grit and pumps.
- **Flow**: adaptive release. Fang listens to how choppy the vocal is. On dense rap (syllables with gaps) the release gets up to 2x faster so every word is caught and the gaps recover. On held, melodic notes it gets up to 4x slower so the note stays smooth and doesn't pump. The amount scales with the knob; 0% is a plain fixed release. The RAP/SING indicator and the coloured strip under the history show what it's hearing.
- **Color**: FET grit. Asymmetric saturation that gets stronger as gain reduction increases.
- **SC HPF**: high-pass filter on the detector only (Off to 500 Hz), so low end and plosives don't over-trigger. **Listen** lets you hear the detector signal.
- **Mix**: parallel compression.
- **Oversampling**: Off / 2x (default) / 4x.

The history view shows the last 6 seconds: input level against the threshold (grey), output (white), and gain reduction hanging from the top (green).

## Build on a Mac
Needs the Xcode Command Line Tools and CMake.

```bash
cd Fang
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j8
```

The first configure downloads JUCE 8.0.15. After the build, the plugins are copied to:
- `~/Library/Audio/Plug-Ins/VST3/Fang.vst3`
- `~/Library/Audio/Plug-Ins/Components/Fang.component`

Rescan plugins in your DAW. For Logic, check the AU with `auval -v aufx Fang Nlan`.

## Tests
```bash
cmake -B build-tests -DFANG_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests --target FangTests
./build-tests/FangTests_artefacts/Release/FangTests
```
They check transparency below threshold, the static ratio curves, that parallel mix doesn't comb-filter, that the Flow detector reads rap as dense and held notes as sustained, and that extreme settings stay stable.

## Layout
- `Source/DSP/FetCompressor.h`: detector, gain computer, Flow (adaptive release) and FET colour
- `Source/PluginProcessor.*`: parameters, oversampling, parallel mix, metering
- `Source/UI/`: history display, gain-reduction meter, look and feel
