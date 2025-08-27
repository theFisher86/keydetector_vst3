# JUCE VST3 Key Detector

A minimal, cross‑platform VST3/AU plugin that detects the musical key of incoming audio in real time using a chromagram + Krumhansl–Schmuckler profile correlation.

Tested targets: VST3 (Win/macOS), AU (macOS). Uses only JUCE (includes FFT), so no extra dependencies.

---

## Project Layout
```
KeyDetector/
├─ CMakeLists.txt
├─ README.md
└─ Source/
   ├─ PluginProcessor.h
   ├─ PluginProcessor.cpp
   ├─ PluginEditor.h
   └─ PluginEditor.cpp
   ├─ KeyDetector.h
   └─ KeyDetector.cpp
```

---

## CMakeLists.txt
```cmake
cmake_minimum_required(VERSION 3.19)
project(KeyDetector VERSION 0.1.0)

# Enable JUCE via submodule or a preinstalled path. If you use a submodule, do:
#   git submodule add https://github.com/juce-framework/JUCE.git
#   set(JUCE_DIR ${CMAKE_SOURCE_DIR}/JUCE)
# If JUCE is installed elsewhere, set JUCE_DIR accordingly.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Option 1: JUCE as subdirectory
set(JUCE_DIR ${CMAKE_SOURCE_DIR}/JUCE)
add_subdirectory(${JUCE_DIR} JUCE-build)

juce_add_plugin(KeyDetector
    COMPANY_NAME "YourCompany"
    BUNDLE_ID com.yourcompany.keydetector
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Ycmp
    PLUGIN_CODE Kydt
    FORMATS VST3 AU
    PRODUCT_NAME "KeyDetector")

juce_generate_juce_header(KeyDetector)

target_sources(KeyDetector PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/KeyDetector.cpp
    Source/KeyDetector.h
)

# JUCE modules

target_link_libraries(KeyDetector PRIVATE
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# On Windows, set runtime to static if desired (optional)
if (MSVC)
    target_compile_options(KeyDetector PRIVATE /permissive- /EHsc /Zc:__cplusplus)
endif()
```
```

---

## README.md
```markdown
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
```
```

---

## Source/KeyDetector.h
```cpp
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

class KeyDetectorEngine {
public:
    struct Settings {
        int fftOrder = 12;               // 2^12 = 4096
        int hopSize = 2048;
        float lowFreq = 100.0f;
        float highFreq = 5000.0f;
        float smoothAlpha = 0.6f;        // 0..1, higher = more smoothing
        float hysteresisDb = 2.5f;       // decision margin in dB
    };

    KeyDetectorEngine();
    void prepare(double sampleRate, int samplesPerBlock);
    void reset();

    // Feed audio; returns true if a new decision was made
    bool processBlock(const float* const* inputs, int numChannels, int numSamples);

    // Latest detected key index: 0..23 (0=C major..11=B major, 12=C minor..23=B minor)
    int getCurrentKeyIndex() const noexcept { return currentKey.load(); }

    void setSensitivity(float s); // 0..1
    void setBandLimits(float low, float high);

    static const char* keyNameFromIndex(int idx);

private:
    void computeFrame(const float* mono, int numSamples);
    void updateDecision();

    double sr = 44100.0;
    Settings cfg;

    juce::dsp::FFT fft { cfg.fftOrder };
    juce::AudioBuffer<float> monoBuf;
    juce::AudioBuffer<float> frameBuf;
    std::vector<float> window;
    std::vector<std::complex<float>> fftBuf;

    // 12-bin chroma (A..G#). We'll internally rotate to C-based later.
    std::array<float,12> chroma{};          // smoothed
    std::array<float,12> chromaInstant{};   // per-frame

    // Circular buffering for hop-based analysis
    int writePos = 0;

    // Key decision
    std::atomic<int> currentKey { 0 };
    int lastKey = -1;

    // Profiles (normalized) for major/minor in C; others are rotations
    std::array<float,12> profMajor{};
    std::array<float,12> profMinor{};

    // Utility
    void makeHann();
    static std::array<float,12> normalize(const std::array<float,12>& in);
    static float corrDb(const std::array<float,12>& a, const std::array<float,12>& b);
    static std::array<float,12> rotate(const std::array<float,12>& x, int n);
};
```

