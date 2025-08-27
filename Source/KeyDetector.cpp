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
    fftData.resize(nfft * 2, 0.0f); // real-only: needs 2*N floats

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
    for (int n=0; n<N; ++n)
    window[(size_t)n] = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * (float)n / (float)(N - 1)));
}

void KeyDetectorEngine::computeFrame(const float* mono, int N) {
    // Copy + window into fftBuf (real -> complex)
    const int nfft = N;
     // zero
    std::fill(fftData.begin(), fftData.end(), 0.0f);
    // windowed real input -> fftData[0..nfft-1] (real part)
    for (int i = 0; i < nfft; ++i)
        fftData[(size_t)(2*i)] = window[(size_t)i] * mono[i]; // re
    // im parts already zero
    fft.performRealOnlyForwardTransform(fftData.data());

    // Magnitude spectrum (only 0..nfft/2)
    const int nBins = nfft/2;

    // Zero instant chroma
    for (auto &v: chromaInstant) v = 0.0f;

    // Map bins to pitch classes (A=0..G#=11) via log-f weighting
    for (int k=1; k<nBins; ++k) {
        float freq = (float)k * (float)sr / (float)nfft;
        if (freq < cfg.lowFreq || freq > cfg.highFreq) continue;
        float re = fftData[(size_t)(2*k)];
        float im = fftData[(size_t)(2*k + 1)];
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

    lastConfidenceDb = bestDb;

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
