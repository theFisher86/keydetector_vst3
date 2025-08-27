# KeyDetector (JUCE)

A lightweight real‑time key detection plugin. It computes a chromagram from the short‑time magnitude spectrum, smooths over time, then correlates with Krumhansl–Schmuckler key profiles (major/minor) to determine the most likely key. It displays the detected key in the UI and exposes it to the host via a non-automatable Choice parameter (0–23) that updates periodically.

## Build

1. Install CMake (>=3.19) and a C++17 compiler.
2. Get JUCE: `git submodule add https://github.com/juce-framework/JUCE.git` (or set `JUCE_DIR` to your JUCE path in CMakeLists.txt).
3. Configure & build:
   ```bash
   cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release
   ```
4. The built plugin will be copied to your system plugin folder if supported by JUCE; otherwise, grab it from `build/KeyDetector_*` output directory.

## How it works
- Frames audio into windows (default 4096 samples, hop 2048).
- Hann window -> FFT (JUCE `dsp::FFT`).
- Map magnitudes to 12 pitch classes (A..G#) across ~100–5000 Hz with triangular weighting on log-frequency bins.
- Exponential temporal smoothing of chroma.
- Correlate with major/minor key profiles; pick the max response with hysteresis to reduce flicker.

## Parameters
- **Key** (choice, read-only-ish): 24 choices (C major..B major, C minor..B minor). Updated by background timer.
- **Sensitivity** (0..1): impacts smoothing and decision hysteresis.
- **LowCut/HighCut**: band-limit the analyzed frequencies.

## Notes
This is a pedagogical-quality but practical detector; for production analysis, consider HPCP, tuning estimation, and beat-aligned averaging.
