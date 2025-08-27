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

    float getLastConfidenceDb() const noexcept { return lastConfidenceDb; }
    void forceReset() { reset(); lastKey = -1; currentKey.store(0); }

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
    float lastConfidenceDb = -100.0f;
    Settings cfg;

    juce::dsp::FFT fft { cfg.fftOrder };
    juce::AudioBuffer<float> monoBuf;
    juce::AudioBuffer<float> frameBuf;
    std::vector<float> window;
    std::vector<float> fftData; // interleaved complex: re, im, re, im...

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
