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