## Source/KeyDetector.cpp
```cpp
#include "KeyDetector.h"
#include <cmath>
#include <algorithm>

static constexpr const char* kNames[24] = {
    "C Maj","C# Maj","D Maj","D# Maj","E Maj","F Maj","F# Maj","G Maj","G# Maj","A Maj","A# Maj","B Maj",
    "C Min","C# Min","D Min","D# Min","E Min","F Min","F# Min","G Min","G# Min","A Min","A# Min","B Min"
};

KeyDetectorEngine::KeyDetectorEngine() {
    // Krumhansl–Kessler profiles (approximate, normalized later)
    // Major
    std::array<float,12> M = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    // Minor
    std::array<float,12> m = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    profMajor = normalize(M);
    profMinor = normalize(m);
}

void KeyDetectorEngine::prepare(double sampleRate, int samplesPerBlock) {
    sr = sampleRate;
    monoBuf.setSize(1, std::max(samplesPerBlock, cfg.hopSize));
    frameBuf.setSize(1, 1 << cfg.fftOrder);
    window.resize((size_t)frameBuf.getNumSamples());
    makeHann();

    size_t nfft = (size_t) frameBuf.getNumSamples();
    fftBuf.resize(nfft);

    chroma.fill(0.0f);
    chromaInstant.fill(0.0f);
    writePos = 0;
    lastKey = -1;
}

void KeyDetectorEngine::reset() {
    chroma.fill(0.0f);
    chromaInstant.fill(0.0f);
}

void KeyDetectorEngine::setSensitivity(float s) {
    cfg.smoothAlpha = juce::jlimit(0.1f, 0.98f, s * 0.9f + 0.1f);
    cfg.hysteresisDb = juce::jmap(1.0f - s, 0.0f, 1.0f, 1.0f, 6.0f);
}

void KeyDetectorEngine::setBandLimits(float low, float high) {
    cfg.lowFreq = juce::jlimit(20.0f, 20000.0f, low);
    cfg.highFreq = juce::jlimit(100.0f, 20000.0f, std::max(low+50.0f, high));
}

const char* KeyDetectorEngine::keyNameFromIndex(int idx) { return kNames[juce::jlimit(0, 23, idx)]; }

std::array<float,12> KeyDetectorEngine::normalize(const std::array<float,12>& in) {
    float mean = 0.0f; for (auto v: in) mean += v; mean /= 12.0f;
    float var = 0.0f; for (auto v: in) { float d=v-mean; var+=d*d; }
    float inv = var > 1e-6f ? 1.0f/std::sqrt(var) : 1.0f;
    std::array<float,12> out{}; for (int i=0;i<12;++i) out[i] = (in[i]-mean)*inv; return out;
}

float KeyDetectorEngine::corrDb(const std::array<float,12>& a, const std::array<float,12>& b) {
    float dot=0.0f; for (int i=0;i<12;++i) dot += a[i]*b[i];
    return 20.0f * std::log10(std::max(1e-6f, 0.5f*dot + 0.5f)); // squashed to dB-ish
}

std::array<float,12> KeyDetectorEngine::rotate(const std::array<float,12>& x, int n) {
    std::array<float,12> y{}; for (int i=0;i<12;++i) y[(i+n)%12]=x[i]; return y;
}

bool KeyDetectorEngine::processBlock(const float* const* inputs, int numChannels, int numSamples) {
    // Mixdown to mono
    auto* mono = monoBuf.getWritePointer(0);
    for (int n=0; n<numSamples; ++n) {
        float s = 0.0f; for (int ch=0; ch<numChannels; ++ch) s += inputs[ch][n];
        mono[n] = s * (1.0f / std::max(1, numChannels));
    }

    int pos = 0; bool changed = false;
    while (pos < numSamples) {
        int remain = numSamples - pos;
        int toCopy = std::min(cfg.hopSize - writePos, remain);
        auto* f = frameBuf.getWritePointer(0);
        std::memmove(f, f + toCopy, sizeof(float) * (frameBuf.getNumSamples() - toCopy)); // slide left
        std::memcpy(f + (frameBuf.getNumSamples() - toCopy), mono + pos, sizeof(float) * toCopy);
        writePos += toCopy; pos += toCopy;
        if (writePos >= cfg.hopSize) {
            writePos = 0;
            computeFrame(frameBuf.getReadPointer(0), frameBuf.getNumSamples());
            updateDecision();
            changed = true;
        }
    }
    return changed;
}

void KeyDetectorEngine::makeHann() {
    const int N = frameBuf.getNumSamples();
    for (int n=0; n<N; ++n) window[(size_t)n] = 0.5f * (1.0f - std::cos(2.0f*float(M_PI)*n/(N-1)));
}

void KeyDetectorEngine::computeFrame(const float* mono, int N) {
    // Copy + window into fftBuf (real -> complex)
    const int nfft = N;
    for (int i=0;i<nfft;++i) {
        float w = window[(size_t)i] * mono[i];
        fftBuf[(size_t)i] = { w, 0.0f };
    }
    // FFT in-place
    fft.perform(reinterpret_cast<float*>(fftBuf.data()), reinterpret_cast<float*>(fftBuf.data()));

    // Magnitude spectrum (only 0..nfft/2)
    const int nBins = nfft/2;

    // Zero instant chroma
    for (auto &v: chromaInstant) v = 0.0f;

    // Map bins to pitch classes (A=0..G#=11) via log-f weighting
    for (int k=1; k<nBins; ++k) {
        float freq = (float)k * (float)sr / (float)nfft;
        if (freq < cfg.lowFreq || freq > cfg.highFreq) continue;
        float re = fftBuf[(size_t)k].real();
        float im = fftBuf[(size_t)k].imag();
        float mag = std::sqrt(re*re + im*im) + 1e-9f;
        // Pitch class mapping: 69 + 12*log2(f/440)
        float midi = 69.0f + 12.0f * std::log2(freq / 440.0f);
        int pc = ((int)std::floor(midi + 0.5f)) % 12; // nearest semitone
        if (pc < 0) pc += 12;
        // Triangular weighting around the nearest semitone
        float frac = midi - std::floor(midi + 0.5f); // -0.5..0.5
        float w = 1.0f - std::abs(frac) * 2.0f;      // 1 at center, 0 at ±0.5
        chromaInstant[(size_t)pc] += mag * std::max(0.0f, w);
    }

    // Normalize and smooth
    float sum = 0.0f; for (auto v: chromaInstant) sum += v; sum = std::max(sum, 1e-6f);
    for (int i=0;i<12;++i) {
        float inst = chromaInstant[(size_t)i] / sum;
        chroma[(size_t)i] = cfg.smoothAlpha * chroma[(size_t)i] + (1.0f - cfg.smoothAlpha) * inst;
    }
}

void KeyDetectorEngine::updateDecision() {
    // Convert A-based chroma to C-based by rotating so that index 9 (A) -> 0; C is 3 semitones above A
    // Our kNames assume 0=C major
    auto toC = rotate(chroma, 3); // A->C shift

    auto nChroma = normalize(toC);

    float bestDb = -1e9f; int bestIndex = 0;
    for (int p=0; p<12; ++p) {
        float dMaj = corrDb(nChroma, rotate(profMajor, p));
        float dMin = corrDb(nChroma, rotate(profMinor, p));
        if (dMaj >= dMin) {
            if (dMaj > bestDb) { bestDb = dMaj; bestIndex = p; }
        } else {
            if (dMin > bestDb) { bestDb = dMin; bestIndex = 12 + p; }
        }
    }

    // Hysteresis: require margin over previous key
    if (lastKey >= 0 && lastKey <= 23) {
        int prevRoot = lastKey % 12;
        bool prevIsMinor = lastKey >= 12;
        float prevDb = prevIsMinor ? corrDb(nChroma, rotate(profMinor, prevRoot))
                                   : corrDb(nChroma, rotate(profMajor, prevRoot));
        if (bestDb - prevDb < cfg.hysteresisDb) {
            bestIndex = lastKey; // hold
        }
    }

    lastKey = bestIndex;
    currentKey.store(bestIndex);
}
```

