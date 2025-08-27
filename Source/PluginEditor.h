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
    juce::ToggleButton listenToggle { "Listening" };
    juce::TextButton resetBtn { "Reset" };
    juce::Label confLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenA;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyDetectorAudioProcessorEditor)
};