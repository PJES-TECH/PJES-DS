# PJES DS | PJES DE-ESSER

PJES DS is a professional frequency-selective de-esser with a premium British analogue
hardware interface. It uses a stereo-linked band-limited detector, ratio and soft-knee
gain reduction, parallel dry/wet mixing, makeup gain, DIFF and FILTER audition, and
JUCE oversampling.

## Supported targets

- Windows 10/11 x64: VST3
- macOS 10.13 or newer, Intel x86_64: Audio Unit (AU)

Linux plugin formats and Linux CI targets are intentionally not supported.

## Controls

- **PROCESSING:** detector threshold, -40 dB to 0 dB
- **INTENSITY:** ratio, 1:1 to 12:1
- **SHARPNESS:** soft-knee width, 1 to 20 dB
- **MAKE UP:** output gain, -6 dB to +12 dB
- **MIX:** dry/wet blend, 0% to 100%
- **Frequency:** HIGH (5-10 kHz), HI-END (5-20 kHz), LOW-HI (1-4 kHz), MID-HI (2-4 kHz)
- **Oversampling:** 1x, 2x, 4x, or 8x
- **DIFF:** audition the removed signal
- **FILTER:** audition the detector band

## Presets

The plugin includes 15 factory presets for vocal, instrument, overhead, and mix-bus use.
User presets use the `.pjespreset` extension and are stored under:

- Windows: `%APPDATA%/PJES Technologies/PJES DS/Presets`
- macOS: `~/Library/Application Support/PJES Technologies/PJES DS/Presets`

## DSP architecture

The detector uses cascaded high-pass and low-pass Butterworth-style second-order stages,
a stereo-linked audio-rate envelope follower, soft-knee thresholding, ratio gain reduction,
release smoothing, and wideband output attenuation. Oversampling uses
`juce::dsp::Oversampling<float>` with anti-alias filtering. The audio processor and editor
communicate through `AudioProcessorValueTreeState` and atomic meter values.

## Build

Requirements: CMake 3.22+, C++17, JUCE 9.0.6 fetched automatically by CMake.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

On Windows use a 64-bit Visual Studio generator:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```

On macOS use Xcode and force Intel:

```bash
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES=x86_64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=10.13
cmake --build build --config Release --parallel
```

## Version

Initial version: 1.0.0