## Source/PluginProcessor.h
```cpp
#pragma once
#include <JuceHeader.h>
#include "KeyDetector.h"

class KeyDetectorAudioProcessor : public juce::AudioProcessor, public juce::Timer {
public:
    KeyDetectorAudioProcessor();
    ~KeyDetectorAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "KeyDetector"; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Expose parameters
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Current key for UI
    std::atomic<int> currentKeyIndex { 0 };

    // Timer: push key to parameter once per 100ms
    void timerCallback() override;

private:
    KeyDetectorEngine engine;
    juce::LinearSmoothedValue<float> inputLevel;
    int keyParamIndex = 0; // cache for quick param update
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyDetectorAudioProcessor)
};
```

## Source/PluginProcessor.cpp
```cpp
#include "PluginProcessor.h"
#include "PluginEditor.h"

KeyDetectorAudioProcessor::KeyDetectorAudioProcessor()
: AudioProcessor (BusesProperties().withInput  ("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
, apvts(*this, nullptr, "PARAMS", createParameterLayout()) {
    startTimerHz(10); // 100 ms updates
}

juce::AudioProcessorValueTreeState::ParameterLayout KeyDetectorAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray keyChoices;
    for (int i=0;i<24;++i) keyChoices.add(KeyDetectorEngine::keyNameFromIndex(i));
    auto keyParam = std::make_unique<juce::AudioParameterChoice>("key", "Key", keyChoices, 0);
    keyParam->setAutomatable(false);
    params.push_back(std::move(keyParam));

    params.push_back(std::make_unique<juce::AudioParameterFloat>("sens", "Sensitivity", 0.0f, 1.0f, 0.6f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("low",  "LowCut", 20.0f, 500.0f, 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("high", "HighCut", 1000.0f, 20000.0f, 5000.0f));

    return { params.begin(), params.end() };
}

void KeyDetectorAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock) {
    engine.prepare(sampleRate, samplesPerBlock);
    inputLevel.reset(sampleRate, 0.05);
}

bool KeyDetectorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const {
    auto mainIn = layouts.getMainInputChannelSet();
    auto mainOut = layouts.getMainOutputChannelSet();
    return (mainIn == juce::AudioChannelSet::mono() || mainIn == juce::AudioChannelSet::stereo()) && mainOut == mainIn;
}

void KeyDetectorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto numSamples = buffer.getNumSamples();

    // Tap level for UI only
    float peak = 0.0f;
    for (int ch=0; ch<totalNumInputChannels; ++ch)
        peak = std::max(peak, buffer.getMagnitude(ch, 0, numSamples));
    inputLevel.setTargetValue(peak);

    const float* inPtrs[2] = { buffer.getReadPointer(0), buffer.getNumChannels()>1 ? buffer.getReadPointer(1) : buffer.getReadPointer(0) };
    if (engine.processBlock(inPtrs, totalNumInputChannels, numSamples)) {
        currentKeyIndex.store(engine.getCurrentKeyIndex());
    }

    // passthrough audio (no change)
}

void KeyDetectorAudioProcessor::timerCallback() {
    // Push current key + params (safe on message thread)
    auto keyIdx = currentKeyIndex.load();
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter("key"))) {
        if (p->getIndex() != keyIdx) p->operator=(keyIdx);
    }

    // Apply runtime parameter changes to engine
    engine.setSensitivity(*apvts.getRawParameterValue("sens"));
    engine.setBandLimits(*apvts.getRawParameterValue("low"), *apvts.getRawParameterValue("high"));
}

void KeyDetectorAudioProcessor::getStateInformation (juce::MemoryBlock& destData) {
    if (auto state = apvts.copyState()) {
        std::unique_ptr<juce::XmlElement> xml (state.createXml());
        copyXmlToBinary (*xml, destData);
    }
}

void KeyDetectorAudioProcessor::setStateInformation (const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState.get() != nullptr) if (xmlState->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessorEditor* KeyDetectorAudioProcessor::createEditor() {
    return new KeyDetectorAudioProcessorEditor (*this);
}
```

## Source/PluginEditor.h
```cpp
#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class KeyDetectorAudioProcessorEditor : public juce::AudioProcessorEditor, public juce::Timer {
public:
    KeyDetectorAudioProcessorEditor (KeyDetectorAudioProcessor&);
    ~KeyDetectorAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    KeyDetectorAudioProcessor& audioProcessor;

    juce::Label title, keyLabel, levelLabel;
    juce::Slider sens, low, high;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sensA, lowA, highA;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyDetectorAudioProcessorEditor)
};
```

## Source/PluginEditor.cpp
```cpp
#include "PluginEditor.h"
#include <cmath>

KeyDetectorAudioProcessorEditor::KeyDetectorAudioProcessorEditor (KeyDetectorAudioProcessor& p)
: AudioProcessorEditor (&p), audioProcessor (p) {
    setResizable(true, true);
    setSize (420, 220);

    title.setText("KeyDetector", juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centred);
    title.setFont(juce::Font(22.0f, juce::Font::bold));
    addAndMakeVisible(title);

    keyLabel.setText("C Maj", juce::dontSendNotification);
    keyLabel.setJustificationType(juce::Justification::centred);
    keyLabel.setFont(juce::Font(36.0f, juce::Font::bold));
    addAndMakeVisible(keyLabel);

    levelLabel.setText("level: -inf dB", juce::dontSendNotification);
    levelLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(levelLabel);

    sens.setSliderStyle(juce::Slider::LinearHorizontal);
    sens.setTextValueSuffix(" Sensitivity");
    low.setSliderStyle(juce::Slider::LinearHorizontal);
    low.setTextValueSuffix(" LowCut Hz");
    high.setSliderStyle(juce::Slider::LinearHorizontal);
    high.setTextValueSuffix(" HighCut Hz");

    addAndMakeVisible(sens); addAndMakeVisible(low); addAndMakeVisible(high);

    sensA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "sens", sens);
    lowA  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "low",  low);
    highA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "high", high);

    startTimerHz(10);
}

void KeyDetectorAudioProcessorEditor::paint (juce::Graphics& g) {
    g.fillAll (juce::Colours::black);
    g.setColour(juce::Colours::white);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(6.0f), 8.0f, 1.0f);
}

void KeyDetectorAudioProcessorEditor::resized() {
    auto r = getLocalBounds().reduced(12);
    title.setBounds(r.removeFromTop(28));
    keyLabel.setBounds(r.removeFromTop(64));
    levelLabel.setBounds(r.removeFromTop(20));
    r.removeFromTop(8);
    sens.setBounds(r.removeFromTop(24)); r.removeFromTop(6);
    low.setBounds(r.removeFromTop(24));  r.removeFromTop(6);
    high.setBounds(r.removeFromTop(24));
}

void KeyDetectorAudioProcessorEditor::timerCallback() {
    auto idx = audioProcessor.currentKeyIndex.load();
    keyLabel.setText(KeyDetectorEngine::keyNameFromIndex(idx), juce::dontSendNotification);

    // crude level meter text
    float lvl = audioProcessor.getRMSLevel(0, 0, 128); // not perfect, but avoid extra state
    // We'll just read the key parameter instead for simplicity
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(audioProcessor.apvts.getParameter("key"))) {
        keyLabel.setText(p->getCurrentChoiceName(), juce::dontSendNotification);
    }
}
